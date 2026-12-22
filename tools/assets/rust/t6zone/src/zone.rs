//! Loading a zone: what DB_LoadXFile (1401F7D00) does once the XFile is read, and the stand-ins for the calls the
//! loaders make outside the translated range. A port of tools/assets/loaders/load.py (ZoneLoad), with the same
//! memory layout, so a load leaves the same memory as the Python reader's (tests/assets/loaders_gen_check.py).
//! stand_ins.py documents each stand-in and why it is faithful for reading a zone.

use std::cell::RefCell;
use std::collections::HashMap;
use std::sync::Arc;

use crate::fastfile::{XFILE_SIZE, parse_xfile};
use crate::loaders_gen::{f_140218530 as load_stream_translated, f_14073BCA0 as create_texture_translated, stand_ins as S};
use crate::pe::Image;
use crate::rt::{Error, Hooks, Mem, Res, Rt};

/// A C string of at most about 4 KiB (load.py `_cstr`: 64-byte reads until a terminator or 4096 bytes).
pub fn cstr(m: &mut Mem, mut a: u64) -> Vec<u8> {
    let mut out = Vec::new();
    while a != 0 && out.len() < 4096 {
        let b = m.read(a, 64);
        match b.iter().position(|&c| c == 0) {
            Some(k) => {
                out.extend_from_slice(&b[..k]);
                break;
            }
            None => out.extend_from_slice(&b),
        }
        a += 64;
    }
    out
}

/// What a load produced, besides the memory.
#[derive(Default)]
pub struct State {
    pub data: Vec<u8>,
    /// bytes of the zone data read so far
    pub pos: usize,
    pub block_sizes: [u32; 8],
    pub blocks: Vec<u64>,
    /// (type, header) of each asset in the asset list, as loaded
    pub assets: Vec<(u32, u64)>,
    /// (type, header) as each loader linked it: the header's copy in its pool
    pub linked: Vec<(u32, u64)>,
    entries: u64,
    /// script strings by the ids the stand-in gave them (id 0 is none)
    pub script_strings: Vec<Option<Vec<u8>>>,
    sl_ids: HashMap<Vec<u8>, usize>,
    /// (type, name) of each asset a loader asked for by name that this load did not link
    pub missing: Vec<(u32, Vec<u8>)>,
    pub missing_headers: Vec<u64>,
    /// pointer field address -> bytes the loaders loaded for it: how many elements a pointer has
    pub field_sizes: HashMap<u64, u64>,
    /// address -> (size, block) of every Load_Stream that allocated
    pub allocations: HashMap<u64, (u64, u32)>,
    /// texture field address -> the GfxImageLoadDef bytes (header and data) it held when the texture creator ran
    /// (load.py load_defs); moved with the header when it is linked
    pub load_defs: HashMap<u64, Vec<u8>>,
}

pub struct Loader {
    pub state: RefCell<State>,
}

fn i(v: i128) -> u64 {
    v as u64
}

impl Loader {
    fn read(&self, r: &Rt, dst: u64, size: u32) -> Res {
        if size >= 0x8000_0000 {
            return Ok(0);
        }
        let mut st = self.state.borrow_mut();
        let (pos, n) = (st.pos, size as usize);
        if pos + n > st.data.len() {
            return Err(Error::Eof(format!("zone ends at {:#x}; read of {size:#x} at {pos:#x}", st.data.len())));
        }
        r.mem.borrow_mut().write(dst, &st.data[pos..pos + n]);
        st.pos += n;
        Ok(0)
    }

    fn load_stream(&self, r: &Rt, args: &[i128]) -> Res {
        let start = args.first().copied().unwrap_or(0) & 0xFF;
        let ptr = i(args.get(1).copied().unwrap_or(0));
        let size = (args.get(2).copied().unwrap_or(0) & 0xFFFF_FFFF) as u64;
        if start != 0 && size < 0x8000_0000 {
            let mut m = r.mem.borrow_mut();
            let block = m.d(S::STREAM_POS_INDEX);
            if block == 7 && size != 0 {
                // the jump table's entry for block 7 returns 0 and reads nothing (14021857C; see load.py)
                return Ok(0);
            }
            let field = m.last_store.get(&ptr).copied();
            drop(m);
            let mut st = self.state.borrow_mut();
            if size != 0 {
                st.allocations.insert(ptr, (size, block));
            }
            if let Some(f) = field {
                st.field_sizes.insert(f, size);
            }
        }
        load_stream_translated(r, args)
    }

    /// The texture creator clears GfxImage.texture and the load def's temp block is reused: keep a copy first.
    fn create_texture(&self, r: &Rt, args: &[i128]) -> Res {
        {
            let mut m = r.mem.borrow_mut();
            let field = m.q(S::TEXTURE_FIELD);
            let slot = m.q(S::LOAD_DEF);
            let load_def = m.q(slot);
            if field != 0 && load_def != 0 {
                // GfxImageLoadDef: levelCount u8, flags u8, format i32 at 4, resourceSize i32 at 8, data at 12
                let size = m.d(load_def + 8) as usize;
                let b = m.read(load_def, 12 + size);
                drop(m);
                self.state.borrow_mut().load_defs.insert(field, b);
            }
        }
        create_texture_translated(r, args)
    }

    fn read_string(&self, r: &Rt, pp: u64) -> Res {
        let mut m = r.mem.borrow_mut();
        let dst = m.q(pp);
        let block = m.d(S::STREAM_POS_INDEX);
        let mut st = self.state.borrow_mut();
        let pos = st.pos;
        let end = match st.data[pos..].iter().position(|&b| b == 0) {
            Some(k) => pos + k + 1,
            None => return Err(Error::Eof(format!("string at {pos:#x} runs past the end of the zone"))),
        };
        let n = (end - pos) as u64;
        st.allocations.insert(dst, (n, block));
        st.field_sizes.insert(pp, n);
        m.write(dst, &st.data[pos..end]);
        let sp = m.q(S::STREAM_POS);
        m.set_q(S::STREAM_POS, sp.wrapping_add(n));
        st.pos = end;
        Ok(0)
    }

    fn sl(&self, r: &Rt, args: &[i128]) -> Res {
        let len = (args.get(2).copied().unwrap_or(0) & 0xFFFF_FFFF) as usize;
        let mut text = r.mem.borrow_mut().read(i(args[0]), len);
        while text.last() == Some(&0) {
            text.pop();
        }
        let mut st = self.state.borrow_mut();
        if let Some(&id) = st.sl_ids.get(&text) {
            return Ok(id as i128);
        }
        let id = st.script_strings.len();
        st.sl_ids.insert(text.clone(), id);
        st.script_strings.push(Some(text));
        Ok(id as i128)
    }

    fn pool_alloc(st: &mut State, n: u64) -> u64 {
        let a = st.entries;
        st.entries += (n + 15) & !15;
        a
    }

    fn find(&self, r: &Rt, args: &[i128]) -> Res {
        let t = (args[0] & 0xFFFF_FFFF) as u32;
        let mut m = r.mem.borrow_mut();
        let name = cstr(&mut m, i(args[1]));
        let mut st = self.state.borrow_mut();
        for &(lt, header) in st.linked.iter().rev() {
            if lt == t && header != 0 {
                let p = m.q(header);
                if cstr(&mut m, p) == name {
                    return Ok(header as i128);
                }
            }
        }
        let h = Self::pool_alloc(&mut st, 0x400);
        m.set_q(h, i(args[1]));
        st.missing.push((t, name));
        st.missing_headers.push(h);
        Ok(h as i128)
    }

    /// Each size handler is `mov eax, <size>; ret` (B8 imm32 C3).
    fn header_size(m: &mut Mem, t: u32) -> Result<u64, Error> {
        let f = m.q(S::SIZE_HANDLERS + 8 * t as u64);
        let code = m.read(f, 6);
        if code[0] != 0xB8 || code[5] != 0xC3 {
            return Err(Error::Other(format!("size handler of type {t} is not mov eax, imm32; ret: {code:02x?}")));
        }
        Ok(u32::from_le_bytes(code[1..5].try_into().unwrap()) as u64)
    }

    fn link(&self, r: &Rt, asset: u64) -> Res {
        let mut m = r.mem.borrow_mut();
        let t = m.d(asset);
        let header = m.q(asset + 8);
        let size = Self::header_size(&mut m, t)?;
        let mut st = self.state.borrow_mut();
        let copy = Self::pool_alloc(&mut st, size);
        let b = m.read(header, size as usize);
        m.write(copy, &b);
        // the header's fields move with it: the temp block it came from is reused by the next asset
        let moved: Vec<u64> = st.field_sizes.keys().copied().filter(|&f| header <= f && f < header + size).collect();
        for f in moved {
            let v = st.field_sizes.remove(&f).unwrap();
            st.field_sizes.insert(copy + f - header, v);
        }
        let moved: Vec<u64> = st.load_defs.keys().copied().filter(|&f| header <= f && f < header + size).collect();
        for f in moved {
            let v = st.load_defs.remove(&f).unwrap();
            st.load_defs.insert(copy + f - header, v);
        }
        let e = Self::pool_alloc(&mut st, 0x18);
        let mut entry = [0u8; 12];
        entry[..4].copy_from_slice(&t.to_le_bytes());
        m.write(e, &entry[..4]);
        m.write(e + 4, &[0u8; 4]);
        m.set_q(e + 8, copy);
        st.linked.push((t, copy));
        Ok(e as i128)
    }

    fn stringtable_compare(&self, r: &Rt, args: &[i128]) -> Res {
        let mut m = r.mem.borrow_mut();
        let a = m.read(i(args[0]), 2);
        let b = m.read(i(args[1]), 2);
        let (a, b) = (i16::from_le_bytes([a[0], a[1]]) as i64, i16::from_le_bytes([b[0], b[1]]) as i64);
        let table = m.q(S::STRINGTABLE_SORTING);
        let cells = m.q(table + 0x10);
        let ha = m.d(cells.wrapping_add((16 * a + 8) as u64)) as i32;
        let hb = m.d(cells.wrapping_add((16 * b + 8) as u64)) as i32;
        if ha != hb {
            return Ok(if ha < hb { -1 } else { 1 });
        }
        let cols = m.d(table + 8) as i32 as i64;
        let rem = |x: i64| x - cols * (x / cols); // idiv: the remainder takes the dividend's sign
        Ok(((rem(a) - rem(b)) & 0xFFFF_FFFF) as i128)
    }

    fn qsort(&self, r: &Rt, args: &[i128]) -> Res {
        let (base, n, size, cmp) = (i(args[0]), args[1] as usize, args[2] as usize, args[3]);
        let mut items: Vec<Vec<u8>> = {
            let mut m = r.mem.borrow_mut();
            (0..n).map(|k| m.read(base + (k * size) as u64, size)).collect()
        };
        let scratch = S::POOL + 0x10000;
        let mut error = None;
        // the CRT's qsort is not stable; equal elements are left in input order here, as by load.py (sorted())
        items.sort_by(|x, y| {
            if error.is_some() {
                return std::cmp::Ordering::Equal;
            }
            {
                let mut m = r.mem.borrow_mut();
                m.write(scratch, x);
                m.write(scratch + size as u64, y);
            }
            match r.call(cmp, &[scratch as i128, (scratch + size as u64) as i128]) {
                Ok(v) => (((v & 0xFFFF_FFFF) as u32) as i32).cmp(&0),
                Err(e) => {
                    error = Some(e);
                    std::cmp::Ordering::Equal
                }
            }
        });
        if let Some(e) = error {
            return Err(e);
        }
        r.mem.borrow_mut().write(base, &items.concat());
        Ok(0)
    }
}

impl Hooks for Loader {
    fn hook(&self, r: &Rt, target: u64, args: &[i128]) -> Option<Res> {
        Some(match target {
            S::READ => self.read(r, i(args[0]), (args[1] & 0xFFFF_FFFF) as u32),
            S::READ_STRING => self.read_string(r, i(args[0])),
            S::LOAD_STREAM => self.load_stream(r, args),
            S::CREATE_TEXTURE => self.create_texture(r, args),
            S::SL_GET_STRING => self.sl(r, args),
            S::FIND_HEADER => self.find(r, args),
            S::LINK_ASSET => self.link(r, i(args[0])),
            S::STRINGTABLE_COMPARE => self.stringtable_compare(r, args),
            _ => match S::RETURNS.iter().find(|&&(a, _)| a == target) {
                Some(&(_, v)) => Ok(v),
                None => return None,
            },
        })
    }

    fn hook_name(&self, r: &Rt, name: &str, args: &[i128]) -> Option<Res> {
        if S::NO_OPS.contains(&name) {
            return Some(Ok(0));
        }
        if name == S::THREAD_ID {
            return Some(Ok(1));
        }
        if name == "qsort" {
            return Some(self.qsort(r, args));
        }
        None
    }
}

/// A finished load: the stand-ins' record and the memory.
pub struct ZoneLoad {
    pub state: State,
    pub mem: Mem,
}

impl ZoneLoad {
    /// Bytes of each block the load used (its position against its start).
    pub fn used(&mut self) -> Vec<u64> {
        let cur = self.mem.d(S::STREAM_POS_INDEX) as usize;
        let blocks = self.state.blocks.clone();
        blocks
            .iter()
            .enumerate()
            .map(|(k, &b)| {
                let p = if k == cur { self.mem.q(S::STREAM_POS) } else { self.mem.q(S::BLOCK_POS + 8 * k as u64) };
                if b != 0 && p != 0 { p.wrapping_sub(b) } else { 0 }
            })
            .collect()
    }
}

/// Load zone data (the inflated fastfile: XFile header first) with the translated loaders.
pub fn load(image: Arc<Image>, data: Vec<u8>) -> Result<ZoneLoad, Error> {
    if data.len() < XFILE_SIZE {
        return Err(Error::Eof("zone data shorter than the XFile header".into()));
    }
    let xfile = parse_xfile(&data);
    let loader = Loader {
        state: RefCell::new(State {
            data,
            pos: XFILE_SIZE, // the XFile header is read by DB_LoadXFile before the blocks exist
            block_sizes: xfile.block_size,
            entries: S::POOL + 0x100000,
            script_strings: vec![None],
            ..Default::default()
        }),
    };
    let r = Rt::new(Mem::new(Some(image)), &loader);
    run(&r, &loader)?;
    let mem = r.mem.into_inner();
    Ok(ZoneLoad { state: loader.state.into_inner(), mem })
}

fn run(r: &Rt, loader: &Loader) -> Result<(), Error> {
    // DB_AllocXBlocks (140210960): one allocation per block of the size XFile gives; the XBlock array holds
    // {data, size} per block
    let table = S::POOL;
    let sizes = loader.state.borrow().block_sizes;
    let mut blocks = Vec::new();
    {
        let mut m = r.mem.borrow_mut();
        let mut addr = S::BLOCKS;
        for (k, &size) in sizes.iter().enumerate() {
            let b = if size != 0 { addr } else { 0 };
            blocks.push(b);
            m.set_q(table + 16 * k as u64, b);
            m.set_d(table + 16 * k as u64 + 8, size);
            addr += (size as u64 + 0x10000 + 0xFFFF) & !0xFFFF;
        }
        // the stream state as DB_LoadXFile sets it: block 5 current, its position on the stack's first entry
        m.set_q(S::BLOCKS_VAR, table);
        m.set_d(S::DELAY_COUNT, 0);
        m.set_d(S::STREAM_STACK_DEPTH, 1);
        for (k, &b) in blocks.iter().enumerate() {
            m.set_q(S::BLOCK_POS + 8 * k as u64, b);
        }
        m.set_q(S::STREAM_POS, blocks[5]);
        m.set_q(S::VAR_ASSET_LIST, S::ASSET_LIST);
        m.set_d(S::STREAM_STACK + 8, 0);
        m.set_d(S::STREAM_POS_INDEX, 5);
        m.set_q(S::BLOCK_POS + 8 * 5, 0);
        m.set_q(S::STREAM_STACK, blocks[5]);
    }
    loader.state.borrow_mut().blocks = blocks;
    loader.read(r, S::ASSET_LIST, 0x30)?;
    r.call(S::PUSH_STREAM as i128, &[5])?;
    r.mem.borrow_mut().set_q(S::VAR_SCRIPT_STRING_LIST, S::ASSET_LIST);
    r.call(S::LOAD_SCRIPT_STRINGS as i128, &[])?;
    r.call(S::POP_STREAM as i128, &[])?;
    let lst = S::ASSET_LIST;
    let q = |a: u64| r.mem.borrow_mut().q(a);
    let set_q = |a: u64, v: u64| r.mem.borrow_mut().set_q(a, v);
    if q(lst + 0x18) != 0 {
        // dependency names
        let count = r.mem.borrow_mut().d(lst + 0x10) as u64;
        let pos = (q(S::STREAM_POS) + 3) & !3;
        set_q(S::STREAM_POS, pos);
        set_q(lst + 0x18, pos);
        if r.call(S::LOAD_STREAM as i128, &[1, pos as i128, (count * 8) as i128])? & 0xFF != 0 {
            for k in 0..count {
                set_q(S::VAR_XSTRING, pos + 8 * k);
                r.call(S::LOAD_XSTRING_VAR as i128, &[])?;
            }
        }
    }
    if q(lst + 0x28) != 0 {
        // the assets
        let count = r.mem.borrow_mut().d(lst + 0x20) as i32;
        let pos = (q(S::STREAM_POS) + 3) & !3;
        set_q(S::STREAM_POS, pos);
        set_q(lst + 0x28, pos);
        r.call(S::LOAD_STREAM as i128, &[1, pos as i128, (count as i128) << 4])?;
        for k in 0..count.max(0) as u64 {
            let a = pos + 16 * k;
            set_q(S::VAR_XASSET, a);
            if r.call(S::LOAD_STREAM as i128, &[0, a as i128, 0x10])? & 0xFF != 0 {
                set_q(S::VAR_XASSET_HEADER, a + 8);
                r.call(S::LOAD_XASSET_HEADER as i128, &[])?;
            }
            let (t, header) = {
                let mut m = r.mem.borrow_mut();
                (m.d(a), m.q(a + 8))
            };
            loader.state.borrow_mut().assets.push((t, header));
            if r.mem.borrow_mut().read(S::ABORT, 1)[0] != 0 {
                break;
            }
        }
    }
    r.call(S::POP_STREAM as i128, &[])?;
    // the delay stream (blocks 3 and 4), read after the rest
    let delayed = r.mem.borrow_mut().d(S::DELAY_COUNT) as u64;
    for k in 0..delayed {
        let (p, n) = {
            let mut m = r.mem.borrow_mut();
            (m.q(S::DELAY_ARRAY + 16 * k), m.d(S::DELAY_ARRAY + 16 * k + 8))
        };
        loader.read(r, p, n)?;
    }
    Ok(())
}
