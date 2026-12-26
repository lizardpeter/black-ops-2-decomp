//! The messages of the day: a folder with a text file for each (docs/online-server.md, "The message of the day").
//!
//! A game asks for its message once, as it starts, and shows one whose version is higher than the last it showed. So
//! a message's version is the time its showing began, and each showing is seen once, whatever was shown before it.

use std::collections::BTreeMap;
use std::fmt::Write;
use std::path::{Path, PathBuf};
use std::time::{Duration, Instant, SystemTime};

/// The client's buffers (s_motd), each with a zero at the end
const LONGEST_TITLE: usize = 63;
const LONGEST_TEXT: usize = 1023;
/// "motd_" and this is the image's name: 31 characters there
const LONGEST_ID: usize = 26;
/// The client's download buffer has 128 KB, and it takes a full one for a file that didn't fit
const LARGEST_IMAGE: usize = 128 * 1024 - 1;
/// The picture the game makes itself (enhanced/demonware/local_motd_image.cpp)
const GLOBE: &str = "motd_local";
/// How old the library may be before the folder is looked at again
const FRESH: Duration = Duration::from_secs(5);
const DAY: i64 = 24 * 60 * 60;
/// Versions count minutes from 2025-01-01. The menu hands the version it has shown back to the game as text, made from
/// a 32-bit float with "%0.8g" (hks_obj_tolstring, 14067EB00): a higher number than this comes out as another one, and
/// the message is shown again and again. This lasts until 2056.
const FIRST_MINUTE: i64 = 1_735_689_600;
const HIGHEST_VERSION: i64 = 1 << 24;
/// Above those of the messages the game has itself (enhanced/demonware/local_motd.cpp)
const LOWEST_VERSION: i64 = 10;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Game {
    Multiplayer,
    Zombies,
}

impl Game {
    pub fn from_name(name: &str) -> Option<Game> {
        match name {
            "mp" => Some(Game::Multiplayer),
            "zm" => Some(Game::Zombies),
            _ => None,
        }
    }
}

#[derive(Clone, Copy, Debug, PartialEq)]
enum When {
    /// In the library, not shown
    Never,
    /// Seconds, from and to (not included)
    Dates(i64, i64),
    /// The first and the last day, each a month and a day
    Yearly((u32, u32), (u32, u32)),
}

#[derive(Clone, Debug, PartialEq)]
enum Image {
    None,
    Globe,
    Png(Vec<u8>),
}

#[derive(Clone, Debug, PartialEq)]
struct Message {
    title: String,
    text: String,
    image: Image,
    multiplayer: bool,
    zombies: bool,
    when: When,
}

/// A date's days since 1970-01-01 (Howard Hinnant's days_from_civil)
fn days(year: i64, month: u32, day: u32) -> i64 {
    let year = if month <= 2 { year - 1 } else { year };
    let era = year.div_euclid(400);
    let of_era = year.rem_euclid(400);
    let of_year = (153 * ((i64::from(month) + 9) % 12) + 2) / 5 + i64::from(day) - 1;
    era * 146_097 + of_era * 365 + of_era / 4 - of_era / 100 + of_year - 719_468
}

/// The year, month and day of a number of days since 1970-01-01
fn civil(days: i64) -> (i64, u32, u32) {
    let days = days + 719_468;
    let era = days.div_euclid(146_097);
    let of_era = days.rem_euclid(146_097);
    let year = (of_era - of_era / 1460 + of_era / 36_524 - of_era / 146_096) / 365;
    let of_year = of_era - (365 * year + year / 4 - year / 100);
    let month = (5 * of_year + 2) / 153;
    let day = (of_year - (153 * month + 2) / 5 + 1) as u32;
    let month = if month < 10 { month + 3 } else { month - 9 } as u32;
    (era * 400 + year + i64::from(month <= 2), month, day)
}

fn digits(text: &str, count: usize) -> Option<u32> {
    (text.len() == count && text.bytes().all(|b| b.is_ascii_digit())).then(|| text.parse().ok())?
}

/// "2026-12-17", or "2026-12-17 18:30": its seconds, and whether it is a whole day. UTC.
fn moment(text: &str) -> Option<(i64, bool)> {
    let (date, time) = text.split_once(' ').map_or((text, None), |(d, t)| (d, Some(t)));
    let mut parts = date.split('-');
    let (year, month, day) =
        (digits(parts.next()?, 4)?, digits(parts.next()?, 2)?, digits(parts.next()?, 2)?);
    let day_number = days(i64::from(year), month, day);
    if parts.next().is_some() || civil(day_number) != (i64::from(year), month, day) {
        return None;
    }
    let seconds = match time {
        None => 0,
        Some(time) => {
            let (hour, minute) = time.trim().split_once(':')?;
            let (hour, minute) = (digits(hour, 2)?, digits(minute, 2)?);
            (hour < 24 && minute < 60).then_some(i64::from(hour * 3600 + minute * 60))?
        }
    };
    Some((day_number * DAY + seconds, time.is_none()))
}

/// "12-17", a day of any year
fn month_day(text: &str) -> Option<(u32, u32)> {
    let (month, day) = text.trim().split_once('-')?;
    let (month, day) = (digits(month, 2)?, digits(day, 2)?);
    (civil(days(2000, month, day)) == (2000, month, day)).then_some((month, day))
}

impl When {
    /// The showings around a time, each with its start and end
    fn showings(self, at: i64) -> Vec<(i64, i64)> {
        match self {
            When::Never => Vec::new(),
            When::Dates(from, to) => vec![(from, to)],
            When::Yearly(first, last) => {
                let year = civil(at.div_euclid(DAY)).0;
                (year - 2..=year + 1)
                    .map(|y| {
                        let ends = if last < first { y + 1 } else { y };
                        // (February 29th is March 1st in the other years)
                        (days(y, first.0, first.1) * DAY, (days(ends, last.0, last.1) + 1) * DAY)
                    })
                    .collect()
            }
        }
    }
}

/// The version of a showing, from when it began
fn version(since: i64) -> i64 {
    ((since - FIRST_MINUTE).div_euclid(60)).clamp(LOWEST_VERSION, HIGHEST_VERSION)
}

/// What a text file says: lines of "name: value", an empty line, and the message
fn parse(contents: &str, image: impl Fn(&str) -> Result<Vec<u8>, String>) -> Result<Message, String> {
    let contents = contents.trim_start_matches('\u{feff}').replace("\r\n", "\n");
    let (head, text) = contents.split_once("\n\n").ok_or("no empty line between the settings and the message")?;
    let text = text.lines().map(str::trim_end).collect::<Vec<_>>().join("\n");
    let mut message = Message {
        title: String::new(),
        text: text.trim_matches('\n').to_string(),
        image: Image::None,
        multiplayer: true,
        zombies: true,
        when: When::Never,
    };
    let (mut from, mut until, mut yearly) = (None, None, None);
    let mut seen = Vec::new();
    for line in head.lines().filter(|l| !l.starts_with('#')) {
        let (name, value) = line.split_once(':').ok_or_else(|| format!("no \"name: value\": {line}"))?;
        let (name, value) = (name.trim(), value.trim());
        if seen.contains(&name) {
            return Err(format!("{name} is there twice"));
        }
        seen.push(name);
        let bad = || format!("can't read {name}: {value}");
        match name {
            "title" => message.title = value.to_string(),
            "image" if value == "globe" => message.image = Image::Globe,
            "image" => message.image = Image::Png(image(value)?),
            "games" => {
                let games: Option<Vec<Game>> = value.split_whitespace().map(Game::from_name).collect();
                let games = games.filter(|g| !g.is_empty()).ok_or_else(bad)?;
                message.multiplayer = games.contains(&Game::Multiplayer);
                message.zombies = games.contains(&Game::Zombies);
            }
            "from" => from = Some(moment(value).ok_or_else(bad)?),
            "until" => until = Some(moment(value).ok_or_else(bad)?),
            "every year" => {
                let days = value.split_once(" to ").and_then(|(a, b)| Some((month_day(a)?, month_day(b)?)));
                yearly = Some(days.ok_or_else(bad)?);
            }
            "source" => {} // where it is from: for whoever reads the file
            _ => return Err(format!("no setting is called {name}")),
        }
    }
    message.when = match (from, until, yearly) {
        (None, None, None) => When::Never,
        (None, None, Some((first, last))) => When::Yearly(first, last),
        (Some((from, _)), until, None) => {
            // "until" a day is until its end
            let to = until.map_or(i64::MAX, |(to, whole_day)| if whole_day { to + DAY } else { to });
            if to <= from {
                return Err("until is before from".into());
            }
            When::Dates(from, to)
        }
        (None, Some(_), None) => return Err("until needs from".into()),
        _ => return Err("either every year, or from and until".into()),
    };
    // The client takes strings as they are written: there is no way to escape anything
    for (what, value, longest) in
        [("title", &message.title, LONGEST_TITLE), ("message", &message.text, LONGEST_TEXT)]
    {
        if value.is_empty() {
            return Err(format!("no {what}"));
        }
        if value.len() > longest {
            return Err(format!("the {what} has {} bytes, and the game has room for {longest}", value.len()));
        }
        if let Some(c) = value.chars().find(|&c| c == '"' || c == '\\' || (c.is_control() && c != '\n')) {
            return Err(format!("the game can't show {c:?} in a {what} (use ' for quotes)"));
        }
    }
    Ok(message)
}

/// What the game's viewer can show: a PNG of 256 x 256, 8 bits each of red, green, blue and alpha
fn check_png(data: &[u8]) -> Result<(), String> {
    if data.len() > LARGEST_IMAGE {
        return Err(format!("{} bytes, and the game has room for {LARGEST_IMAGE}", data.len()));
    }
    if data.len() < 33 || data[..8] != *b"\x89PNG\r\n\x1a\n" || data[12..16] != *b"IHDR" {
        return Err("not a PNG".into());
    }
    let number = |at: usize| u32::from_be_bytes(data[at..at + 4].try_into().unwrap());
    if (number(16), number(20)) != (256, 256) {
        return Err(format!("{} x {}, not 256 x 256", number(16), number(20)));
    }
    if data[24..29] != [8, 6, 0, 0, 0] {
        return Err("not 8-bit RGBA without interlacing (an image without alpha comes out wrong in the game)".into());
    }
    Ok(())
}

#[derive(Default)]
pub struct Library {
    folder: PathBuf,
    messages: BTreeMap<String, Message>,
    /// Each file's name, size and time, as they were read
    files: Vec<(PathBuf, u64, Option<SystemTime>)>,
    looked: Option<Instant>,
}

impl Library {
    pub fn new(folder: impl Into<PathBuf>) -> Library {
        Library { folder: folder.into(), ..Library::default() }
    }

    fn scan(&self) -> Vec<(PathBuf, u64, Option<SystemTime>)> {
        let mut files: Vec<_> = [self.folder.clone(), self.folder.join("images")]
            .iter()
            .filter_map(|folder| std::fs::read_dir(folder).ok())
            .flat_map(|entries| entries.flatten())
            .filter_map(|e| e.metadata().ok().filter(|m| m.is_file()).map(|m| (e.path(), m.len(), m.modified().ok())))
            .collect();
        files.sort();
        files
    }

    /// Reads the folder again when it has changed: what is wrong with the files that can't be used. A message whose
    /// file has gone wrong stays as it was.
    pub fn refresh(&mut self, now: Instant) -> Vec<String> {
        if self.looked.is_some_and(|looked| now.saturating_duration_since(looked) < FRESH) {
            return Vec::new();
        }
        self.looked = Some(now);
        let files = self.scan();
        if files == self.files {
            return Vec::new();
        }
        let (mut messages, mut wrong) = (BTreeMap::new(), Vec::new());
        for (path, ..) in files.iter().filter(|(p, ..)| p.parent() == Some(&self.folder)) {
            if path.extension().is_none_or(|e| e != "txt") {
                continue;
            }
            let id = path.file_stem().unwrap_or_default().to_string_lossy().into_owned();
            match self.read(path, &id) {
                Ok(message) => {
                    messages.insert(id, message);
                }
                Err(why) => {
                    wrong.push(format!("{}: {why}", path.display()));
                    if let Some(before) = self.messages.remove(&id) {
                        messages.insert(id, before);
                    }
                }
            }
        }
        self.files = files;
        self.messages = messages;
        wrong
    }

    fn read(&self, path: &Path, id: &str) -> Result<Message, String> {
        let plain = |c: char| c.is_ascii_lowercase() || c.is_ascii_digit() || c == '-' || c == '_';
        if id.len() > LONGEST_ID || !id.chars().all(plain) || id == "local" {
            return Err(format!("a name has up to {LONGEST_ID} small letters, digits, - and _"));
        }
        let contents = std::fs::read_to_string(path).map_err(|e| e.to_string())?;
        parse(&contents, |name| {
            if Path::new(name).file_name().is_none_or(|n| n != name) {
                return Err(format!("{name} isn't the name of a file in images"));
            }
            let data = std::fs::read(self.folder.join("images").join(name)).map_err(|e| format!("{name}: {e}"))?;
            check_png(&data).map_err(|why| format!("{name}: {why}"))?;
            Ok(data)
        })
    }

    /// The message a game shows at a time: the one whose showing began last. With its showing.
    fn chosen(&self, game: Game, at: i64) -> Option<(&str, i64, i64)> {
        self.messages
            .iter()
            .filter(|(_, m)| if game == Game::Zombies { m.zombies } else { m.multiplayer })
            .flat_map(|(id, m)| m.when.showings(at).into_iter().map(move |(from, to)| (id.as_str(), from, to)))
            .filter(|&(_, from, to)| from <= at && at < to)
            .max_by_key(|&(id, from, _)| (from, id))
    }

    /// Since when it has been the one: it may have come back after another's showing
    fn since(&self, game: Game, at: i64) -> Option<i64> {
        let chosen = self.chosen(game, at)?;
        let mut since = at;
        loop {
            // the last time anything began or ended
            let change = self
                .messages
                .values()
                .flat_map(|m| m.when.showings(since))
                .flat_map(|(from, to)| [from, to])
                .filter(|&t| t <= since)
                .max()
                .unwrap_or(chosen.1);
            if change <= chosen.1 || self.chosen(game, change - 1) != Some(chosen) {
                return Some(change);
            }
            since = change - 1;
        }
    }

    /// What the game reads (MOTD_Parse, src/ui/ui_motd.cpp), or none
    pub fn message(&self, game: Game, now: i64) -> Option<String> {
        let (id, _, to) = self.chosen(game, now)?;
        let message = &self.messages[id];
        let mut json = format!(
            "{{\"version\":3,\"motdVersion\":{},\"singleView\":true,\"expiration\":{},\"imageCategory\":0,\
             \"data\":[{{\"vis\":\"MOTD_ShowDefaultMsg\",\"motd\":{{\"title\":\"{}\",\"message\":\"{}\"",
            version(self.since(game, now)?),
            to.clamp(1, i64::from(i32::MAX)),
            message.title,
            message.text
        );
        match message.image {
            Image::None => {}
            Image::Globe => write!(json, ",\"image\":\"{GLOBE}\"").unwrap(),
            Image::Png(_) => write!(json, ",\"image\":\"motd_{id}\"").unwrap(),
        }
        json.push_str("}}]}");
        Some(json)
    }

    /// The image of a name a message gives
    pub fn image(&self, name: &str) -> Option<&[u8]> {
        match &self.messages.get(name.strip_prefix("motd_")?)?.image {
            Image::Png(data) => Some(data),
            _ => None,
        }
    }

    pub fn title(&self, game: Game, now: i64) -> Option<&str> {
        self.chosen(game, now).map(|(id, ..)| self.messages[id].title.as_str())
    }

    /// Every message and when it is shown
    pub fn list(&self, now: i64) -> String {
        let date = |at: i64| {
            let ((y, m, d), of_day) = (civil(at.div_euclid(DAY)), at.rem_euclid(DAY));
            let time = if of_day == 0 { String::new() } else { format!(" {:02}:{:02}", of_day / 3600, of_day / 60 % 60) };
            format!("{y}-{m:02}-{d:02}{time}")
        };
        let shown = |game| self.chosen(game, now).map(|(id, ..)| id);
        let mut out = String::new();
        for (id, m) in &self.messages {
            let when = match m.when {
                When::Never => "not shown".to_string(),
                When::Dates(from, i64::MAX) => format!("from {}", date(from)),
                When::Dates(from, to) => format!("from {} to {} (not included)", date(from), date(to)),
                When::Yearly(a, b) => format!("every year, {:02}-{:02} to {:02}-{:02}", a.0, a.1, b.0, b.1),
            };
            let games = match (m.multiplayer, m.zombies) {
                (true, true) => "",
                (true, false) => ", Multiplayer",
                _ => ", Zombies",
            };
            let now = match (shown(Game::Multiplayer) == Some(id), shown(Game::Zombies) == Some(id)) {
                (true, true) => "  <- now",
                (true, false) => "  <- now, Multiplayer",
                (false, true) => "  <- now, Zombies",
                _ => "",
            };
            writeln!(out, "{id}: {} ({when}{games}){now}", m.title).unwrap();
        }
        out
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn at(text: &str) -> i64 {
        moment(text).unwrap().0
    }

    fn read(contents: &str) -> Result<Message, String> {
        parse(contents, |name| if name == "a.png" { Ok(vec![1]) } else { Err("no such image".into()) })
    }

    fn library(messages: &[(&str, &str)]) -> Library {
        let messages = messages.iter().map(|(id, head)| {
            (id.to_string(), read(&format!("title: {id}\n{head}\n\nText")).unwrap())
        });
        Library { messages: messages.collect(), ..Library::default() }
    }

    fn png(size: u32, colour: u8) -> Vec<u8> {
        let mut data = b"\x89PNG\r\n\x1a\n\0\0\0\rIHDR".to_vec();
        data.extend(size.to_be_bytes().repeat(2));
        data.extend([8, colour, 0, 0, 0, 0, 0, 0, 0]);
        data
    }

    #[test]
    fn dates() {
        assert_eq!(days(1970, 1, 1), 0);
        assert_eq!(at("2012-11-13"), 1_352_764_800);
        assert_eq!(at("2026-12-17 18:30") - at("2026-12-17"), 18 * 3600 + 30 * 60);
        for day in (-800_000..800_000).step_by(97) {
            let (y, m, d) = civil(day);
            assert_eq!(days(y, m, d), day);
        }
        for wrong in ["2026-13-01", "2026-02-29", "2026-1-1", "26-01-01", "2026-01-01 24:00", "2026-01-01-01", "", "+026-01-01"] {
            assert!(moment(wrong).is_none(), "{wrong}");
        }
        assert!(month_day("02-29").is_some() && month_day("02-30").is_none() && month_day("12").is_none());
    }

    #[test]
    fn a_file() {
        let m = read("title: Hi\r\ngames: zm\r\nimage: a.png\r\nsource: x: y\r\n# a note\r\n\r\nOne  \r\n\r\nTwo's\r\n").unwrap();
        assert_eq!((m.title.as_str(), m.text.as_str()), ("Hi", "One\n\nTwo's"));
        assert_eq!((m.multiplayer, m.zombies, m.when, m.image), (false, true, When::Never, Image::Png(vec![1])));
        for (wrong, why) in [
            ("title: a", "no empty line"),
            ("title: a\n\n", "no message"),
            ("games: mp\n\ntext", "no title"),
            ("title: a\ntitle: b\n\ntext", "twice"),
            ("title: a\ncolour: b\n\ntext", "no setting"),
            ("title: a\ngames: sp\n\ntext", "can't read"),
            ("title: a\ngames:\n\ntext", "can't read"),
            ("title: a\nimage: b.png\n\ntext", "no such image"),
            ("title: a\nuntil: 2026-01-01\n\ntext", "needs from"),
            ("title: a\nfrom: 2026-01-02\nuntil: 2026-01-01\n\ntext", "before"),
            ("title: a\nfrom: 2026-01-02\nevery year: 01-01 to 01-02\n\ntext", "either"),
            ("title: a\nevery year: 01-01\n\ntext", "can't read"),
            ("title: a\n\nsay \"hi\"", "can't show"),
            ("title: a\n\nC:\\games", "can't show"),
            ("title: a\n\na\tb", "can't show"),
        ] {
            let error = read(wrong).unwrap_err();
            assert!(error.contains(why), "{wrong}: {error}");
        }
        assert!(read(&format!("title: {}\n\ntext", "a".repeat(63))).is_ok());
        assert!(read(&format!("title: {}\n\ntext", "a".repeat(64))).is_err());
        assert!(read(&format!("title: a\n\n{}", "é".repeat(511))).is_ok());
        assert!(read(&format!("title: a\n\n{}", "é".repeat(512))).is_err());
    }

    #[test]
    fn each_showing_is_new() {
        let l = library(&[
            ("welcome", "from: 2026-01-10"),
            ("holidays", "every year: 12-17 to 01-02"),
            ("zombies", "games: zm\nfrom: 2026-12-20\nuntil: 2026-12-21"),
            ("kept", ""),
        ]);
        let game = Game::Multiplayer;
        let shown = |g, t: &str| (l.title(g, at(t)), l.since(g, at(t)));
        assert_eq!(shown(game, "2026-01-01"), (Some("holidays"), Some(at("2025-12-17"))));
        assert_eq!(shown(game, "2026-01-05"), (None, None));
        assert_eq!(shown(game, "2026-12-16 23:59"), (Some("welcome"), Some(at("2026-01-10"))));
        assert_eq!(shown(game, "2026-12-17"), (Some("holidays"), Some(at("2026-12-17"))));
        // another game's message doesn't begin a new showing of this one's
        assert_eq!(shown(game, "2026-12-25"), (Some("holidays"), Some(at("2026-12-17"))));
        assert_eq!(shown(Game::Zombies, "2026-12-21 23:59"), (Some("zombies"), Some(at("2026-12-20"))));
        assert_eq!(shown(Game::Zombies, "2026-12-22"), (Some("holidays"), Some(at("2026-12-22"))));
        assert_eq!(shown(game, "2027-01-02 23:59"), (Some("holidays"), Some(at("2026-12-17"))));
        // back after the holidays, with a higher version than theirs
        assert_eq!(shown(game, "2027-01-03"), (Some("welcome"), Some(at("2027-01-03"))));
        assert_eq!(shown(game, "2027-12-16"), (Some("welcome"), Some(at("2027-01-03"))));
        assert_eq!(shown(game, "2027-12-17"), (Some("holidays"), Some(at("2027-12-17"))));
        // versions never go back
        for g in [Game::Multiplayer, Game::Zombies] {
            let mut last = 0;
            for hour in 0..24 * 1200 {
                if let Some(since) = l.since(g, at("2025-12-01") + hour * 3600) {
                    assert!(since >= last, "{g:?} {hour}");
                    last = since;
                }
            }
        }
    }

    #[test]
    fn what_the_game_reads() {
        let mut l = library(&[("a", "from: 2026-01-01\nuntil: 2026-01-31\nimage: a.png"), ("b", "from: 2026-02-01\nimage: globe")]);
        l.messages.get_mut("a").unwrap().text = "One\n\nTwo".into();
        let json = l.message(Game::Zombies, at("2026-01-15")).unwrap();
        assert_eq!(json, format!(
            "{{\"version\":3,\"motdVersion\":{},\"singleView\":true,\"expiration\":{},\"imageCategory\":0,\"data\":\
             [{{\"vis\":\"MOTD_ShowDefaultMsg\",\"motd\":{{\"title\":\"a\",\"message\":\"One\n\nTwo\",\
             \"image\":\"motd_a\"}}}}]}}", 365 * 24 * 60, at("2026-02-01")));
        let json = l.message(Game::Multiplayer, at("2026-02-15")).unwrap();
        assert!(json.contains("\"image\":\"motd_local\"") && json.contains("\"expiration\":2147483647"), "{json}");
        assert_eq!(l.message(Game::Multiplayer, at("2025-01-01")), None);
        assert_eq!((l.image("motd_a"), l.image("motd_b"), l.image("a"), l.image("motd_c")), (Some(&[1u8][..]), None, None, None));
    }

    #[test]
    fn versions_survive_the_menu() {
        assert_eq!(FIRST_MINUTE, at("2025-01-01"));
        assert_eq!(version(at("2012-12-17")), LOWEST_VERSION);
        assert_eq!(version(at("2026-12-17 18:31")) - version(at("2026-12-17 18:30")), 1);
        assert!(version(at("2056-01-01")) < HIGHEST_VERSION);
        for t in ["2025-01-02", "2026-12-17", "2026-12-26 22:47", "2040-02-29 23:59", "2056-01-01", "2099-01-01"] {
            // at most eight digits, and the same number as a float
            let version = version(at(t));
            assert!(version < 100_000_000 && version as f32 as i64 == version, "{t}: {version}");
        }
    }

    #[test]
    fn images() {
        assert!(check_png(&png(256, 6)).is_ok());
        assert!(check_png(&png(128, 6)).unwrap_err().contains("128 x 128"));
        assert!(check_png(&png(256, 2)).unwrap_err().contains("RGBA"));
        assert!(check_png(b"GIF89a").is_err());
        assert!(check_png(&[png(256, 6), vec![0; LARGEST_IMAGE]].concat()).is_err());
    }

    #[test]
    fn the_folder_is_read_again() {
        let folder = std::env::temp_dir().join(format!("t6-motd-{}", std::process::id()));
        std::fs::create_dir_all(folder.join("images")).unwrap();
        let write = |name: &str, data: &[u8]| std::fs::write(folder.join(name), data).unwrap();
        let mut l = Library::new(&folder);
        let start = Instant::now();
        let later = |n: u32| start + FRESH * n;
        let now = at("2026-06-01");
        assert!(l.refresh(start).is_empty() && l.message(Game::Zombies, now).is_none());
        write("one.txt", b"title: First\nfrom: 2026-01-01\nimage: x.png\n\nText");
        write("images/x.png", &png(256, 6));
        assert!(l.refresh(start).is_empty() && l.title(Game::Zombies, now).is_none(), "looked too soon");
        assert!(l.refresh(later(1)).is_empty());
        assert_eq!(l.title(Game::Zombies, now), Some("First"));
        assert_eq!(l.image("motd_one"), Some(&png(256, 6)[..]));
        // a mistake in one file: it stays as it was, and the others are read
        write("one.txt", b"title: Second, with a mistake\nfrom: soon\n\nText");
        write("two.txt", b"title: Two\nfrom: 2025-01-01\n\nText");
        write("Not A Name.txt", b"title: Three\n\nText");
        write("readme.md", b"not a message");
        assert_eq!(l.refresh(later(2)).len(), 2);
        assert_eq!(l.title(Game::Zombies, now), Some("First"));
        assert!(l.refresh(later(3)).is_empty(), "told once");
        std::fs::remove_file(folder.join("one.txt")).unwrap();
        l.refresh(later(4));
        assert_eq!(l.title(Game::Zombies, now), Some("Two"));
        std::fs::remove_dir_all(&folder).unwrap();
    }

    #[test]
    fn the_library_that_comes_with_it() {
        let mut l = Library::new(concat!(env!("CARGO_MANIFEST_DIR"), "/motd"));
        assert_eq!(l.refresh(Instant::now()), Vec::<String>::new());
        for game in [Game::Multiplayer, Game::Zombies] {
            assert_eq!(l.title(game, at("2027-12-25")), Some("Happy Holidays!"));
            assert_eq!(l.title(game, at("2027-06-01")), Some("Welcome to Black Ops II"));
        }
    }
}
