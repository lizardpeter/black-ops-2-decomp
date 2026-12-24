//! bdByteBuffer: the typed values Demonware's tasks are written with (a type byte, then the value, little-endian).

pub const INT32: u8 = 7;
pub const UINT32: u8 = 8;
pub const INT64: u8 = 9;
pub const UINT64: u8 = 10;
pub const FLOAT: u8 = 13;
pub const STRING: u8 = 16;
pub const BLOB: u8 = 19;
pub const ARRAY: u8 = 100;

pub struct Reader<'a> {
    data: &'a [u8],
}

impl<'a> Reader<'a> {
    pub fn new(data: &'a [u8]) -> Self {
        Self { data }
    }

    pub fn rest(&self) -> &'a [u8] {
        self.data
    }

    fn bytes(&mut self, n: usize) -> Option<&'a [u8]> {
        let (head, tail) = self.data.split_at_checked(n)?;
        self.data = tail;
        Some(head)
    }

    fn typed<const N: usize>(&mut self, kind: u8) -> Option<[u8; N]> {
        if *self.data.first()? != kind {
            return None;
        }
        self.bytes(1 + N)?[1..].try_into().ok()
    }

    pub fn i32(&mut self) -> Option<i32> {
        self.typed(INT32).map(i32::from_le_bytes)
    }

    pub fn u32(&mut self) -> Option<u32> {
        self.typed(UINT32).map(u32::from_le_bytes)
    }

    pub fn u64(&mut self) -> Option<u64> {
        self.typed(UINT64).map(u64::from_le_bytes)
    }

    /// An array of UInt32: its type, the elements' type, its size in bytes, their number, the numbers
    pub fn u32s(&mut self, most: usize) -> Option<Vec<u32>> {
        let head = self.bytes(10)?;
        let size = u32::from_le_bytes(head[2..6].try_into().unwrap()) as usize;
        let count = u32::from_le_bytes(head[6..].try_into().unwrap()) as usize;
        if head[..2] != [ARRAY + UINT32, UINT32] || count > most || size != count * 4 {
            return None;
        }
        Some(self.bytes(size)?.chunks_exact(4).map(|n| u32::from_le_bytes(n.try_into().unwrap())).collect())
    }

    pub fn f32(&mut self) -> Option<f32> {
        self.typed(FLOAT).map(f32::from_le_bytes)
    }

    #[cfg(test)]
    pub fn i64(&mut self) -> Option<i64> {
        self.typed(INT64).map(i64::from_le_bytes)
    }

    #[cfg(test)]
    pub fn string(&mut self) -> Option<&'a str> {
        let end = self.data.iter().position(|b| *b == 0)?;
        std::str::from_utf8(self.bytes(end + 1)?.strip_prefix(&[STRING])?.strip_suffix(&[0])?).ok()
    }

    /// A blob: its type, its size as a typed UInt32, its bytes
    pub fn blob(&mut self) -> Option<&'a [u8]> {
        if self.bytes(1)? != [BLOB] {
            return None;
        }
        let size = self.u32()?;
        self.bytes(size as usize)
    }
}

pub fn put_i32(out: &mut Vec<u8>, value: i32) {
    out.push(INT32);
    out.extend(value.to_le_bytes());
}

pub fn put_i64(out: &mut Vec<u8>, value: i64) {
    out.push(INT64);
    out.extend(value.to_le_bytes());
}

pub fn put_u64(out: &mut Vec<u8>, value: u64) {
    out.push(UINT64);
    out.extend(value.to_le_bytes());
}

/// A string: its type, its bytes, a zero
pub fn put_string(out: &mut Vec<u8>, value: &str) {
    out.push(STRING);
    out.extend(value.as_bytes());
    out.push(0);
}

pub fn put_u32(out: &mut Vec<u8>, value: u32) {
    out.push(UINT32);
    out.extend(value.to_le_bytes());
}

pub fn put_blob(out: &mut Vec<u8>, value: &[u8]) {
    out.push(BLOB);
    put_u32(out, value.len() as u32);
    out.extend(value);
}
