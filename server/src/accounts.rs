//! Accounts: who a player is, and what is kept for each (docs/online-server.md, "Accounts").
//!
//! A game makes a key pair at its first start and signs every request with it, so there is no password and nothing in
//! a request that someone who reads it could use again. The account is the user ID the game made for itself, bound to
//! the first key that comes with it. The store is one SQLite file.

use crate::buffer::{put_blob, put_i32, put_i64, put_string, put_u32, put_u64, Reader};
use crate::matchmaking::{Answer, Client, Reach};
use crate::messages::{self, Messages};
use p256::ecdsa::signature::Verifier;
use p256::ecdsa::{Signature, VerifyingKey};
use rusqlite::{params, Connection, OptionalExtension};
use std::collections::HashMap;
use std::time::{Duration, Instant};

/// Tasks of the server's own, for the game's online service: sign in, keep a file, get one
pub const ACCOUNT: u8 = 0xF0;
const SIGN_IN: u8 = 1;
const PUT: u8 = 2;
const GET: u8 = 3;
const LIST_FRIENDS: u8 = 4;
const GET_MESSAGES: u8 = 5;
/// Demonware's: bdStats, bdMessaging, bdProfiles, bdRichPresence
const STATS: u8 = 0x04;
const MESSAGING: u8 = 0x06;
const PROFILES: u8 = 0x08;
const PRESENCE: u8 = 0x44;

/// The server's answers beside Demonware's
pub const NO_FILE: u32 = 1000;
const NO_STATS: u32 = 1;
const NO_PROFILE: u32 = 800;

/// A user ID as the game makes one: an Xbox user's shape, 48 random bits
const ID_PREFIX: u64 = 0x0009;
/// How far a request's time may be from the server's
const WINDOW: u64 = 120_000;
/// A signed-in game asks or says something every 30 seconds
const PRESENT: Duration = Duration::from_secs(100);

/// The game's names have room for 15 characters
const NAME: usize = 15;
const FRIENDS: i64 = 100;
const FILE: usize = 100 * 1024;
const FILES: i64 = 160;
const FILES_SIZE: i64 = 4 << 20;
/// The PCs whose files are kept: the ones used last
const DEVICES: i64 = 4;
const ACCOUNTS_AN_HOUR: u32 = 10;
const REQUESTS_A_MINUTE: u32 = 600;
const MESSAGES_A_MINUTE: u32 = 60;

/// The game's files the server also reads (enhanced/demonware/local_leaderboards.cpp, local_profiles.cpp)
const LEADERBOARDS: &str = "fileshare/leaderboards";
const PUBLIC_PROFILE: &str = "fileshare/publicprofile";
/// Multiplayer's first leaderboard
const FIRST_BOARD: i64 = 30000;
const ROW: usize = 96;

/// Why a request isn't answered, as an HTTP status
#[derive(Debug, PartialEq, Eq, Clone, Copy)]
pub enum Refusal {
    Malformed,
    /// Not signed with the account's key
    NotYours,
    /// Not for this run of the server, not now, or seen before: ask for the server's time and sign again
    Stale,
    TooMany,
    Store,
}

impl From<rusqlite::Error> for Refusal {
    fn from(e: rusqlite::Error) -> Self {
        eprintln!("the accounts' store: {e}");
        Self::Store
    }
}

/// A request: magic, title, the process's token, service, task, the user ID, the server run and time it is for, the
/// payload; then the signature of all of that
pub struct Request<'a> {
    pub client: Client,
    pub service: u8,
    pub task: u8,
    user: u64,
    run: [u8; 16],
    time: u64,
    payload: &'a [u8],
    signed: &'a [u8],
    signature: Signature,
}

const MAGIC: &[u8; 4] = b"T6S2";
const HEADER: usize = 4 + 4 + 16 + 2 + 8 + 16 + 8;
const SIGNATURE: usize = 64;

impl<'a> Request<'a> {
    pub fn read(body: &'a [u8]) -> Option<Self> {
        if body.len() < HEADER + SIGNATURE || body[..4] != MAGIC[..] {
            return None;
        }
        let (signed, signature) = body.split_at(body.len() - SIGNATURE);
        Some(Self {
            client: Client {
                title: u32::from_le_bytes(body[4..8].try_into().unwrap()),
                token: body[8..24].try_into().unwrap(),
            },
            service: body[24],
            task: body[25],
            user: u64::from_le_bytes(body[26..34].try_into().unwrap()),
            run: body[34..50].try_into().unwrap(),
            time: u64::from_le_bytes(body[50..58].try_into().unwrap()),
            payload: &signed[HEADER..],
            signed,
            signature: Signature::from_slice(signature).ok()?,
        })
    }
}

struct Present {
    seen: Instant,
    client: Client,
    /// The last request's time, for each of the account's games: a request is taken once
    times: HashMap<[u8; 16], u64>,
    presence: Vec<u8>,
}

/// So many in a time, for each key
struct Limit<K> {
    most: u32,
    time: Duration,
    seen: HashMap<K, (Instant, u32)>,
}

impl<K: std::hash::Hash + Eq> Limit<K> {
    fn new(most: u32, time: Duration) -> Self {
        Self { most, time, seen: HashMap::new() }
    }

    fn allows(&mut self, key: K, now: Instant) -> bool {
        if self.seen.len() > 50_000 {
            let time = self.time;
            self.seen.retain(|_, (since, _)| now.duration_since(*since) < time);
        }
        let entry = self.seen.entry(key).or_insert((now, 0));
        if now.duration_since(entry.0) >= self.time {
            *entry = (now, 0);
        }
        entry.1 += 1;
        entry.1 <= self.most
    }
}

pub struct Accounts {
    store: Connection,
    run: [u8; 16],
    started: Instant,
    present: HashMap<u64, Present>,
    made: Limit<std::net::Ipv4Addr>,
    asked: Limit<std::net::Ipv4Addr>,
    messages: Messages,
    sent: Limit<u64>,
}

const SCHEMA: &str = "
PRAGMA journal_mode = WAL;
PRAGMA foreign_keys = ON;
CREATE TABLE IF NOT EXISTS accounts (
    id INTEGER PRIMARY KEY, key BLOB NOT NULL, name TEXT NOT NULL, folded TEXT NOT NULL UNIQUE,
    made INTEGER NOT NULL, seen INTEGER NOT NULL);
CREATE TABLE IF NOT EXISTS files (
    account INTEGER NOT NULL REFERENCES accounts ON DELETE CASCADE, device BLOB NOT NULL, name TEXT NOT NULL,
    public INTEGER NOT NULL, written INTEGER NOT NULL, data BLOB NOT NULL, PRIMARY KEY (account, device, name));
CREATE TABLE IF NOT EXISTS rows (
    board INTEGER NOT NULL, account INTEGER NOT NULL REFERENCES accounts ON DELETE CASCADE, device BLOB NOT NULL,
    rating INTEGER NOT NULL, written INTEGER NOT NULL, columns BLOB NOT NULL, PRIMARY KEY (board, account));
CREATE INDEX IF NOT EXISTS ranks ON rows (board, rating DESC, account);
CREATE TABLE IF NOT EXISTS profiles (
    account INTEGER PRIMARY KEY REFERENCES accounts ON DELETE CASCADE, version INTEGER NOT NULL, data BLOB NOT NULL);
";

/// A name others can read: printable ASCII without the game's color codes and doubled spaces
fn clean(name: &[u8]) -> String {
    let mut out = String::new();
    let mut bytes = name.iter().copied().peekable();
    while let Some(b) = bytes.next() {
        if b == b'^' && bytes.peek().is_some_and(u8::is_ascii_digit) {
            bytes.next();
        } else if (b' '..=b'~').contains(&b) && b != b'^' && !(b == b' ' && (out.is_empty() || out.ends_with(' '))) {
            out.push(b as char);
        }
    }
    out.truncate(NAME);
    let name = out.trim_end();
    if name.is_empty() { "Player".into() } else { name.into() }
}

fn now_unix() -> i64 {
    std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map_or(0, |d| d.as_secs() as i64)
}

impl Accounts {
    pub fn open(path: &str, run: [u8; 16]) -> rusqlite::Result<Self> {
        let store = Connection::open(path)?;
        store.execute_batch(SCHEMA)?;
        Ok(Self {
            store,
            run,
            started: Instant::now(),
            present: HashMap::new(),
            made: Limit::new(ACCOUNTS_AN_HOUR, Duration::from_secs(3600)),
            asked: Limit::new(REQUESTS_A_MINUTE, Duration::from_secs(60)),
            messages: Messages::default(),
            sent: Limit::new(MESSAGES_A_MINUTE, Duration::from_secs(60)),
        })
    }

    /// What a game signs with its requests: this run of the server, and its time in milliseconds
    pub fn time(&self, now: Instant) -> Vec<u8> {
        let mut out = self.run.to_vec();
        out.extend(self.clock(now).to_le_bytes());
        out
    }

    /// (from WINDOW on: a time before the start isn't below 0)
    fn clock(&self, now: Instant) -> u64 {
        WINDOW + now.duration_since(self.started).as_millis() as u64
    }

    pub fn count(&self) -> i64 {
        self.store.query_row("SELECT count(*) FROM accounts", [], |r| r.get(0)).unwrap_or(0)
    }

    /// The operator's: forgets an account, so that its name and user ID are free again
    pub fn forget(&self, name: &str) -> rusqlite::Result<bool> {
        Ok(self.store.execute("DELETE FROM accounts WHERE folded = ?1", [name.to_ascii_lowercase()])? > 0)
    }

    pub fn present(&mut self, now: Instant) -> usize {
        self.present.retain(|_, p| now.duration_since(p.seen) < PRESENT);
        self.present.len()
    }

    /// The process that is still on, though it asks nothing
    pub fn alive(&mut self, client: Client, now: Instant) {
        for p in self.present.values_mut().filter(|p| p.client == client) {
            p.seen = now;
        }
    }

    fn key(&self, user: u64) -> rusqlite::Result<Option<Vec<u8>>> {
        self.store.query_row("SELECT key FROM accounts WHERE id = ?1", [user as i64], |r| r.get(0)).optional()
    }

    pub fn task(
        &mut self,
        request: &Request,
        from: std::net::Ipv4Addr,
        reach: Reach,
        now: Instant,
    ) -> Result<Result<Answer, u32>, Refusal> {
        if !self.asked.allows(from, now) {
            return Err(Refusal::TooMany);
        }
        let clock = self.clock(now);
        if request.run != self.run || request.time.abs_diff(clock) > WINDOW {
            return Err(Refusal::Stale);
        }
        let user = request.user;
        let known = self.key(user)?;
        let signing_in = (request.service, request.task) == (ACCOUNT, SIGN_IN);
        let key = match (&known, signing_in) {
            (Some(key), _) => key.clone(),
            (None, true) => request.payload.get(..64).ok_or(Refusal::Malformed)?.to_vec(),
            (None, false) => return Err(Refusal::NotYours),
        };
        let verifying = VerifyingKey::from_sec1_bytes(&[&[4], &key[..]].concat()).map_err(|_| Refusal::Malformed)?;
        verifying.verify(request.signed, &request.signature).map_err(|_| Refusal::NotYours)?;
        if let Some(p) = self.present.get_mut(&user) {
            p.times.retain(|_, t| t.abs_diff(clock) <= WINDOW);
            if p.times.get(&request.client.token).is_some_and(|t| *t >= request.time) {
                return Err(Refusal::Stale);
            }
        }
        if signing_in {
            let name = clean(request.payload.get(64..).ok_or(Refusal::Malformed)?);
            if known.is_none() && (user >> 48 != ID_PREFIX || user << 16 == 0) {
                return Err(Refusal::Malformed);
            }
            if known.is_none() && !self.made.allows(from, now) {
                return Err(Refusal::TooMany);
            }
            let name = self.sign_in(user, &key, &name)?;
            self.seen(request, now);
            return Ok(Ok(Answer { count: 1, results: name.into_bytes() }));
        }
        self.seen(request, now);
        self.answer(request, reach, now)
    }

    fn seen(&mut self, request: &Request, now: Instant) {
        self.present.retain(|_, p| now.duration_since(p.seen) < PRESENT.max(Duration::from_millis(2 * WINDOW)));
        let p = self.present.entry(request.user).or_insert_with(|| Present {
            seen: now,
            client: request.client,
            times: HashMap::new(),
            presence: Vec::new(),
        });
        p.seen = now;
        p.client = request.client;
        p.times.insert(request.client.token, request.time);
    }

    /// Makes the account, or its name the one the player has now. A name that is another's gets a number.
    fn sign_in(&mut self, user: u64, key: &[u8], name: &str) -> Result<String, Refusal> {
        let id = user as i64;
        let mut given = name.to_string();
        for n in 2.. {
            let folded = given.to_ascii_lowercase();
            let owner: Option<i64> = self
                .store
                .query_row("SELECT id FROM accounts WHERE folded = ?1", [&folded], |r| r.get(0))
                .optional()?;
            if owner.is_none_or(|o| o == id) {
                break;
            }
            let number = format!(" {n}");
            given = format!("{}{number}", name[..name.len().min(NAME - number.len())].trim_end());
        }
        self.store.execute(
            "INSERT INTO accounts (id, key, name, folded, made, seen) VALUES (?1, ?2, ?3, ?4, ?5, ?5)
             ON CONFLICT (id) DO UPDATE SET name = ?3, folded = ?4, seen = ?5",
            params![id, key, given, given.to_ascii_lowercase(), now_unix()],
        )?;
        Ok(given)
    }

    fn answer(&mut self, request: &Request, reach: Reach, now: Instant) -> Result<Result<Answer, u32>, Refusal> {
        let malformed = Ok(Err(crate::HANDLE_TASK_FAILED));
        let mut r = Reader::new(request.payload);
        let answer = match (request.service, request.task) {
            (ACCOUNT, PUT) => return self.put(request.user, request.payload),
            (ACCOUNT, GET) => return self.get(request.user, request.payload),
            (ACCOUNT, GET_MESSAGES) => Some(self.get_messages(request, now)?),
            (MESSAGING, 0x12) => {
                if !self.sent.allows(request.user, now) {
                    return Err(Refusal::TooMany);
                }
                self.send_message(request, reach, now)
            }
            (ACCOUNT, LIST_FRIENDS) => self.friends(request.user, request.payload, now)?,
            (STATS, 3 | 4 | 0x0B) => {
                self.drop_old_rows(now_unix())?;
                match request.task {
                    3 => self.rows_of(&mut r)?,
                    4 => self.rows_by_rank(&mut r)?,
                    _ => self.rows_by_pairs(&mut r)?,
                }
            }
            (PROFILES, 1) => match self.profiles(&mut r)? {
                Some(answer) if answer.count == 0 => return Ok(Err(NO_PROFILE)),
                other => other,
            },
            (PRESENCE, 1) => self.set_presence(request.user, &mut r),
            (PRESENCE, 2) => self.presence(&mut r, now),
            _ => return Ok(Err(crate::SERVICE_NOT_AVAILABLE)),
        };
        answer.map_or(malformed, |a| Ok(Ok(a)))
    }

    /// Keeps one PC's copy of a file: the PC (8 bytes), who may read it (0 the player, 1 everyone, 2 as before), the
    /// name with a zero, the data. Another PC's copy stays as it is: nothing a player has done is written over.
    fn put(&mut self, user: u64, payload: &[u8]) -> Result<Result<Answer, u32>, Refusal> {
        let (Some(device), Some(public @ 0..=2)) = (payload.get(..8), payload.get(8)) else {
            return Err(Refusal::Malformed);
        };
        let Some((name, data)) = file_name(&payload[9..]) else { return Err(Refusal::Malformed) };
        if data.len() > FILE {
            return Err(Refusal::Malformed);
        }
        let (id, written) = (user as i64, now_unix());
        let transaction = self.store.transaction()?;
        let (files, size): (i64, i64) = transaction.query_row(
            "SELECT count(*), ifnull(sum(length(data)), 0) FROM files
             WHERE account = ?1 AND device = ?2 AND name != ?3",
            params![id, device, name],
            |r| Ok((r.get(0)?, r.get(1)?)),
        )?;
        if files >= FILES || size + data.len() as i64 > FILES_SIZE {
            return Ok(Err(crate::SERVICE_NOT_AVAILABLE));
        }
        transaction.execute(
            "INSERT INTO files (account, device, name, public, written, data) VALUES (?1, ?2, ?3, ?4 = 1, ?5, ?6)
             ON CONFLICT DO UPDATE SET public = iif(?4 = 2, public, ?4), written = ?5, data = ?6",
            params![id, device, name, public, written, data],
        )?;
        transaction.execute(
            "DELETE FROM files WHERE account = ?1 AND device NOT IN (SELECT device FROM files WHERE account = ?1
             GROUP BY device ORDER BY max(written) DESC, device = ?2 DESC LIMIT ?3)",
            params![id, device, DEVICES],
        )?;
        if name == LEADERBOARDS {
            for row in rows(data, user) {
                transaction.execute(
                    "INSERT INTO rows (board, account, device, rating, written, columns)
                     VALUES (?1, ?2, ?3, ?4, ?5, ?6) ON CONFLICT DO UPDATE SET device = ?3, rating = ?4,
                     written = ?5, columns = ?6 WHERE device = ?3 OR rating <= ?4",
                    params![row.board, id, device, row.rating, row.written, row.columns],
                )?;
            }
        }
        if name == PUBLIC_PROFILE && data.len() == 8 + 1024 && data.starts_with(b"T6PP") {
            let version = i32::from_le_bytes(data[4..8].try_into().unwrap());
            let profile = params![id, version, &data[8..]];
            transaction.execute("INSERT OR REPLACE INTO profiles VALUES (?1, ?2, ?3)", profile)?;
        }
        transaction.commit()?;
        Ok(Ok(Answer { count: 0, results: Vec::new() }))
    }

    /// A file: whose (0: the player's own), the name with a zero. The copy written last, of whichever PC.
    fn get(&self, user: u64, payload: &[u8]) -> Result<Result<Answer, u32>, Refusal> {
        let owner = payload.get(..8).ok_or(Refusal::Malformed)?;
        let owner = match u64::from_le_bytes(owner.try_into().unwrap()) {
            0 => user,
            owner => owner,
        };
        let Some((name, [])) = file_name(&payload[8..]) else { return Err(Refusal::Malformed) };
        let data: Option<Vec<u8>> = self
            .store
            .query_row(
                "SELECT data FROM files WHERE account = ?1 AND name = ?2 AND (public OR ?3)
                 ORDER BY written DESC, rowid DESC LIMIT 1",
                params![owner as i64, name, owner == user],
                |r| r.get(0),
            )
            .optional()?;
        Ok(data.map(|results| Answer { count: 1, results }).ok_or(NO_FILE))
    }

    /// The players of these names (with commas between them), or with "*" everyone, the ones online first and then the
    /// ones seen last. For each: the user ID, whether it is online, its title, its name with a zero.
    fn friends(&self, user: u64, payload: &[u8], now: Instant) -> rusqlite::Result<Option<Answer>> {
        let Ok(names) = std::str::from_utf8(payload) else { return Ok(None) };
        let mut found: Vec<(u64, String)> = Vec::new();
        if names.trim() == "*" {
            let mut query = self.store.prepare_cached("SELECT id, name FROM accounts ORDER BY seen DESC LIMIT ?1")?;
            let rows = query.query_map([FRIENDS + 1], |r| Ok((r.get::<_, i64>(0)? as u64, r.get(1)?)))?;
            found = rows.collect::<Result<_, _>>()?;
        } else {
            let mut query = self.store.prepare_cached("SELECT id, name FROM accounts WHERE folded = ?1")?;
            for name in names.split(',').map(|n| n.trim().to_ascii_lowercase()).take(FRIENDS as usize) {
                let row = query.query_row([name], |r| Ok((r.get::<_, i64>(0)? as u64, r.get(1)?))).optional()?;
                found.extend(row.filter(|r| found.iter().all(|f| f.0 != r.0)));
            }
        }
        found.retain(|f| f.0 != user);
        let title = |id: u64| {
            self.present.get(&id).filter(|p| now.duration_since(p.seen) < PRESENT).map(|p| p.client.title)
        };
        found.sort_by_key(|f| title(f.0).is_none());
        found.truncate(FRIENDS as usize);
        let mut answer = Answer { count: found.len() as u32, results: Vec::new() };
        for (id, name) in found {
            answer.results.extend(id.to_le_bytes());
            answer.results.push(title(id).is_some().into());
            answer.results.extend(title(id).unwrap_or(0).to_le_bytes());
            answer.results.extend(name.as_bytes());
            answer.results.push(0);
        }
        Ok(Some(answer))
    }

    fn put_row(&self, out: &mut Vec<u8>, board: u32, user: u64) -> rusqlite::Result<bool> {
        let row: Option<(i64, i64, Vec<u8>, String)> = self
            .store
            .query_row(
                "SELECT rating, written, columns, name FROM rows JOIN accounts ON id = account
                 WHERE board = ?1 AND account = ?2",
                params![board, user as i64],
                |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?, r.get(3)?)),
            )
            .optional()?;
        let Some((rating, written, columns, name)) = row else { return Ok(false) };
        let rank: i64 = self.store.query_row(
            "SELECT 1 + count(*) FROM rows WHERE board = ?1 AND (rating > ?2 OR (rating = ?2 AND account < ?3))",
            params![board, rating, user as i64],
            |r| r.get(0),
        )?;
        put_u64(out, user);
        put_i64(out, rating);
        put_u64(out, rank as u64);
        put_string(out, &name);
        put_u32(out, (now_unix() - written).clamp(0, u32::MAX.into()) as u32);
        for column in columns.as_chunks::<4>().0 {
            put_i32(out, i32::from_le_bytes(*column));
        }
        Ok(true)
    }

    /// Drops the rows of the weekly, monthly and daily boards whose period is over: Demonware's leaderboards started
    /// again on Mondays, on the first of the month and each day (UTC). The boards are Multiplayer's, 30000 to 37999:
    /// a thousand for each track (the game's PeriodOver, enhanced/demonware/local_leaderboards.cpp).
    fn drop_old_rows(&self, now: i64) -> rusqlite::Result<()> {
        let day = now.div_euclid(86400) * 86400;
        let week = day - (now.div_euclid(86400) + 3).rem_euclid(7) * 86400;
        let month: i64 =
            self.store.query_row("SELECT unixepoch(?1, 'unixepoch', 'start of month')", [now], |r| r.get(0))?;
        let mut drop = self.store.prepare_cached("DELETE FROM rows WHERE board >= ?1 AND board < ?1 + 1000 AND written < ?2")?;
        for (track, start) in [(1, week), (2, month), (4, week), (5, month), (6, day), (7, day)] {
            drop.execute([FIRST_BOARD + track * 1000, start])?;
        }
        Ok(())
    }

    fn rows_of(&self, r: &mut Reader) -> rusqlite::Result<Option<Answer>> {
        let Some(board) = r.u32() else { return Ok(None) };
        let mut answer = Answer { count: 0, results: Vec::new() };
        for _ in 0..128 {
            let Some(user) = r.u64() else { break };
            answer.count += u32::from(self.put_row(&mut answer.results, board, user)?);
        }
        Ok(Some(answer))
    }

    fn rows_by_rank(&self, r: &mut Reader) -> rusqlite::Result<Option<Answer>> {
        let (Some(board), Some(first), Some(most)) = (r.u32(), r.u64(), r.u32()) else { return Ok(None) };
        let mut query = self.store.prepare_cached(
            "SELECT account FROM rows WHERE board = ?1 ORDER BY rating DESC, account LIMIT ?2 OFFSET ?3",
        )?;
        let offset = i64::try_from(first.max(1) - 1).unwrap_or(i64::MAX);
        let users: Vec<i64> =
            query.query_map(params![board, most.min(100), offset], |r| r.get(0))?.collect::<Result<_, _>>()?;
        let mut answer = Answer { count: 0, results: Vec::new() };
        for user in users {
            answer.count += u32::from(self.put_row(&mut answer.results, board, user as u64)?);
        }
        Ok(Some(answer))
    }

    fn rows_by_pairs(&self, r: &mut Reader) -> rusqlite::Result<Option<Answer>> {
        let count = r.u32().filter(|n| *n <= 128);
        let Some(users) = count.and_then(|n| (0..n).map(|_| r.u64()).collect::<Option<Vec<_>>>())
        else {
            return Ok(None);
        };
        let count = r.u32().filter(|n| *n <= 64);
        let Some(boards) = count.and_then(|n| (0..n).map(|_| r.u32()).collect::<Option<Vec<_>>>())
        else {
            return Ok(None);
        };
        let mut answer = Answer { count: 0, results: Vec::new() };
        for (board, user) in boards.iter().flat_map(|b| users.iter().map(move |u| (*b, *u))) {
            let mut row = Vec::new();
            let found = self.put_row(&mut row, board, user)?;
            put_u32(&mut answer.results, board);
            put_u32(&mut answer.results, if found { 0 } else { NO_STATS });
            if !found {
                put_u64(&mut row, user);
            }
            answer.results.extend(row);
            answer.count += 1;
        }
        Ok(Some(answer))
    }

    fn profiles(&self, r: &mut Reader) -> rusqlite::Result<Option<Answer>> {
        let mut answer = Answer { count: 0, results: Vec::new() };
        for _ in 0..32 {
            let Some(user) = r.u64() else { break };
            let profile: Option<(i32, Vec<u8>)> = self
                .store
                .query_row("SELECT version, data FROM profiles WHERE account = ?1", [user as i64], |r| {
                    Ok((r.get(0)?, r.get(1)?))
                })
                .optional()?;
            if let Some((version, data)) = profile {
                put_u64(&mut answer.results, user);
                put_i32(&mut answer.results, version);
                put_blob(&mut answer.results, &data);
                answer.count += 1;
            }
        }
        Ok(Some(answer))
    }

    /// sendGlobalInstantMessages: to those of the players who are on, in the same game
    fn send_message(&mut self, request: &Request, reach: Reach, now: Instant) -> Option<Answer> {
        let (data, to) = messages::read(request.payload, reach)?;
        for user in to {
            let on = self.present.get(&user).is_some_and(|p| now.duration_since(p.seen) < PRESENT);
            if on && user != request.user {
                self.messages.send(request.client.title, request.user, user, data, now);
            }
        }
        Some(Answer { count: 0, results: Vec::new() })
    }

    /// The messages for the player, once: for each the sender's user ID, name with a zero, and the message
    fn get_messages(&mut self, request: &Request, now: Instant) -> rusqlite::Result<Answer> {
        let mut answer = Answer { count: 0, results: Vec::new() };
        for m in self.messages.take(request.client.title, request.user, now) {
            let name: Option<String> = self
                .store
                .query_row("SELECT name FROM accounts WHERE id = ?1", [m.sender as i64], |r| r.get(0))
                .optional()?;
            let Some(name) = name else { continue };
            answer.results.extend(m.sender.to_le_bytes());
            answer.results.extend(name.as_bytes());
            answer.results.push(0);
            answer.results.extend(m.data);
            answer.count += 1;
        }
        Ok(answer)
    }

    fn set_presence(&mut self, user: u64, r: &mut Reader) -> Option<Answer> {
        r.u64()?; // always 0: the player's own
        let presence = r.blob().filter(|b| b.len() <= 32)?;
        self.present.get_mut(&user)?.presence = presence.to_vec();
        Some(Answer { count: 0, results: Vec::new() })
    }

    fn presence(&self, r: &mut Reader, now: Instant) -> Option<Answer> {
        let mut answer = Answer { count: 0, results: Vec::new() };
        for _ in 0..64 {
            let Some(user) = r.u64() else { break };
            let present = self.present.get(&user).filter(|p| now.duration_since(p.seen) < PRESENT);
            answer.results.extend([1, u8::from(present.is_some())]); // a typed boolean
            put_blob(&mut answer.results, present.map_or(&[], |p| &p.presence));
            answer.count += 1;
        }
        (answer.count != 0).then_some(answer)
    }
}

/// "name\0" of plain characters, and what follows
fn file_name(data: &[u8]) -> Option<(&str, &[u8])> {
    let end = data.iter().position(|b| *b == 0)?;
    let name = std::str::from_utf8(&data[..end]).ok()?;
    let plain = (1..=140).contains(&end) && name.bytes().all(|b| (b' '..=b'~').contains(&b));
    plain.then_some((name, &data[end + 1..]))
}

struct Row {
    board: u32,
    rating: i64,
    written: u32,
    columns: Vec<u8>,
}

/// The player's own rows in the game's leaderboards file: "T6LB", version, count, padding; each row the board, how many
/// columns, when, padding, the user ID, the rating and 16 columns
fn rows(data: &[u8], user: u64) -> Vec<Row> {
    if data.len() < 16 || !data.starts_with(b"T6LB\x01\0\0\0") {
        return Vec::new();
    }
    let u32_at = |row: &[u8], at: usize| u32::from_le_bytes(row[at..at + 4].try_into().unwrap());
    data[16..]
        .as_chunks::<ROW>()
        .0
        .iter()
        .filter(|row| row[16..24] == user.to_le_bytes())
        .map(|row| Row {
            board: u32_at(row, 0),
            rating: i64::from_le_bytes(row[24..32].try_into().unwrap()),
            written: u32_at(row, 8),
            columns: row[32..32 + 4 * u32_at(row, 4).min(16) as usize].to_vec(),
        })
        .collect()
}

#[cfg(test)]
mod tests {
    use super::*;
    use p256::ecdsa::signature::Signer;
    use p256::ecdsa::SigningKey;
    use std::net::Ipv4Addr;

    const HOME: Ipv4Addr = Ipv4Addr::new(198, 51, 100, 7);
    const ALICE: u64 = 0x0009_0000_0000_0001;
    const BOB: u64 = 0x0009_0000_0000_0002;

    struct Test {
        a: Accounts,
        now: Instant,
        time: u64,
    }

    fn key(n: u8) -> SigningKey {
        SigningKey::from_slice(&[n; 32]).unwrap()
    }

    fn public(key: &SigningKey) -> Vec<u8> {
        key.verifying_key().to_sec1_point(false).as_bytes()[1..].to_vec()
    }

    impl Test {
        fn new() -> Self {
            let a = Accounts::open(":memory:", [7; 16]).unwrap();
            let now = a.started;
            Self { a, now, time: WINDOW }
        }

        fn body(&mut self, user: u64, key: &SigningKey, what: (u8, u8), payload: &[u8]) -> Vec<u8> {
            self.time += 1;
            let mut body = MAGIC.to_vec();
            body.extend(2410u32.to_le_bytes());
            body.extend([key.to_bytes()[0]; 16]);
            body.extend([what.0, what.1]);
            body.extend(user.to_le_bytes());
            body.extend([7; 16]);
            body.extend(self.time.to_le_bytes());
            body.extend(payload);
            let signature: Signature = key.sign(&body);
            body.extend(signature.to_bytes());
            body
        }

        fn send(&mut self, body: &[u8]) -> Result<Result<Answer, u32>, Refusal> {
            let reach = Reach { ip: HOME, heard: &|_| false };
            self.a.task(&Request::read(body).ok_or(Refusal::Malformed)?, HOME, reach, self.now)
        }

        fn ask(&mut self, user: u64, n: u8, what: (u8, u8), payload: &[u8]) -> Result<Result<Vec<u8>, u32>, Refusal> {
            let body = self.body(user, &key(n), what, payload);
            self.send(&body).map(|r| r.map(|a| a.results))
        }

        fn sign_in(&mut self, user: u64, n: u8, name: &str) -> Result<String, Refusal> {
            let payload = [&public(&key(n))[..], name.as_bytes()].concat();
            self.ask(user, n, (ACCOUNT, SIGN_IN), &payload).map(|r| String::from_utf8(r.unwrap()).unwrap())
        }

        fn put(&mut self, user: u64, n: u8, device: u8, public: u8, name: &str, data: &[u8]) -> Result<(), Refusal> {
            let payload = [&[device; 8][..], &[public], name.as_bytes(), &[0], data].concat();
            self.ask(user, n, (ACCOUNT, PUT), &payload).map(|r| {
                r.unwrap();
            })
        }

        fn get(&mut self, user: u64, n: u8, owner: u64, name: &str) -> Result<Vec<u8>, u32> {
            let payload = [&owner.to_le_bytes()[..], name.as_bytes(), &[0]].concat();
            self.ask(user, n, (ACCOUNT, GET), &payload).unwrap()
        }
    }

    fn leaderboards(user: u64, list: &[(u32, i64, &[i32])]) -> Vec<u8> {
        let mut out = b"T6LB\x01\0\0\0".to_vec();
        out.extend((list.len() as u32).to_le_bytes());
        out.extend([0; 4]);
        for (board, rating, columns) in list {
            out.extend(board.to_le_bytes());
            out.extend((columns.len() as u32).to_le_bytes());
            out.extend((now_unix() as u32 - 5).to_le_bytes());
            out.extend([0; 4]);
            out.extend(user.to_le_bytes());
            out.extend(rating.to_le_bytes());
            for i in 0..16 {
                out.extend(columns.get(i).copied().unwrap_or(0).to_le_bytes());
            }
        }
        out
    }

    #[test]
    fn names_are_clean_and_one_players_each() {
        let mut t = Test::new();
        assert_eq!(t.sign_in(ALICE, 1, " ^1Al\x07ice  A^").unwrap(), "Alice A");
        assert_eq!(t.sign_in(BOB, 2, "alice a").unwrap(), "alice a 2");
        assert_eq!(t.sign_in(BOB, 2, "alice a").unwrap(), "alice a 2"); // again the same
        assert_eq!(t.sign_in(ALICE, 1, "").unwrap(), "Player");
        assert_eq!(t.sign_in(BOB, 2, "alice a").unwrap(), "alice a");
        assert_eq!(t.sign_in(BOB, 2, &"x".repeat(60)).unwrap(), "x".repeat(NAME));
        assert_eq!(t.sign_in(ALICE, 1, &"x".repeat(60)).unwrap(), "x".repeat(NAME - 2) + " 2");
        assert_eq!(t.a.count(), 2);
        t.sign_in(ALICE, 1, "").unwrap();
        assert!(t.a.forget("PLAYER").unwrap() && !t.a.forget("nobody").unwrap());
        assert_eq!(t.a.count(), 1);
    }

    #[test]
    fn an_account_is_its_keys() {
        let mut t = Test::new();
        assert_eq!(t.ask(ALICE, 1, (ACCOUNT, GET), &[0; 8]), Err(Refusal::NotYours)); // not there yet
        t.sign_in(ALICE, 1, "Alice").unwrap();
        assert_eq!(t.sign_in(ALICE, 2, "Mallory"), Err(Refusal::NotYours));
        assert_eq!(t.put(ALICE, 2, 1, 1, "stats", b"none"), Err(Refusal::NotYours));
        for id in [5, 0x0009 << 48, 0x0010_0000_0000_0001] {
            assert_eq!(t.sign_in(id, 3, "Odd"), Err(Refusal::Malformed));
        }
    }

    #[test]
    fn a_request_is_taken_once_and_whole() {
        let mut t = Test::new();
        t.sign_in(ALICE, 1, "Alice").unwrap();
        let put = [&[1; 8][..], &[0], b"stats\0", b"level 5"].concat();
        let body = t.body(ALICE, &key(1), (ACCOUNT, PUT), &put);
        for at in [8, 24, 26, 34, 50, 70, body.len() - 65, body.len() - 1] {
            let mut changed = body.clone();
            changed[at] ^= 1;
            assert!(t.send(&changed).is_err(), "{at}");
        }
        assert!(t.send(&body).is_ok());
        assert_eq!(t.send(&body).err(), Some(Refusal::Stale)); // sent again by someone who read it
        let later = t.body(ALICE, &key(1), (ACCOUNT, PUT), &put);
        t.now += Duration::from_millis(2 * WINDOW);
        assert_eq!(t.send(&later).err(), Some(Refusal::Stale));
        for n in 0..HEADER + SIGNATURE {
            assert!(Request::read(&body[..n]).is_none());
        }
    }

    #[test]
    fn files_are_kept_for_each_pc() {
        let mut t = Test::new();
        t.sign_in(ALICE, 1, "Alice").unwrap();
        t.sign_in(BOB, 2, "Bob").unwrap();
        assert_eq!(t.get(ALICE, 1, 0, "stats"), Err(NO_FILE));
        t.put(ALICE, 1, 1, 1, "stats", b"level 50").unwrap();
        t.put(ALICE, 1, 1, 0, "secret", b"classes").unwrap();
        assert_eq!(t.get(ALICE, 1, 0, "stats").unwrap(), b"level 50");
        assert_eq!(t.get(BOB, 2, ALICE, "stats").unwrap(), b"level 50");
        assert_eq!(t.get(BOB, 2, ALICE, "secret"), Err(NO_FILE));
        t.put(ALICE, 1, 1, 2, "stats", b"level 51").unwrap(); // who may read it stays as it was
        assert_eq!(t.get(BOB, 2, ALICE, "stats").unwrap(), b"level 51");
        // a second PC's file doesn't replace the first's
        t.put(ALICE, 1, 2, 1, "stats", b"level 1").unwrap();
        let copies: i64 =
            t.a.store.query_row("SELECT count(*) FROM files WHERE name = 'stats'", [], |r| r.get(0)).unwrap();
        assert_eq!(copies, 2);
        for device in 3..9 {
            t.put(ALICE, 1, device, 1, "stats", b"x").unwrap();
        }
        let devices: i64 =
            t.a.store.query_row("SELECT count(DISTINCT device) FROM files", [], |r| r.get(0)).unwrap();
        assert_eq!(devices, DEVICES);
        assert_eq!(t.put(ALICE, 1, 8, 1, "big", &vec![0; FILE + 1]), Err(Refusal::Malformed));
        assert_eq!(t.put(ALICE, 1, 8, 3, "odd", b""), Err(Refusal::Malformed));
        assert_eq!(t.put(ALICE, 1, 8, 1, "", b""), Err(Refusal::Malformed));
    }

    #[test]
    fn leaderboards_start_again() {
        let mut t = Test::new();
        t.sign_in(ALICE, 1, "Alice").unwrap();
        // all time, weekly, monthly, the prestige ones, daily; a board of another game's numbers
        let boards = [30001, 31001, 32001, 33001, 34001, 35001, 36001, 37001, 38001, 1001];
        let file = leaderboards(ALICE, &boards.map(|b| (b, 1, &[][..])));
        t.put(ALICE, 1, 1, 0, LEADERBOARDS, &file).unwrap();
        // written Wednesday, 30 December 2026, 12:00
        t.a.store.execute("UPDATE rows SET written = 1798632000", []).unwrap();
        let left = |now: i64| -> Vec<u32> {
            t.a.drop_old_rows(now).unwrap();
            let mut query = t.a.store.prepare("SELECT board FROM rows ORDER BY board").unwrap();
            query.query_map([], |r| r.get(0)).unwrap().collect::<Result<_, _>>().unwrap()
        };
        let day = 86400;
        assert_eq!(left(1798632000 + day / 2 - 1).len(), 10);
        assert_eq!(left(1798632000 + day / 2), [1001, 30001, 31001, 32001, 33001, 34001, 35001, 38001]); // Thursday
        assert_eq!(left(1798632000 + day / 2 + day), [1001, 30001, 31001, 33001, 34001, 38001]); // January
        assert_eq!(left(1798632000 + day / 2 + 4 * day - 1), [1001, 30001, 31001, 33001, 34001, 38001]); // Sunday
        assert_eq!(left(1798632000 + day / 2 + 4 * day), [1001, 30001, 33001, 38001]); // Monday
    }

    #[test]
    fn leaderboards_rank_every_player() {
        let mut t = Test::new();
        t.sign_in(ALICE, 1, "Alice").unwrap();
        t.sign_in(BOB, 2, "Bob").unwrap();
        t.put(ALICE, 1, 1, 0, LEADERBOARDS, &leaderboards(ALICE, &[(3, 100, &[1, -2]), (4, 7, &[])])).unwrap();
        // rows with someone else's ID in one's own file don't count
        let mut file = leaderboards(BOB, &[(3, 200, &[5])]);
        file.extend(&leaderboards(ALICE, &[(3, 1, &[])])[16..]);
        t.put(BOB, 2, 1, 0, LEADERBOARDS, &file).unwrap();

        let mut ask = Vec::new();
        put_u32(&mut ask, 3);
        put_u64(&mut ask, 1);
        put_u32(&mut ask, 50);
        let answer = t.ask(BOB, 2, (STATS, 4), &ask).unwrap().unwrap();
        let mut r = Reader::new(&answer);
        let rows = [(BOB, 200, 1, "Bob", &[5][..]), (ALICE, 100, 2, "Alice", &[1, -2])];
        for (user, rating, rank, name, columns) in rows {
            assert_eq!((r.u64(), r.i64(), r.u64()), (Some(user), Some(rating), Some(rank)));
            assert_eq!(r.string(), Some(name));
            assert!((5..60).contains(&r.u32().unwrap()));
            assert!(columns.iter().all(|c| r.i32() == Some(*c)));
        }
        assert!(r.rest().is_empty());

        // another PC with less doesn't take the row away, the same one may lower it
        t.put(ALICE, 1, 2, 0, LEADERBOARDS, &leaderboards(ALICE, &[(3, 10, &[])])).unwrap();
        let rating = |t: &Test| -> i64 {
            t.a.store
                .query_row("SELECT rating FROM rows WHERE board = 3 AND account = ?1", [ALICE as i64], |r| r.get(0))
                .unwrap()
        };
        assert_eq!(rating(&t), 100);
        t.put(ALICE, 1, 1, 0, LEADERBOARDS, &leaderboards(ALICE, &[(3, 90, &[])])).unwrap();
        assert_eq!(rating(&t), 90);

        let mut pairs = Vec::new();
        put_u32(&mut pairs, 2);
        put_u64(&mut pairs, ALICE);
        put_u64(&mut pairs, 99);
        put_u32(&mut pairs, 1);
        put_u32(&mut pairs, 3);
        let answer = t.ask(BOB, 2, (STATS, 0x0B), &pairs).unwrap().unwrap();
        let mut r = Reader::new(&answer);
        assert_eq!((r.u32(), r.u32(), r.u64(), r.i64(), r.u64()), (Some(3), Some(0), Some(ALICE), Some(90), Some(2)));
        let end = &answer[answer.len() - 19..];
        let mut r = Reader::new(end);
        assert_eq!((r.u32(), r.u32(), r.u64()), (Some(3), Some(NO_STATS), Some(99)));
        for n in 0..pairs.len() {
            assert_eq!(t.ask(BOB, 2, (STATS, 0x0B), &pairs[..n]).unwrap(), Err(4));
        }
    }

    #[test]
    fn profiles_and_presence_of_others() {
        let mut t = Test::new();
        t.sign_in(ALICE, 1, "Alice").unwrap();
        t.sign_in(BOB, 2, "Bob").unwrap();
        let mut ask = Vec::new();
        put_u64(&mut ask, ALICE);
        put_u64(&mut ask, 77);
        assert_eq!(t.ask(BOB, 2, (PROFILES, 1), &ask).unwrap(), Err(NO_PROFILE));
        let profile = [&b"T6PP\x02\0\0\0"[..], &[9; 1024]].concat();
        t.put(ALICE, 1, 1, 0, PUBLIC_PROFILE, &profile).unwrap();
        let answer = t.ask(BOB, 2, (PROFILES, 1), &ask).unwrap().unwrap();
        let mut r = Reader::new(&answer);
        assert_eq!((r.u64(), r.i32(), r.blob()), (Some(ALICE), Some(2), Some(&[9; 1024][..])));

        let mut set = Vec::new();
        put_u64(&mut set, 0);
        put_blob(&mut set, b"in a lobby");
        t.ask(ALICE, 1, (PRESENCE, 1), &set).unwrap().unwrap();
        let answer = t.ask(BOB, 2, (PRESENCE, 2), &ask).unwrap().unwrap();
        assert_eq!(answer, [&[1, 1, 19, 8, 10, 0, 0, 0][..], b"in a lobby", &[1, 0, 19, 8, 0, 0, 0, 0]].concat());
        t.now += Duration::from_secs(101); // Alice's game is gone
        t.time += 101_000;
        let answer = t.ask(BOB, 2, (PRESENCE, 2), &ask).unwrap().unwrap();
        assert_eq!(answer[..2], [1, 0]);
    }

    #[test]
    fn messages_reach_the_other_once() {
        let mut t = Test::new();
        t.sign_in(ALICE, 1, "Alice").unwrap();
        t.sign_in(BOB, 2, "Bob").unwrap();
        let send = |t: &mut Test, kind: u8, what: u8, size: usize, to: &[u64]| {
            let mut message = vec![0x31, kind, what, 0, 0, 0];
            message.resize(size, 5);
            let mut payload = Vec::new();
            put_blob(&mut payload, &message);
            to.iter().for_each(|u| put_u64(&mut payload, *u));
            t.ask(ALICE, 1, (MESSAGING, 0x12), &payload)
        };
        let get = |t: &mut Test, user, n| t.ask(user, n, (ACCOUNT, GET_MESSAGES), &[]).unwrap().unwrap();
        // a request, sent twice, and an answer, whose public address becomes the one it came from
        for what in [0, 0, 1] {
            send(&mut t, 0x66, what, messages::SIZE, &[BOB, ALICE, 77]).unwrap().unwrap();
        }
        let got = get(&mut t, BOB, 2);
        let one = 8 + 6 + messages::SIZE;
        assert_eq!(got.len(), 2 * one);
        assert_eq!(got[..14], [&ALICE.to_le_bytes()[..], b"Alice\0"].concat());
        assert_eq!((got[14..20].to_vec(), got[one + 16]), (vec![0x31, 0x66, 0, 0, 0, 0], 1));
        assert!(got[20..one].iter().all(|b| *b == 5) && got[one..].windows(4).any(|w| w == HOME.octets()));
        assert!(get(&mut t, BOB, 2).is_empty() && get(&mut t, ALICE, 1).is_empty());
        // nothing that another game would do something else for
        for (kind, what, size) in [(0x6C, 0, messages::SIZE), (0x66, 3, messages::SIZE), (0x66, 0, 90)] {
            assert_eq!(send(&mut t, kind, what, size, &[BOB]).unwrap(), Err(crate::HANDLE_TASK_FAILED));
        }
        assert!(send(&mut t, 0x66, 0, messages::SIZE, &[]).unwrap().is_err());
        send(&mut t, 0x66, 2, messages::SIZE, &[BOB]).unwrap().unwrap();
        t.now += Duration::from_secs(61);
        t.time += 61_000;
        assert!(get(&mut t, BOB, 2).is_empty()); // too old
        let many = (0..=MESSAGES_A_MINUTE).map(|_| send(&mut t, 0x66, 2, messages::SIZE, &[BOB])).find(Result::is_err);
        assert_eq!(many, Some(Err(Refusal::TooMany)));
    }

    #[test]
    fn friends_are_by_name_or_everyone() {
        let mut t = Test::new();
        t.sign_in(BOB, 2, "Bob").unwrap();
        t.now += PRESENT;
        t.time += 100_000;
        t.sign_in(ALICE + 9, 3, "Carol").unwrap();
        t.sign_in(ALICE, 1, "Alice").unwrap();
        let mut ask = |names: &str| {
            let list = t.ask(ALICE, 1, (ACCOUNT, LIST_FRIENDS), names.as_bytes()).unwrap().unwrap();
            let mut out = Vec::new();
            let mut rest = &list[..];
            while !rest.is_empty() {
                let end = 13 + rest[13..].iter().position(|b| *b == 0).unwrap();
                let title = u32::from_le_bytes(rest[9..13].try_into().unwrap());
                out.push((String::from_utf8(rest[13..end].to_vec()).unwrap(), rest[8], title));
                rest = &rest[end + 1..];
            }
            out
        };
        let (carol, bob) = (("Carol".to_string(), 1, 2410), ("Bob".to_string(), 0, 0));
        assert_eq!(ask("*"), [carol.clone(), bob.clone()]);
        assert_eq!(ask("bob, CAROL,nobody,alice,bob"), [carol, bob.clone()]);
        assert_eq!(ask("Bob"), [bob]);
        assert!(ask("").is_empty());
    }

    #[test]
    fn not_too_many() {
        let mut t = Test::new();
        for n in 1..=ACCOUNTS_AN_HOUR as u8 {
            t.sign_in(ALICE + u64::from(n), n, "Many").unwrap();
        }
        assert_eq!(t.sign_in(BOB + 100, 90, "Many"), Err(Refusal::TooMany));
        t.sign_in(ALICE + 1, 1, "Many").unwrap(); // one that is there may still
        let result = (0..REQUESTS_A_MINUTE).map(|_| t.sign_in(ALICE + 1, 1, "Many")).find(Result::is_err);
        assert_eq!(result, Some(Err(Refusal::TooMany)));
    }
}
