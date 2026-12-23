//! bdByteBuffer: the typed values Demonware's tasks are written with (a type byte, then the value, little-endian).

pub const INT32: u8 = 7;
pub const UINT32: u8 = 8;
pub const UINT64: u8 = 10;
pub const FLOAT: u8 = 13;
pub const BLOB: u8 = 19;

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

    pub fn f32(&mut self) -> Option<f32> {
        self.typed(FLOAT).map(f32::from_le_bytes)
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

pub fn put_u32(out: &mut Vec<u8>, value: u32) {
    out.push(UINT32);
    out.extend(value.to_le_bytes());
}

pub fn put_blob(out: &mut Vec<u8>, value: &[u8]) {
    out.push(BLOB);
    put_u32(out, value.len() as u32);
    out.extend(value);
}
