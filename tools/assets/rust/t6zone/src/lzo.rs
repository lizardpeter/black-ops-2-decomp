//! LZO1X decompression: a port of tools/assets/lzo.py (the format as lzo1x_d.ch decodes it, every bound checked).

#[derive(Debug, PartialEq, Eq)]
pub enum LzoError {
    InputOverrun,
    OutputOverrun,
    LookbehindOverrun,
    InputNotConsumed,
}

impl std::fmt::Display for LzoError {
    fn fmt(&self, f: &mut std::fmt::Formatter) -> std::fmt::Result {
        f.write_str(match self {
            LzoError::InputOverrun => "input overrun",
            LzoError::OutputOverrun => "output overrun",
            LzoError::LookbehindOverrun => "lookbehind overrun",
            LzoError::InputNotConsumed => "input not consumed",
        })
    }
}

impl std::error::Error for LzoError {}

struct D<'a> {
    src: &'a [u8],
    ip: usize,
    out: Vec<u8>,
    max: usize,
}

impl D<'_> {
    fn byte(&mut self) -> Result<u8, LzoError> {
        let b = *self.src.get(self.ip).ok_or(LzoError::InputOverrun)?;
        self.ip += 1;
        Ok(b)
    }

    fn literals(&mut self, n: usize) -> Result<(), LzoError> {
        let s = self.src.get(self.ip..self.ip + n).ok_or(LzoError::InputOverrun)?;
        if self.out.len() + n > self.max {
            return Err(LzoError::OutputOverrun);
        }
        self.out.extend_from_slice(s);
        self.ip += n;
        Ok(())
    }

    fn copy_match(&mut self, dist: usize, n: usize) -> Result<(), LzoError> {
        let start = self.out.len().checked_sub(dist).ok_or(LzoError::LookbehindOverrun)?;
        if self.out.len() + n > self.max {
            return Err(LzoError::OutputOverrun);
        }
        for i in 0..n {
            let b = self.out[start + i]; // byte by byte: a match may overlap what it writes
            self.out.push(b);
        }
        Ok(())
    }

    fn run_length(&mut self, t: usize, bias: usize) -> Result<usize, LzoError> {
        if t != 0 {
            return Ok(t);
        }
        let mut t = 0;
        loop {
            let b = self.byte()? as usize;
            if b != 0 {
                return Ok(t + bias + b);
            }
            t += 255;
        }
    }
}

enum S {
    Loop,
    FirstLiteralRun,
    Match,
    MatchDone,
    MatchNext,
}

/// The bytes a complete LZO1X stream decodes to (at most `max_out`).
pub fn decompress(src: &[u8], max_out: usize) -> Result<Vec<u8>, LzoError> {
    let mut d = D { src, ip: 0, out: Vec::new(), max: max_out };
    let mut t: usize = 0;
    let mut state;
    if !src.is_empty() && src[0] > 17 {
        t = d.byte()? as usize - 17;
        if t < 4 {
            state = S::MatchNext;
        } else {
            d.literals(t)?;
            state = S::FirstLiteralRun;
        }
    } else {
        state = S::Loop;
    }
    loop {
        state = match state {
            S::Loop => {
                t = d.byte()? as usize;
                if t >= 16 {
                    S::Match
                } else {
                    let n = d.run_length(t, 15)? + 3;
                    d.literals(n)?;
                    S::FirstLiteralRun
                }
            }
            S::FirstLiteralRun => {
                t = d.byte()? as usize;
                if t >= 16 {
                    S::Match
                } else {
                    let dist = 1 + 0x800 + (t >> 2) + ((d.byte()? as usize) << 2);
                    d.copy_match(dist, 3)?;
                    S::MatchDone
                }
            }
            S::Match => {
                if t >= 64 {
                    let dist = 1 + ((t >> 2) & 7) + ((d.byte()? as usize) << 3);
                    d.copy_match(dist, (t >> 5) - 1 + 2)?;
                } else if t >= 32 {
                    let n = d.run_length(t & 31, 31)?;
                    let (lo, hi) = (d.byte()? as usize, d.byte()? as usize);
                    d.copy_match(1 + (lo >> 2) + (hi << 6), n + 2)?;
                } else if t >= 16 {
                    let n = d.run_length(t & 7, 7)?;
                    let (lo, hi) = (d.byte()? as usize, d.byte()? as usize);
                    let dist = ((t & 8) << 11) + (lo >> 2) + (hi << 6);
                    if dist == 0 {
                        return if d.ip == src.len() {
                            Ok(d.out)
                        } else if d.ip < src.len() {
                            Err(LzoError::InputNotConsumed)
                        } else {
                            Err(LzoError::InputOverrun)
                        };
                    }
                    d.copy_match(dist + 0x4000, n + 2)?;
                } else {
                    let dist = 1 + (t >> 2) + ((d.byte()? as usize) << 2);
                    d.copy_match(dist, 2)?;
                }
                S::MatchDone
            }
            S::MatchDone => {
                t = (src[d.ip - 2] & 3) as usize;
                if t == 0 { S::Loop } else { S::MatchNext }
            }
            S::MatchNext => {
                d.literals(t)?;
                t = d.byte()? as usize;
                S::Match
            }
        };
    }
}
