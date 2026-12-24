//! bdGroup (Demonware service 0x1C): how many players are online and in each playlist, for the menus' player counts.
//!
//! A game puts its player in numbered groups (online, one for each playlist, and so on), and asks for groups' counts.

use crate::buffer::{put_u32, Reader};
use crate::matchmaking::{Answer, Client, Error};
use std::collections::HashMap;
use std::time::{Duration, Instant};

pub const SERVICE: u8 = 0x1C;
const SET: u8 = 1;
const COUNTS: u8 = 4;
/// The client's table of groups
const GROUPS: u32 = 1024;
/// As matchmaking's
const LIFETIME: Duration = Duration::from_secs(100);
const CLIENTS: usize = 100_000;

#[derive(Default)]
pub struct Groups {
    clients: HashMap<Client, (Instant, Vec<u32>)>,
}

impl Groups {
    pub fn task(&mut self, client: Client, task: u8, payload: &[u8], now: Instant) -> Result<Answer, Error> {
        let mut groups = Reader::new(payload).u32s(GROUPS as usize).ok_or(Error::Malformed)?;
        if groups.iter().any(|g| *g >= GROUPS) {
            return Err(Error::Malformed);
        }
        self.clients.retain(|_, (seen, _)| now.duration_since(*seen) < LIFETIME);
        let mut answer = Answer { count: 0, results: Vec::new() };
        match task {
            SET if self.clients.len() < CLIENTS || self.clients.contains_key(&client) => {
                groups.sort_unstable();
                groups.dedup();
                self.clients.insert(client, (now, groups));
            }
            SET => return Err(Error::Full),
            COUNTS => {
                let mut counts = vec![0; GROUPS as usize];
                for (_, (_, members)) in self.clients.iter().filter(|(c, _)| c.title == client.title) {
                    members.iter().for_each(|g| counts[*g as usize] += 1);
                }
                for group in &groups {
                    put_u32(&mut answer.results, *group);
                    put_u32(&mut answer.results, counts[*group as usize]);
                }
                answer.count = groups.len() as u32;
            }
            _ => return Err(Error::Malformed),
        }
        Ok(answer)
    }

    pub fn alive(&mut self, client: Client, now: Instant) {
        if let Some((seen, _)) = self.clients.get_mut(&client) {
            *seen = now;
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn client(title: u32, n: u8) -> Client {
        Client { title, token: [n; 16] }
    }

    fn list(groups: &[u32]) -> Vec<u8> {
        let mut out = vec![108, 8];
        out.extend((groups.len() as u32 * 4).to_le_bytes());
        out.extend((groups.len() as u32).to_le_bytes());
        groups.iter().for_each(|g| out.extend(g.to_le_bytes()));
        out
    }

    fn counts(g: &mut Groups, title: u32, groups: &[u32], now: Instant) -> Vec<u32> {
        let answer = g.task(client(title, 99), COUNTS, &list(groups), now).ok().unwrap();
        let mut r = Reader::new(&answer.results);
        groups.iter().map(|id| (r.u32() == Some(*id)).then(|| r.u32().unwrap()).unwrap()).collect()
    }

    #[test]
    fn players_are_counted_while_they_are_on() {
        let (mut g, now) = (Groups::default(), Instant::now());
        g.task(client(2410, 1), SET, &list(&[0, 293, 293]), now).ok().unwrap();
        g.task(client(2410, 2), SET, &list(&[0]), now).ok().unwrap();
        g.task(client(2405, 3), SET, &list(&[0]), now).ok().unwrap();
        assert_eq!(counts(&mut g, 2410, &[0, 293, 5], now), [2, 1, 0]);
        g.alive(client(2410, 1), now + LIFETIME / 2);
        assert_eq!(counts(&mut g, 2410, &[0, 293], now + LIFETIME), [1, 1]);
        g.task(client(2410, 1), SET, &list(&[]), now + LIFETIME).ok().unwrap();
        assert_eq!(counts(&mut g, 2410, &[0], now + LIFETIME), [0]);
    }

    #[test]
    fn malformed() {
        let (mut g, now) = (Groups::default(), Instant::now());
        let good = list(&[0, 1023]);
        for n in 0..good.len() {
            assert!(g.task(client(2410, 1), SET, &good[..n], now).is_err());
        }
        assert!(g.task(client(2410, 1), SET, &list(&[1024]), now).is_err());
        assert!(g.task(client(2410, 1), 9, &good, now).is_err());
    }
}
