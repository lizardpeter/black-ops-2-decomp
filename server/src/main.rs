//! The online server for the enhanced Black Ops II builds (docs/online-server.md).
//!
//! The game keeps its own Demonware service (enhanced/demonware) and hands the tasks that need other players on to
//! this one, over HTTP. The players' games then connect to each other.

mod accounts;
mod buffer;
mod groups;
mod introducer;
mod matchmaking;
mod messages;
mod motd;

use accounts::{Accounts, Refusal, Request};
use axum::body::Bytes;
use axum::extract::{ConnectInfo, DefaultBodyLimit, Path, State};
use axum::http::{HeaderMap, StatusCode};
use axum::routing::{get, post};
use axum::Router;
use groups::Groups;
use introducer::{Introducer, Port};
use matchmaking::{Answer, Client, Error, Matchmaking, Reach};
use motd::{Game, Library};
use std::net::{IpAddr, Ipv4Addr, SocketAddr, SocketAddrV4};
use std::sync::{Arc, Mutex};
use std::time::{Instant, SystemTime, UNIX_EPOCH};
use tokio::net::UdpSocket;

const MAGIC: &[u8; 4] = b"T6S1";
/// Magic, title, token, service, task
const HEADER: usize = 4 + 4 + 16 + 2;
const LARGEST_TASK: usize = 8192;
/// An account's: a file and its head
const LARGEST_REQUEST: usize = 128 * 1024;

/// The client's result codes (bdLobbyErrorCode)
const NO_ERROR: u32 = 0;
const HANDLE_TASK_FAILED: u32 = 4;
const SERVICE_NOT_AVAILABLE: u32 = 108;

struct Server {
    accounts: Mutex<Accounts>,
    matchmaking: Mutex<Matchmaking>,
    groups: Mutex<Groups>,
    introducer: Mutex<Introducer>,
    motd: Mutex<Library>,
    /// The first of three UDP ports in a row
    udp_port: u16,
    /// Where games send UDP when that isn't the name they reach the server by: a proxy only passes HTTP on
    udp_host: String,
    public_ip: Option<Ipv4Addr>,
    /// The header a proxy in front of the server names the client's address in
    address_header: Option<String>,
    verbose: bool,
}

impl Server {
    /// The server's own address for a player: the public one, or on its own network the one there
    async fn own_address(&self, player: SocketAddrV4) -> Ipv4Addr {
        if let Some(public) = self.public_ip.filter(|_| !player.ip().is_private() && !player.ip().is_loopback()) {
            return public;
        }
        // which address the system would send from
        let socket = UdpSocket::bind("0.0.0.0:0").await;
        let Ok(socket) = socket else { return Ipv4Addr::UNSPECIFIED };
        match socket.connect(player).await.and_then(|()| socket.local_addr()) {
            Ok(SocketAddr::V4(local)) => *local.ip(),
            _ => Ipv4Addr::UNSPECIFIED,
        }
    }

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

/// What a game asks before it starts its networking: its public address (four bytes), the UDP port (two) and the name
/// to reach it by, empty for the one it used
async fn address(
    State(server): State<Arc<Server>>,
    ConnectInfo(peer): ConnectInfo<SocketAddr>,
    headers: HeaderMap,
) -> Result<Vec<u8>, StatusCode> {
    let ip = server.address(peer, &headers).ok_or(StatusCode::BAD_REQUEST)?;
    let mut reply = server.introducer.lock().unwrap().known_as(ip).octets().to_vec();
    reply.extend(server.udp_port.to_le_bytes());
    reply.extend(server.udp_host.as_bytes());
    Ok(reply)
}

/// The introducer's sockets
async fn introduce(server: Arc<Server>, sockets: Arc<[UdpSocket; 3]>, at: Port) {
    let mut data = [0; 64];
    loop {
        let Ok((size, SocketAddr::V4(from))) = sockets[at as usize].recv_from(&mut data).await else {
            continue; // Windows reports a player that is gone as an error of the next receive
        };
        let local = server.own_address(from).await;
        let packet = server.introducer.lock().unwrap().packet(
            at,
            server.udp_port,
            local,
            from,
            &data[..size],
            Instant::now(),
        );
        if server.verbose {
            let to = packet.as_ref().map(|p| format!("{} to {} from port {:?}", p.data[0], p.to, p.from));
            println!("{from} udp {}: {}", data[0], to.as_deref().unwrap_or("nothing sent"));
        }
        if let Some(packet) = packet {
            let _ = sockets[packet.from as usize].send_to(&packet.data, SocketAddr::V4(packet.to)).await;
        }
    }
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
            let now = Instant::now();
            // The public address a host gives is right when its game's socket has just been heard from there
            let introducer = server.introducer.lock().unwrap();
            let ip = introducer.known_as(ip);
            let heard = |address| introducer.seen(address, now);
            let mut matchmaking = server.matchmaking.lock().unwrap();
            let answer = matchmaking.task(client, Reach { ip, heard: &heard }, task, payload, now);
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
        groups::SERVICE => {
            let answer = server.groups.lock().unwrap().task(client, task, payload, Instant::now());
            answer.map_err(|_| HANDLE_TASK_FAILED)
        }
        _ => Err(SERVICE_NOT_AVAILABLE),
    };
    Ok(reply(answer))
}

/// The status, the number of results and the results
fn reply(answer: Result<Answer, u32>) -> Vec<u8> {
    let (status, answer) = match answer {
        Ok(answer) => (NO_ERROR, answer),
        Err(status) => (status, Answer { count: 0, results: Vec::new() }),
    };
    [&status.to_le_bytes()[..], &answer.count.to_le_bytes(), &answer.results].concat()
}

/// The run and time a game signs its account's requests for
async fn time(State(server): State<Arc<Server>>) -> Vec<u8> {
    server.accounts.lock().unwrap().time(Instant::now())
}

/// A signed request of an account's (accounts.rs): the reply is a task's
async fn account(
    State(server): State<Arc<Server>>,
    ConnectInfo(peer): ConnectInfo<SocketAddr>,
    headers: HeaderMap,
    body: Bytes,
) -> Result<Vec<u8>, StatusCode> {
    let ip = server.address(peer, &headers).ok_or(StatusCode::BAD_REQUEST)?;
    let request = Request::read(&body).ok_or(StatusCode::BAD_REQUEST)?;
    let what = (request.service, request.task);
    // (the store is a file: no task waits for another's turn on it)
    let answer = tokio::task::block_in_place(|| {
        let now = Instant::now();
        let known = server.introducer.lock().unwrap().known_as(ip);
        let reach = Reach { ip: known, heard: &|address| server.introducer.lock().unwrap().seen(address, now) };
        server.accounts.lock().unwrap().task(&request, ip, reach, now)
    });
    if server.verbose {
        let outcome = match &answer {
            Ok(Ok(a)) => format!("{} results, {} bytes", a.count, a.results.len()),
            Ok(Err(status)) => format!("status {status}"),
            Err(refusal) => format!("{refusal:?}"),
        };
        println!("{ip} title {} account {:02x}/{:02x}: {outcome}", request.client.title, what.0, what.1);
    }
    answer.map(reply).map_err(|refusal| match refusal {
        Refusal::Malformed => StatusCode::BAD_REQUEST,
        Refusal::NotYours => StatusCode::FORBIDDEN,
        Refusal::Stale => StatusCode::CONFLICT,
        Refusal::TooMany => StatusCode::TOO_MANY_REQUESTS,
        Refusal::Store => StatusCode::INTERNAL_SERVER_ERROR,
    })
}

/// Sent every 30 seconds by each game that is on: the header, with no service or task
async fn alive(State(server): State<Arc<Server>>, body: Bytes) -> Result<(), StatusCode> {
    let client = client(&body).ok_or(StatusCode::BAD_REQUEST)?;
    let now = Instant::now();
    server.matchmaking.lock().unwrap().alive(client, now);
    server.groups.lock().unwrap().alive(client, now);
    server.accounts.lock().unwrap().alive(client, now);
    Ok(())
}

fn unix_time() -> i64 {
    SystemTime::now().duration_since(UNIX_EPOCH).map_or(0, |t| t.as_secs() as i64)
}

fn refresh(library: &mut Library) {
    for wrong in library.refresh(Instant::now()) {
        eprintln!("message of the day: {wrong}");
    }
}

/// The message of the day of a game (mp or zm), as the game's own parser reads it. 404: it shows its own.
async fn motd(State(server): State<Arc<Server>>, Path(game): Path<String>) -> Result<String, StatusCode> {
    let game = Game::from_name(&game).ok_or(StatusCode::NOT_FOUND)?;
    let mut library = server.motd.lock().unwrap();
    refresh(&mut library);
    library.message(game, unix_time()).ok_or(StatusCode::NOT_FOUND)
}

/// The PNG of the name a message gives
async fn motd_image(State(server): State<Arc<Server>>, Path(name): Path<String>) -> Result<Vec<u8>, StatusCode> {
    server.motd.lock().unwrap().image(&name).map(<[u8]>::to_vec).ok_or(StatusCode::NOT_FOUND)
}

async fn status(State(server): State<Arc<Server>>) -> String {
    let mut accounts = server.accounts.lock().unwrap();
    let (all, present) = (accounts.count(), accounts.present(Instant::now()));
    drop(accounts);
    let mut library = server.motd.lock().unwrap();
    refresh(&mut library);
    let title = |game| library.title(game, unix_time()).unwrap_or("the game's own").to_string();
    let motd = format!("message of the day: {} (Multiplayer), {} (Zombies)", title(Game::Multiplayer), title(Game::Zombies));
    drop(library);
    let matchmaking = server.matchmaking.lock().unwrap();
    format!("{} games on, {} lobbies with {} players; {all} accounts, {present} signed in\n{motd}\n", matchmaking.clients(),
            matchmaking.sessions(), matchmaking.players())
}

const USAGE: &str = "t6-server [--listen 0.0.0.0:3080] [--udp-port 3080] [--public-ip <address>] [--udp-host <name>]
          [--address-header <name>] [--accounts t6-accounts.db] [--motd motd] [--verbose]
t6-server --forget <player's name> [--accounts t6-accounts.db]
t6-server --list-motd [--motd motd]

--listen          where to serve HTTP
--udp-port        the first of three UDP ports in a row, which help players through their routers (3080 to 3082)
--public-ip       this server's address on the internet, when it is behind a router (or a cloud's address translation).
                  Its router has to pass the TCP port and the three UDP ports on to it.
--udp-host        the name or address to send UDP to, when it isn't the one in online_server: with a proxy in front
--address-header  behind a proxy: the header it puts the player's address in (Cloudflare: cf-connecting-ip). Only with a
                  proxy, and only when nothing else can reach the server: anyone can send a header.
--accounts        the file the accounts and their stats are kept in. Back it up with the server stopped.
--forget          delete that player's account and what is kept for it: for one who has lost its key
--motd            the folder of the messages of the day. It can be changed while the server runs.
--list-motd       print them, when each is shown, and what is wrong with a file that can't be used
--verbose         print each task";

#[tokio::main]
async fn main() {
    let mut listen: SocketAddr = "0.0.0.0:3080".parse().unwrap();
    let (mut address_header, mut verbose) = (None, false);
    let (mut udp_port, mut public_ip, mut udp_host) = (3080u16, None, String::new());
    let (mut accounts, mut forget) = ("t6-accounts.db".to_string(), None);
    let (mut motd_folder, mut list_motd) = ("motd".to_string(), false);
    let mut args = std::env::args().skip(1);
    while let Some(arg) = args.next() {
        let ok = match arg.as_str() {
            "--listen" => args.next().and_then(|a| a.parse().ok()).map(|a| listen = a).is_some(),
            "--udp-port" => {
                args.next().and_then(|a| a.parse().ok()).filter(|p| *p <= u16::MAX - 2).map(|p| udp_port = p).is_some()
            }
            "--public-ip" => args.next().and_then(|a| a.parse().ok()).map(|a| public_ip = Some(a)).is_some(),
            "--udp-host" => args.next().filter(|a| a.len() < 200).map(|a| udp_host = a).is_some(),
            "--address-header" => args.next().map(|a| address_header = Some(a)).is_some(),
            "--accounts" => args.next().map(|a| accounts = a).is_some(),
            "--forget" => args.next().map(|a| forget = Some(a)).is_some(),
            "--motd" => args.next().map(|a| motd_folder = a).is_some(),
            "--list-motd" => {
                list_motd = true;
                true
            }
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
    let mut library = Library::new(motd_folder);
    refresh(&mut library);
    if list_motd {
        print!("{}", library.list(unix_time()));
        return;
    }
    let mut run = [0; 16];
    getrandom::fill(&mut run).expect("the system has no randomness");
    let store = Accounts::open(&accounts, run).unwrap_or_else(|e| {
        eprintln!("can't use {accounts}: {e}");
        std::process::exit(1);
    });
    if let Some(name) = forget {
        match store.forget(&name) {
            Ok(true) => println!("{name}'s account is gone"),
            Ok(false) => println!("there is no account of that name"),
            Err(e) => eprintln!("{e}"),
        }
        return;
    }
    let server = Arc::new(Server {
        accounts: Mutex::new(store),
        matchmaking: Mutex::default(),
        groups: Mutex::default(),
        introducer: Mutex::new(Introducer::new(public_ip)),
        motd: Mutex::new(library),
        udp_port,
        udp_host,
        public_ip,
        address_header,
        verbose,
    });
    let app = Router::new()
        .route("/", get(status))
        .route("/v1/address", get(address))
        .route("/v1/motd/{game}", get(motd))
        .route("/v1/motd/image/{name}", get(motd_image))
        .route("/v1/alive", post(alive))
        .route("/v1/task", post(task))
        .layer(DefaultBodyLimit::max(LARGEST_TASK))
        .route("/v1/time", get(time))
        .route("/v1/account", post(account).layer(DefaultBodyLimit::max(LARGEST_REQUEST)))
        .with_state(server.clone());
    let listener = tokio::net::TcpListener::bind(listen).await.unwrap_or_else(|e| {
        eprintln!("can't listen on {listen}: {e}");
        std::process::exit(1);
    });
    let mut sockets = Vec::new();
    for port in udp_port..udp_port + 3 {
        sockets.push(UdpSocket::bind((listen.ip(), port)).await.unwrap_or_else(|e| {
            eprintln!("can't use UDP port {port}: {e}");
            std::process::exit(1);
        }));
    }
    let sockets: Arc<[UdpSocket; 3]> = Arc::new(sockets.try_into().unwrap());
    for at in [Port::Main, Port::Second, Port::Third] {
        tokio::spawn(introduce(server.clone(), sockets.clone(), at));
    }
    println!("listening on {}, UDP {udp_port} to {}", listener.local_addr().unwrap(), udp_port + 2);
    axum::serve(listener, app.into_make_service_with_connect_info::<SocketAddr>())
        .with_graceful_shutdown(async {
            let _ = tokio::signal::ctrl_c().await;
        })
        .await
        .unwrap();
}
