//! Messages between two players' games: an invitation to a party, a request to join one, and the answer to it
//! (docs/online-server.md, "Parties"). bdMessaging's global instant messages, kept until the other's game asks.

use crate::buffer::Reader;
use crate::matchmaking::{public_host, Reach};
use std::collections::{HashMap, VecDeque};
use std::time::{Duration, Instant};

/// "1" (a message for the server's code), the kind, and the message
pub const SIZE: usize = 2 + 0x60;
/// Only this kind goes to others: the game does as some of the rest say, console commands among them
const JOIN: [u8; 2] = [0x31, 0x66];
/// Whether it is a request (0), the answer (1) or an invitation (2)
const WHAT: std::ops::Range<usize> = 2..6;
const ANSWER: u32 = 1;
const INVITATION: u32 = 2;
/// The address of the lobby's host in the message
const HOST: usize = 2 + 0x20;

const KEPT: Duration = Duration::from_secs(60);
const WAITING: usize = 8;
/// A lobby's worth of players
const RECIPIENTS: usize = 18;

pub struct Message {
    pub sender: u64,
    pub data: [u8; SIZE],
    sent: Instant,
}

/// By the title and the user ID of who gets them
#[derive(Default)]
pub struct Messages(HashMap<(u32, u64), VecDeque<Message>>);

/// A message and the players it is for, as the game sends it
pub fn read(payload: &[u8], reach: Reach) -> Option<([u8; SIZE], Vec<u64>)> {
    let mut r = Reader::new(payload);
    let mut data: [u8; SIZE] = r.blob()?.try_into().ok()?;
    let what = u32::from_le_bytes(data[WHAT].try_into().unwrap());
    if data[..2] != JOIN || what > INVITATION {
        return None;
    }
    if what == ANSWER {
        public_host(&mut data[HOST..], reach);
    }
    let mut to = Vec::new();
    while let (Some(user), true) = (r.u64(), to.len() < RECIPIENTS) {
        to.push(user);
    }
    (!to.is_empty()).then_some((data, to))
}

impl Messages {
    pub fn send(&mut self, title: u32, sender: u64, to: u64, data: [u8; SIZE], now: Instant) {
        if self.0.len() > 10_000 {
            self.0.retain(|_, m| m.back().is_some_and(|m| now.duration_since(m.sent) < KEPT));
        }
        let waiting = self.0.entry((title, to)).or_default();
        // one of each kind from each player: the newest says it all, and nobody fills another's place
        waiting.retain(|m| now.duration_since(m.sent) < KEPT && (m.sender != sender || m.data[WHAT] != data[WHAT]));
        if waiting.len() < WAITING {
            waiting.push_back(Message { sender, data, sent: now });
        }
    }

    pub fn take(&mut self, title: u32, user: u64, now: Instant) -> Vec<Message> {
        let waiting = self.0.remove(&(title, user)).unwrap_or_default();
        waiting.into_iter().filter(|m| now.duration_since(m.sent) < KEPT).collect()
    }
}
