//! The online server for the enhanced Black Ops II builds (docs/online-server.md).
//!
//! The game keeps its own Demonware service (enhanced/demonware) and hands the tasks that need other players on to
//! this one, over HTTP. The players' games then connect to each other.

mod buffer;
mod matchmaking;

use axum::body::Bytes;
use axum::extract::{ConnectInfo, DefaultBodyLimit, State};
use axum::http::{HeaderMap, StatusCode};
use axum::routing::{get, post};
use axum::Router;
use matchmaking::{Client, Error, Matchmaking};
use std::net::{IpAddr, Ipv4Addr, SocketAddr};
use std::sync::{Arc, Mutex};
use std::time::Instant;

const MAGIC: &[u8; 4] = b"T6S1";
/// Magic, title, token, service, task
const HEADER: usize = 4 + 4 + 16 + 2;
const LARGEST_TASK: usize = 4096;

/// The client's result codes (bdLobbyErrorCode)
const NO_ERROR: u32 = 0;
const HANDLE_TASK_FAILED: u32 = 4;
const SERVICE_NOT_AVAILABLE: u32 = 108;

struct Server {
    matchmaking: Mutex<Matchmaking>,
    /// The header a proxy in front of the server names the client's address in
    address_header: Option<String>,
    verbose: bool,
}

impl Server {
    fn address(&self, peer: SocketAddr, headers: &HeaderMap) -> Option<Ipv4Addr> {
        let ip = match &self.address_header {
            Some(name) => headers.get(name)?.to_str().ok()?.trim().parse().ok()?,
            None => peer.ip(),
        };
        match ip {
            IpAddr::V4(ip) => Some(ip),
            IpAddr::V6(ip) => ip.to_ipv4_mapped(), // the game's connections are IPv4
        }
    }
}

/// Who sent a request, from its header
fn client(body: &[u8]) -> Option<Client> {
    if body.len() < HEADER || body[..4] != MAGIC[..] {
        return None;
    }
    let title = u32::from_le_bytes(body[4..8].try_into().unwrap());
    Some(Client { title, token: body[8..24].try_into().unwrap() })
}

/// The client's public address, as four bytes
async fn address(
    State(server): State<Arc<Server>>,
    ConnectInfo(peer): ConnectInfo<SocketAddr>,
    headers: HeaderMap,
) -> Result<Vec<u8>, StatusCode> {
    server.address(peer, &headers).map(|ip| ip.octets().to_vec()).ok_or(StatusCode::BAD_REQUEST)
}

/// One task: the request is the header above and the task's own payload, the reply the status, the number of results
/// and the results, as the game's lobby connection has them
async fn task(
    State(server): State<Arc<Server>>,
    ConnectInfo(peer): ConnectInfo<SocketAddr>,
    headers: HeaderMap,
    body: Bytes,
) -> Result<Vec<u8>, StatusCode> {
    let ip = server.address(peer, &headers).ok_or(StatusCode::BAD_REQUEST)?;
    let client = client(&body).ok_or(StatusCode::BAD_REQUEST)?;
    let (service, task, payload) = (body[24], body[25], &body[HEADER..]);
    let answer = match service {
        matchmaking::SERVICE => {
            let mut matchmaking = server.matchmaking.lock().unwrap();
            let answer = matchmaking.task(client, ip, task, payload, Instant::now());
            if server.verbose {
                let hex: String = payload.iter().map(|b| format!("{b:02x}")).collect();
                let outcome = match &answer {
                    Ok(a) => format!("{} results", a.count),
                    Err(e) => format!("{e:?}"),
                };
                println!("{ip} title {} matchmaking {task}: {outcome}, {} sessions; {hex}", client.title,
                         matchmaking.sessions());
            }
            answer.map_err(|e| match e {
                Error::Malformed | Error::NoSession | Error::Full => HANDLE_TASK_FAILED,
            })
        }
        _ => Err(SERVICE_NOT_AVAILABLE),
    };
    let mut reply = Vec::new();
    match answer {
        Ok(answer) => {
            reply.extend(NO_ERROR.to_le_bytes());
            reply.extend(answer.count.to_le_bytes());
            reply.extend(answer.results);
        }
        Err(status) => {
            reply.extend(status.to_le_bytes());
            reply.extend(0u32.to_le_bytes());
        }
    }
    Ok(reply)
}

/// Sent every 30 seconds by each game that is on: the header, with no service or task
async fn alive(State(server): State<Arc<Server>>, body: Bytes) -> Result<(), StatusCode> {
    let client = client(&body).ok_or(StatusCode::BAD_REQUEST)?;
    server.matchmaking.lock().unwrap().alive(client, Instant::now());
    Ok(())
}

async fn status(State(server): State<Arc<Server>>) -> String {
    let matchmaking = server.matchmaking.lock().unwrap();
    format!("{} games on, {} lobbies with {} players\n", matchmaking.clients(), matchmaking.sessions(),
            matchmaking.players())
}

const USAGE: &str = "t6-server [--listen 0.0.0.0:3080] [--address-header <name>] [--verbose]

--listen          where to serve HTTP
--address-header  behind a proxy: the header it puts the player's address in (Cloudflare: cf-connecting-ip). Only with a
                  proxy, and only when nothing else can reach the server: anyone can send a header.
--verbose         print each task";

#[tokio::main]
async fn main() {
    let mut listen: SocketAddr = "0.0.0.0:3080".parse().unwrap();
    let (mut address_header, mut verbose) = (None, false);
    let mut args = std::env::args().skip(1);
    while let Some(arg) = args.next() {
        let ok = match arg.as_str() {
            "--listen" => args.next().and_then(|a| a.parse().ok()).map(|a| listen = a).is_some(),
            "--address-header" => args.next().map(|a| address_header = Some(a)).is_some(),
            "--verbose" => {
                verbose = true;
                true
            }
            _ => false,
        };
        if !ok {
            eprintln!("{USAGE}");
            std::process::exit(2);
        }
    }
    let server = Arc::new(Server { matchmaking: Mutex::default(), address_header, verbose });
    let app = Router::new()
        .route("/", get(status))
        .route("/v1/address", get(address))
        .route("/v1/alive", post(alive))
        .route("/v1/task", post(task))
        .layer(DefaultBodyLimit::max(LARGEST_TASK))
        .with_state(server);
    let listener = tokio::net::TcpListener::bind(listen).await.unwrap_or_else(|e| {
        eprintln!("can't listen on {listen}: {e}");
        std::process::exit(1);
    });
    println!("listening on {}", listener.local_addr().unwrap());
    axum::serve(listener, app.into_make_service_with_connect_info::<SocketAddr>())
        .with_graceful_shutdown(async {
            let _ = tokio::signal::ctrl_c().await;
        })
        .await
        .unwrap();
}
