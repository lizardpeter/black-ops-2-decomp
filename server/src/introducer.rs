//! What two players behind routers need to reach each other: Demonware's address discovery, NAT type discovery and
//! introductions (bdSocket/bdNAT), over UDP. docs/online-server.md has the exchange.
//!
//! A player's router sends its packets on from an address of the router's own. The game asks here what that is, from
//! the socket it plays with, and keeps it open by saying so every 15 seconds. When a direct packet to a host doesn't
//! arrive, the server asks the host to send the first one, which opens the host's router for the other.

use std::collections::HashMap;
use std::net::{Ipv4Addr, SocketAddrV4};
use std::time::{Duration, Instant};

const VERSION: u16 = 2;
// The packets' types
const INTRODUCE: u8 = 10; // a player asks to be introduced
const INTRODUCTION: u8 = 11; // the host is told who asks
const KEEP_ALIVE: u8 = 14;
const NAT_TYPE: u8 = 20;
const NAT_TYPE_REPLY: u8 = 21;
const ADDRESS: u8 = 30;
const ADDRESS_REPLY: u8 = 31;
/// Type, version, code (10), identifier (4), the asking player's address and the host's
const TRAVERSAL: usize = 1 + 2 + 10 + 4 + 6 + 6;
const SOURCE: usize = 17;
const DESTINATION: usize = 23;

/// A game sends something every 15 seconds.
const LIFETIME: Duration = Duration::from_secs(60);
const PLAYERS: usize = 100_000;

/// The server's three sockets: the one games know, and two more to find out how strict a router is
#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum Port {
    Main = 0,
    Second = 1,
    Third = 2,
}

pub struct Packet {
    pub from: Port,
    pub to: SocketAddrV4,
    pub data: Vec<u8>,
}

struct Player {
    /// Where packets for it go: not the address others know when it is on the server's own network
    real: SocketAddrV4,
    seen: Instant,
}

pub struct Introducer {
    /// The server's address as players know it, for those on its own network
    public: Option<Ipv4Addr>,
    /// By the address others know
    players: HashMap<SocketAddrV4, Player>,
    swept: Option<Instant>,
}

fn put_address(out: &mut Vec<u8>, address: SocketAddrV4) {
    out.extend(address.ip().octets());
    out.extend(address.port().to_le_bytes());
}

fn address_at(data: &[u8], at: usize) -> SocketAddrV4 {
    let ip: [u8; 4] = data[at..at + 4].try_into().unwrap();
    SocketAddrV4::new(ip.into(), u16::from_le_bytes([data[at + 4], data[at + 5]]))
}

impl Introducer {
    pub fn new(public: Option<Ipv4Addr>) -> Self {
        Self { public, players: HashMap::new(), swept: None }
    }

    /// The address others reach this one at. On the server's own network that is the network's public one, when the
    /// server has been told it: the players there find each other by their local addresses.
    pub fn known_as(&self, ip: Ipv4Addr) -> Ipv4Addr {
        match self.public {
            Some(public) if ip.is_private() || ip.is_loopback() || ip.is_link_local() => public,
            _ => ip,
        }
    }

    /// Whether a game's socket was at this address a moment ago
    pub fn seen(&self, address: SocketAddrV4, now: Instant) -> bool {
        self.players.get(&address).is_some_and(|p| now.duration_since(p.seen) < LIFETIME)
    }

    fn remember(&mut self, real: SocketAddrV4, now: Instant) -> SocketAddrV4 {
        if self.swept.is_none_or(|t| now.duration_since(t) > LIFETIME) {
            self.players.retain(|_, p| now.duration_since(p.seen) < LIFETIME);
            self.swept = Some(now);
        }
        let known = SocketAddrV4::new(self.known_as(*real.ip()), real.port());
        if self.players.len() < PLAYERS || self.players.contains_key(&known) {
            self.players.insert(known, Player { real, seen: now });
        }
        known
    }

    /// What to send for a packet that came to one of the server's sockets at `local` (its first port is `port`)
    pub fn packet(
        &mut self,
        at: Port,
        port: u16,
        local: Ipv4Addr,
        from: SocketAddrV4,
        data: &[u8],
        now: Instant,
    ) -> Option<Packet> {
        if data.len() < 3 || u16::from_le_bytes([data[1], data[2]]) != VERSION {
            return None;
        }
        match data[0] {
            ADDRESS if at == Port::Main => {
                let known = self.remember(from, now);
                let mut reply = vec![ADDRESS_REPLY];
                reply.extend(VERSION.to_le_bytes());
                put_address(&mut reply, known);
                Some(Packet { from: at, to: from, data: reply })
            }
            NAT_TYPE => {
                // 0: from the same socket. 3: from one the player has sent nothing to, which only an open connection
                // lets in. 2, sent to the second socket: from there, to see whether the router uses the same address.
                let reply_from = match *data.get(3)? {
                    0 | 2 => at,
                    3 => Port::Third,
                    _ => return None,
                };
                let known = SocketAddrV4::new(self.known_as(*from.ip()), from.port());
                let mut reply = vec![NAT_TYPE_REPLY];
                reply.extend(VERSION.to_le_bytes());
                put_address(&mut reply, known);
                put_address(&mut reply, SocketAddrV4::new(local, port + 1));
                Some(Packet { from: reply_from, to: from, data: reply })
            }
            KEEP_ALIVE if at == Port::Main && data.len() == TRAVERSAL => {
                self.remember(from, now);
                None
            }
            INTRODUCE if at == Port::Main && data.len() == TRAVERSAL => {
                // Only for the player itself, and only to a game that is there: the server sends nothing to others
                let known = self.remember(from, now);
                let destination = address_at(data, DESTINATION);
                if address_at(data, SOURCE) != known || !self.seen(destination, now) {
                    return None;
                }
                let mut introduction = data.to_vec();
                introduction[0] = INTRODUCTION;
                Some(Packet { from: at, to: self.players[&destination].real, data: introduction })
            }
            _ => None,
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const LOCAL: Ipv4Addr = Ipv4Addr::new(203, 0, 113, 1);

    fn at(text: &str) -> SocketAddrV4 {
        text.parse().unwrap()
    }

    fn send(i: &mut Introducer, port: Port, from: &str, data: &[u8], now: Instant) -> Option<Packet> {
        i.packet(port, 3080, LOCAL, at(from), data, now)
    }

    fn traversal(kind: u8, source: &str, destination: &str) -> Vec<u8> {
        let mut data = vec![kind, 2, 0];
        data.extend(b"0123456789abcd"); // the code and the identifier: the players' own business
        put_address(&mut data, at(source));
        put_address(&mut data, at(destination));
        data
    }

    #[test]
    fn a_game_learns_its_address() {
        let mut i = Introducer::new(None);
        let p = send(&mut i, Port::Main, "198.51.100.7:40000", &[30, 2, 0], Instant::now()).unwrap();
        assert_eq!((p.from, p.to), (Port::Main, at("198.51.100.7:40000")));
        assert_eq!(p.data, [31, 2, 0, 198, 51, 100, 7, 0x40, 0x9C]);
    }

    #[test]
    fn how_strict_a_router_is() {
        let mut i = Introducer::new(None);
        for (port, request, from) in
            [(Port::Main, 0, Port::Main), (Port::Main, 3, Port::Third), (Port::Second, 2, Port::Second)]
        {
            let p = send(&mut i, port, "198.51.100.7:3074", &[20, 2, 0, request], Instant::now()).unwrap();
            assert_eq!((p.from, p.to), (from, at("198.51.100.7:3074")));
            assert_eq!(p.data, [21, 2, 0, 198, 51, 100, 7, 2, 12, 203, 0, 113, 1, 9, 12]);
        }
    }

    #[test]
    fn two_players_are_introduced() {
        let (mut i, now) = (Introducer::new(None), Instant::now());
        let ask = traversal(INTRODUCE, "192.0.2.9:3074", "198.51.100.7:40000");
        assert!(send(&mut i, Port::Main, "192.0.2.9:3074", &ask, now).is_none()); // nobody there yet
        let alive = traversal(KEEP_ALIVE, "0.0.0.0:0", "0.0.0.0:0");
        assert!(send(&mut i, Port::Main, "198.51.100.7:40000", &alive, now).is_none());
        let p = send(&mut i, Port::Main, "192.0.2.9:3074", &ask, now).unwrap();
        assert_eq!((p.from, p.to), (Port::Main, at("198.51.100.7:40000")));
        assert_eq!(p.data, traversal(INTRODUCTION, "192.0.2.9:3074", "198.51.100.7:40000"));
        // a host that is gone isn't asked
        assert!(send(&mut i, Port::Main, "192.0.2.9:3074", &ask, now + LIFETIME).is_none());
    }

    #[test]
    fn nobody_is_introduced_as_someone_else() {
        let (mut i, now) = (Introducer::new(None), Instant::now());
        send(&mut i, Port::Main, "198.51.100.7:3074", &[30, 2, 0], now);
        let ask = traversal(INTRODUCE, "192.0.2.10:3074", "198.51.100.7:3074");
        assert!(send(&mut i, Port::Main, "192.0.2.9:3074", &ask, now).is_none());
    }

    #[test]
    fn a_player_on_the_servers_own_network() {
        let public = Ipv4Addr::new(198, 51, 100, 1);
        let (mut i, now) = (Introducer::new(Some(public)), Instant::now());
        let p = send(&mut i, Port::Main, "192.168.1.20:3074", &[30, 2, 0], now).unwrap();
        assert_eq!(p.to, at("192.168.1.20:3074"));
        assert_eq!(p.data[3..7], public.octets());
        let ask = traversal(INTRODUCE, "192.0.2.9:3074", "198.51.100.1:3074");
        assert_eq!(send(&mut i, Port::Main, "192.0.2.9:3074", &ask, now).unwrap().to, at("192.168.1.20:3074"));
    }

    #[test]
    fn anything_else_is_ignored() {
        let (mut i, now) = (Introducer::new(None), Instant::now());
        send(&mut i, Port::Main, "198.51.100.7:3074", &[30, 2, 0], now);
        let ask = traversal(INTRODUCE, "192.0.2.9:3074", "198.51.100.7:3074");
        for n in 0..ask.len() {
            assert!(send(&mut i, Port::Main, "192.0.2.9:3074", &ask[..n], now).is_none());
        }
        for data in [&[30, 1, 0][..], &[20, 2, 0], &[20, 2, 0, 9], &[99, 2, 0, 0], &[11, 2, 0, 0]] {
            assert!(send(&mut i, Port::Main, "192.0.2.9:3074", data, now).is_none());
        }
        assert!(send(&mut i, Port::Second, "192.0.2.9:3074", &ask, now).is_none());
    }
}
