//! bdMatchMaking (Demonware service 0x15): the lobbies players have open.
//!
//! A host makes a session with what the others need to reach it (its addresses, the ID and key its connections are
//! encrypted with) and what it is playing; the players who search get those that play the same. The payloads are the
//! game's own (docs/online-server.md).

use crate::buffer::{put_blob, put_u32, Reader};
use std::collections::HashMap;
use std::net::{Ipv4Addr, SocketAddrV4};
use std::time::{Duration, Instant};

pub const SERVICE: u8 = 0x15;
const CREATE: u8 = 1;
const UPDATE: u8 = 2;
const DELETE: u8 = 3;
const FIND: u8 = 5;

/// A client says it is there every 30 seconds (`alive`). One that hasn't asked anything for this long is gone.
const LIFETIME: Duration = Duration::from_secs(100);
/// A client has one lobby and one party. A few more leaves room for one it is about to delete.
const SESSIONS_A_CLIENT: usize = 4;
const SESSIONS: usize = 20_000;
const RESULTS: usize = 50;

/// A serialized bdCommonAddr: five local addresses, the public one (4 bytes and a port each), the NAT type.
const COMMON_ADDRESS: usize = 37;
const PUBLIC_IP: std::ops::Range<usize> = 30..34;

/// Who asks: the game (its title) and the secret its process made for itself
#[derive(Clone, Copy, PartialEq, Eq, Hash, Debug)]
pub struct Client {
    pub title: u32,
    pub token: [u8; 16],
}

/// Where a client can be reached
#[derive(Clone, Copy)]
pub struct Reach<'a> {
    /// The address its request came from
    pub ip: Ipv4Addr,
    /// Whether a game's socket was at an address a moment ago
    pub heard: &'a dyn Fn(SocketAddrV4) -> bool,
}

/// Nobody can send other players to an address where there is no game: a host's public address (in its bdCommonAddr)
/// is one its game was just heard from, or else the one the request came from
pub fn public_host(host: &mut [u8], reach: Reach) {
    let said: [u8; 4] = host[PUBLIC_IP].try_into().unwrap();
    let port = u16::from_le_bytes([host[PUBLIC_IP.end], host[PUBLIC_IP.end + 1]]);
    if !(reach.heard)(SocketAddrV4::new(said.into(), port)) {
        host[PUBLIC_IP].copy_from_slice(&reach.ip.octets());
    }
}

#[derive(Debug, PartialEq, Eq, Clone, Copy)]
pub enum Error {
    /// The payload isn't one the game sends
    Malformed,
    /// A session that isn't the client's, or is no more
    NoSession,
    /// The client, or the server, has too many
    Full,
}

pub struct Answer {
    pub count: u32,
    pub results: Vec<u8>,
}

impl Answer {
    fn done() -> Self {
        Self { count: 0, results: Vec::new() }
    }
}

/// What a session plays, and what a search asks for: these have to be the same
#[derive(Clone, Copy, PartialEq, Eq, Debug)]
struct Game {
    netcode_version: i32,
    playlist_version: i32,
    playlist: i32,
}

/// MatchMakingInfo as a host writes it
struct Info {
    host: [u8; COMMON_ADDRESS],
    game_type: u32,
    max_players: u32,
    /// Not while its match runs
    listed: bool,
    /// The largest party there is room for (m_TEAM_SIZE_MAX)
    room: u32,
    game: Game,
    /// From the security ID on: handed on as it came
    rest: Vec<u8>,
}

impl Info {
    fn read(r: &mut Reader, reach: Reach) -> Option<Self> {
        let mut host: [u8; COMMON_ADDRESS] = r.blob()?.try_into().ok()?;
        public_host(&mut host, reach);
        let (game_type, max_players) = (r.u32()?, r.u32()?);
        let before = r.rest();
        r.u64()?; // the security ID
        if r.blob()?.len() != 16 {
            return None; // the security key
        }
        r.i32()?; // the server's type
        let listed = r.i32()? != 0;
        let netcode_version = r.i32()?;
        r.i32()?; // map packs
        let (playlist_version, playlist) = (r.i32()?, r.i32()?);
        r.i32()?; // whether it is empty
        let room = u32::try_from(r.i32()?).ok()?;
        r.f32()?; // skill
        for _ in 0..4 {
            r.i32()?; // where it is
        }
        Some(Self {
            host,
            game_type,
            max_players,
            listed,
            room,
            game: Game { netcode_version, playlist_version, playlist },
            rest: before[..before.len() - r.rest().len()].to_vec(),
        })
    }
}

impl Info {
    fn players(&self) -> u32 {
        self.max_players.saturating_sub(self.room)
    }
}

struct Session {
    owner: Client,
    info: Info,
    /// The order they were made in: a search gives the oldest first, so lobbies fill up
    made: u64,
}

#[derive(Default)]
pub struct Matchmaking {
    sessions: HashMap<[u8; 8], Session>,
    seen: HashMap<Client, Instant>,
    made: u64,
}

impl Matchmaking {
    pub fn sessions(&self) -> usize {
        self.sessions.len()
    }

    pub fn players(&self) -> u32 {
        self.sessions.values().map(|s| s.info.players()).sum()
    }

    pub fn task(
        &mut self,
        client: Client,
        reach: Reach,
        task: u8,
        payload: &[u8],
        now: Instant,
    ) -> Result<Answer, Error> {
        self.expire(now);
        self.seen.insert(client, now);
        let mut r = Reader::new(payload);
        match task {
            CREATE => self.create(client, reach, &mut r),
            UPDATE => self.update(client, reach, &mut r),
            DELETE => self.delete(client, &mut r),
            FIND => self.find(client, &mut r),
            _ => Err(Error::Malformed),
        }
    }

    /// The client is still there
    pub fn alive(&mut self, client: Client, now: Instant) {
        self.expire(now);
        self.seen.insert(client, now);
    }

    /// The games that are on
    pub fn clients(&self) -> usize {
        self.seen.len()
    }

    fn expire(&mut self, now: Instant) {
        let before = self.seen.len();
        self.seen.retain(|_, seen| now.duration_since(*seen) < LIFETIME);
        if self.seen.len() != before {
            self.sessions.retain(|_, s| self.seen.contains_key(&s.owner));
        }
    }

    fn create(&mut self, client: Client, reach: Reach, r: &mut Reader) -> Result<Answer, Error> {
        let info = Info::read(r, reach).ok_or(Error::Malformed)?;
        let own = self.sessions.values().filter(|s| s.owner == client).count();
        if own >= SESSIONS_A_CLIENT || self.sessions.len() >= SESSIONS {
            return Err(Error::Full);
        }
        let mut id = [0; 8];
        getrandom::fill(&mut id).map_err(|_| Error::Full)?;
        self.made += 1;
        self.sessions.insert(id, Session { owner: client, info, made: self.made });
        let mut results = Vec::new();
        put_blob(&mut results, &id);
        Ok(Answer { count: 1, results })
    }

    /// The session a request names, when it is the client's
    fn own(&mut self, client: Client, r: &mut Reader) -> Result<([u8; 8], &mut Session), Error> {
        let id: [u8; 8] = r.blob().and_then(|id| id.try_into().ok()).ok_or(Error::Malformed)?;
        let session = self.sessions.get_mut(&id).filter(|s| s.owner == client).ok_or(Error::NoSession)?;
        Ok((id, session))
    }

    fn update(&mut self, client: Client, reach: Reach, r: &mut Reader) -> Result<Answer, Error> {
        let (_, session) = self.own(client, r)?;
        session.info = Info::read(r, reach).ok_or(Error::Malformed)?;
        Ok(Answer::done())
    }

    fn delete(&mut self, client: Client, r: &mut Reader) -> Result<Answer, Error> {
        let (id, _) = self.own(client, r)?;
        self.sessions.remove(&id);
        Ok(Answer::done())
    }

    fn find(&mut self, client: Client, r: &mut Reader) -> Result<Answer, Error> {
        let mut read = || {
            r.u32()?; // which of the client's queries it is
            let (offset, max) = (r.u32()?, r.u32()?);
            r.i32()?; // that it is listed: always
            let netcode_version = r.i32()?;
            r.i32()?; // the player's map packs: the lobby itself sees to those
            let game = Game { netcode_version, playlist_version: r.i32()?, playlist: r.i32()? };
            r.i32()?; // 0
            let party = u32::try_from(r.i32()?).ok()?;
            Some((offset as usize, (max as usize).min(RESULTS), game, party.max(1)))
        };
        let (offset, max, game, party) = read().ok_or(Error::Malformed)?;
        let mut found: Vec<_> = self
            .sessions
            .iter()
            .filter(|(_, s)| s.info.listed && s.info.game == game && s.info.room >= party)
            .filter(|(_, s)| s.owner.title == client.title && s.owner != client)
            .collect();
        found.sort_by_key(|(_, s)| s.made);
        let mut answer = Answer::done();
        for (id, s) in found.into_iter().skip(offset).take(max) {
            put_blob(&mut answer.results, &s.info.host);
            put_blob(&mut answer.results, id);
            put_u32(&mut answer.results, s.info.game_type);
            put_u32(&mut answer.results, s.info.max_players);
            put_u32(&mut answer.results, s.info.players());
            answer.results.extend(&s.info.rest);
            answer.count += 1;
        }
        Ok(answer)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    // As the Store Zombies client sends them: a search and a new lobby on Shi No Numa's Public Match (two clients), and
    // the host's updates once a second player is in and once the match has started
    const SEARCH: &str = "0802000000080000000008320000000701000000072b080000070201000007040000000712040000070000000\
        007010000000d000000000d0000803f07000000000700000000070000000007000000000d0000803f0d0000803f0d0000803f0d0000803f\
        001c1c1c1c";
    const NEW: &str = "130825000000cb00710b020c00ff00ff000000ff00ff000000ff00ff000000ff00ff0000cb00710b020c0108000000\
        0008040000000a6628f322768b483e130810000000a558df4947eaa1babb8a7cecb9930c9407e90300000701000000072b0800000702010\
        00007040000000712040000070100000007040000000d000000000700000000070000000007000000000700000000001f1f1f";
    const HOST: Ipv4Addr = Ipv4Addr::new(198, 51, 100, 7);
    const OTHER: Ipv4Addr = Ipv4Addr::new(192, 0, 2, 9);

    fn bytes(hex: &str) -> Vec<u8> {
        (0..hex.len()).step_by(2).map(|i| u8::from_str_radix(&hex[i..i + 2], 16).unwrap()).collect()
    }

    fn client(n: u8) -> Client {
        Client { title: 2410, token: [n; 16] }
    }

    fn reach(ip: Ipv4Addr) -> Reach<'static> {
        Reach { ip, heard: &|_| false }
    }

    struct Test {
        m: Matchmaking,
        now: Instant,
    }

    impl Test {
        fn new() -> Self {
            Self { m: Matchmaking::default(), now: Instant::now() }
        }

        fn ask(&mut self, n: u8, ip: Ipv4Addr, task: u8, payload: &[u8]) -> Result<Answer, Error> {
            self.m.task(client(n), reach(ip), task, payload, self.now)
        }

        fn host(&mut self, n: u8) -> Vec<u8> {
            let answer = self.ask(n, HOST, CREATE, &bytes(NEW)).ok().unwrap();
            assert_eq!(answer.count, 1);
            Reader::new(&answer.results).blob().unwrap().to_vec()
        }

        fn found(&mut self, n: u8) -> u32 {
            self.ask(n, OTHER, FIND, &bytes(SEARCH)).ok().unwrap().count
        }

        /// The lobby's update, with the room it has left and whether it is listed
        fn update(&mut self, n: u8, id: &[u8], room: u8, listed: u8) -> Result<Answer, Error> {
            let mut info = bytes(NEW);
            info[90] = listed;
            info[120] = room;
            let mut payload = Vec::new();
            put_blob(&mut payload, id);
            payload.extend(info);
            self.ask(n, HOST, UPDATE, &payload)
        }
    }

    #[test]
    fn a_lobby_is_found_with_what_its_host_said() {
        let mut t = Test::new();
        assert_eq!(t.found(2), 0);
        let id = t.host(1);
        let answer = t.ask(2, OTHER, FIND, &bytes(SEARCH)).ok().unwrap();
        assert_eq!(answer.count, 1);
        let mut r = Reader::new(&answer.results);
        let host = r.blob().unwrap();
        assert_eq!(host[..PUBLIC_IP.start], bytes(NEW)[6..6 + PUBLIC_IP.start]);
        assert_eq!(host[PUBLIC_IP], HOST.octets()); // where the server sees it, not what it says
        assert_eq!(host[PUBLIC_IP.end..], bytes(NEW)[6 + PUBLIC_IP.end..6 + COMMON_ADDRESS]);
        assert_eq!(r.blob().unwrap(), id);
        assert_eq!((r.u32(), r.u32(), r.u32()), (Some(0), Some(4), Some(0)));
        let sent = &bytes(NEW)[6 + COMMON_ADDRESS + 10..];
        assert_eq!(r.rest(), &sent[..sent.len() - 4]); // all but the padding
    }

    #[test]
    fn a_host_is_where_its_game_was_heard() {
        let mut t = Test::new();
        let heard = |address| address == SocketAddrV4::new(Ipv4Addr::new(203, 0, 113, 11), 3074);
        t.m.task(client(1), Reach { ip: HOST, heard: &heard }, CREATE, &bytes(NEW), t.now).ok().unwrap();
        let answer = t.ask(2, OTHER, FIND, &bytes(SEARCH)).ok().unwrap();
        assert_eq!(Reader::new(&answer.results).blob().unwrap()[PUBLIC_IP], [203, 0, 113, 11]);
    }

    #[test]
    fn only_other_players_of_the_same_game_find_it() {
        let mut t = Test::new();
        t.host(1);
        assert_eq!(t.found(1), 0);
        let mut other = bytes(SEARCH);
        other[36] ^= 1; // the playlist
        assert_eq!(t.ask(2, OTHER, FIND, &other).ok().unwrap().count, 0);
        let multiplayer = Client { title: 2405, token: [2; 16] };
        assert_eq!(t.m.task(multiplayer, reach(OTHER), FIND, &bytes(SEARCH), t.now).ok().unwrap().count, 0);
    }

    #[test]
    fn a_full_or_started_lobby_is_not_found() {
        let mut t = Test::new();
        let id = t.host(1);
        for (room, listed, found) in [(2, 1, 1), (0, 1, 0), (2, 0, 0), (4, 1, 1)] {
            t.update(1, &id, room, listed).ok().unwrap();
            assert_eq!(t.found(2), found, "room {room}, listed {listed}");
        }
        t.update(1, &id, 1, 1).ok().unwrap();
        assert_eq!(t.m.players(), 3);
    }

    #[test]
    fn only_its_host_changes_or_ends_it() {
        let mut t = Test::new();
        let id = t.host(1);
        assert_eq!(t.update(2, &id, 0, 1).err(), Some(Error::NoSession));
        let mut payload = Vec::new();
        put_blob(&mut payload, &id);
        assert_eq!(t.ask(2, OTHER, DELETE, &payload).err(), Some(Error::NoSession));
        assert_eq!(t.found(2), 1);
        assert!(t.ask(1, HOST, DELETE, &payload).is_ok());
        assert_eq!(t.found(2), 0);
    }

    #[test]
    fn a_host_that_is_gone_takes_its_lobby_with_it() {
        let mut t = Test::new();
        t.host(1);
        for _ in 0..10 {
            t.now += Duration::from_secs(30);
            t.m.alive(client(1), t.now);
        }
        assert_eq!(t.found(2), 1);
        t.now += LIFETIME;
        assert_eq!(t.found(2), 0);
        assert_eq!(t.m.sessions(), 0);
    }

    #[test]
    fn a_client_has_a_few_lobbies_at_most() {
        let mut t = Test::new();
        for _ in 0..SESSIONS_A_CLIENT {
            t.host(1);
        }
        assert_eq!(t.ask(1, HOST, CREATE, &bytes(NEW)).err(), Some(Error::Full));
    }

    #[test]
    fn what_the_game_does_not_send_is_refused() {
        let mut t = Test::new();
        let new = bytes(NEW);
        for n in 0..new.len() - 4 {
            assert_eq!(t.ask(1, HOST, CREATE, &new[..n]).err(), Some(Error::Malformed), "{n} bytes");
        }
        let search = bytes(SEARCH);
        for n in 0..45 {
            assert_eq!(t.ask(1, HOST, FIND, &search[..n]).err(), Some(Error::Malformed), "{n} bytes");
        }
        assert_eq!(t.ask(1, HOST, 99, &[]).err(), Some(Error::Malformed));
        assert_eq!(t.m.sessions(), 0);
    }
}
