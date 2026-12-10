//! t6zone <t6mp_msstore exe> <zone.ff>: load a Store zone with the translated loaders and print what
//! tests/assets/loaders_gen_check.py compares with the Python reader: the asset count and the CRC-32 of every
//! memory page the load touched. A summary goes to stderr.
//!
//! t6zone view <exe> <zone.ff> [--type T] [--name N] [--depth D]: every asset as JSON, one per line, as
//! tools/assets/view.py prints it (tests/assets/views_check.py compares the two).
//!
//! t6zone sound <exe> <zone.ff> [--globals <code_post_gfx_mp.ff>]: every alias bank, one JSON line each, as
//! tools/assets/sound.py reads it; t6zone sab <file> [--extract <dir>]: a .sabl / .sabs file's entries and audio
//! (tests/assets/test_sound.py compares both).
//! t6zone anim <exe> <zone.ff> [--name N]: every animation as key frames per bone, one JSON line each, as
//! tools/assets/xanim.py reads it (tests/assets/test_xanims.py compares the two).
//! t6zone model <exe> <zone.ff> [--name N]: every model as a neutral mesh, one JSON line each, as
//! tools/assets/xmodel.py reads it (tests/assets/test_xmodels.py compares the two).
//!
//! t6zone material <exe> <zone.ff> [--name N]: every material the load linked as a neutral description, one JSON
//! line each, as tools/assets/material.py reads it (tests/assets/test_materials.py compares the two).
//!
//! t6zone world <exe> <map zone.ff>: each GfxWorld as tools/assets/world.py reads it: one JSON line with everything
//! but the surfaces, then one line per surface with its vertices (tests/assets/test_world.py compares the two).
//!
//! t6zone collision <exe> <map zone.ff>: each clipMap_t as tools/assets/collision.py reads it, one JSON line each
//! (tests/assets/test_collision.py compares the two).
//!
//! t6zone images <exe> <zone.ff>: name, source and pack key of every image the zone links (test_images.py compares).
//!
//! t6zone part <raw part file>...: decode image pack parts (the stored chunks, as ipak.py raw_part gives them) and
//! print each one's IWI layout and the CRC-32 of its output, as JSON (tests/assets/test_images.py compares).

use std::sync::Arc;
use std::time::Instant;

use t6zone::{crc32, fastfile, loaders_gen::stand_ins::ASSET_TYPES, pe::Image, view, zone};

fn load(exe: &str, zone_path: &str) -> (zone::ZoneLoad, usize, f64, f64) {
    let raw = std::fs::read(exe).unwrap_or_else(|e| fail(&format!("{exe}: {e}")));
    let image = Arc::new(Image::parse(&raw).unwrap_or_else(|e| fail(&e)));
    let file = std::fs::read(zone_path).unwrap_or_else(|e| fail(&format!("{zone_path}: {e}")));
    let t0 = Instant::now();
    let (_, data) = fastfile::read_zone(&file).unwrap_or_else(|e| fail(&e.to_string()));
    let size = data.len();
    let t1 = Instant::now();
    let z = zone::load(image, data).unwrap_or_else(|e| fail(&e.to_string()));
    let t2 = Instant::now();
    if z.state.pos != size {
        fail(&format!("read {:#x} of {size:#x}", z.state.pos));
    }
    (z, size, (t1 - t0).as_secs_f64(), (t2 - t1).as_secs_f64())
}

fn main() {
    let args: Vec<String> = std::env::args().collect();
    if args.get(1).map(String::as_str) == Some("view") {
        return view_main(&args[2..]);
    }
    if args.get(1).map(String::as_str) == Some("sound") {
        return sound_main(&args[2..]);
    }
    if args.get(1).map(String::as_str) == Some("sab") {
        return sab_main(&args[2..]);
    }
    if args.get(1).map(String::as_str) == Some("anim") {
        return anim_main(&args[2..]);
    }
    if args.get(1).map(String::as_str) == Some("model") {
        return model_main(&args[2..]);
    }
    if args.get(1).map(String::as_str) == Some("collision") {
        return collision_main(&args[2..]);
    }
    if args.get(1).map(String::as_str) == Some("world") {
        return world_main(&args[2..]);
    }
    if args.get(1).map(String::as_str) == Some("material") {
        return material_main(&args[2..]);
    }
    if args.get(1).map(String::as_str) == Some("images") {
        return images_main(&args[2..]);
    }
    if args.get(1).map(String::as_str) == Some("part") {
        return part_main(&args[2..]);
    }
    if args.len() != 3 {
        eprintln!("usage: t6zone <t6mp_msstore exe> <zone.ff>\n       t6zone view <exe> <zone.ff> [--type T] [--name N] [--depth D]");
        std::process::exit(2);
    }
    let (mut z, size, t_inflate, t_load) = load(&args[1], &args[2]);
    println!("assets {}", z.state.assets.len());
    let mut pages: Vec<_> = z.mem.pages.iter().map(|(&p, b)| (p, crc32(b))).collect();
    pages.sort();
    for (p, c) in pages {
        println!("page {p:x} {c:08x}");
    }
    let used = z.used();
    let mut counts = std::collections::BTreeMap::new();
    for &(t, _) in &z.state.assets {
        *counts.entry(ASSET_TYPES.get(t as usize).copied().unwrap_or("?")).or_insert(0) += 1;
    }
    eprintln!(
        "{}: {} assets {:?}; read {:#x} of {size:#x}; used {:?}; {} script strings, {} missing; inflate {:.2} s, load {:.2} s",
        args[2],
        z.state.assets.len(),
        counts,
        z.state.pos,
        used,
        z.state.script_strings.len() - 1,
        z.state.missing.len(),
        t_inflate,
        t_load
    );
}

fn view_main(args: &[String]) {
    let (mut exe, mut zone_path, mut kind, mut name, mut depth) = (None, None, None, None, 64i64);
    let mut i = 0;
    while i < args.len() {
        match args[i].as_str() {
            "--type" => { kind = args.get(i + 1).cloned(); i += 1; }
            "--name" => { name = args.get(i + 1).cloned(); i += 1; }
            "--depth" => { depth = args.get(i + 1).and_then(|d| d.parse().ok()).unwrap_or(64); i += 1; }
            a if exe.is_none() => exe = Some(a.to_string()),
            a if zone_path.is_none() => zone_path = Some(a.to_string()),
            a => fail(&format!("unexpected argument {a}")),
        }
        i += 1;
    }
    let (Some(exe), Some(zone_path)) = (exe, zone_path) else {
        fail("usage: t6zone view <exe> <zone.ff> [--type T] [--name N] [--depth D]");
    };
    let (mut z, _, _, _) = load(&exe, &zone_path);
    let mut v = view::View::new(&z.state, &mut z.mem);
    let mut out = String::new();
    for (k, n, h, st) in v.assets(kind.as_deref(), name.as_deref()) {
        if st.is_none() {
            continue;
        }
        let data = v.asset(k, h, depth);
        let line = view::Value::Map(vec![
            ("type".into(), view::Value::Str(k.into())),
            ("name".into(), n.map(view::Value::Str).unwrap_or(view::Value::Null)),
            ("data".into(), data),
        ]);
        out.clear();
        line.to_json(&mut out);
        println!("{out}");
    }
    for ((s, f), (size, es)) in &v.mismatches {
        eprintln!("layout mismatch: {s}.{f}: allocation of {size} bytes, element {es}");
    }
}

fn model_main(args: &[String]) {
    let (exe, zone_path) = match (args.first(), args.get(1)) {
        (Some(e), Some(z)) => (e.clone(), z.clone()),
        _ => fail("usage: t6zone model <exe> <zone.ff> [--name N]"),
    };
    let name = args.iter().position(|a| a == "--name").and_then(|i| args.get(i + 1)).cloned();
    let (mut z, _, _, _) = load(&exe, &zone_path);
    let mut v = view::View::new(&z.state, &mut z.mem);
    let mut out = String::new();
    for (_, _, h, _) in v.assets(Some("xmodel"), name.as_deref()) {
        let m = t6zone::xmodel::Model::new(&mut v, h).read();
        out.clear();
        m.to_json(&mut out);
        println!("{out}");
    }
}

fn sound_main(args: &[String]) {
    let (exe, zone_path) = match (args.first(), args.get(1)) {
        (Some(e), Some(z)) => (e.clone(), z.clone()),
        _ => fail("usage: t6zone sound <exe> <zone.ff> [--globals <code_post_gfx_mp.ff>]"),
    };
    let names = match args.iter().position(|a| a == "--globals").and_then(|i| args.get(i + 1)) {
        Some(g) => {
            let (mut z, _, _, _) = load(&exe, g);
            let mut v = view::View::new(&z.state, &mut z.mem);
            t6zone::sound::Names::new(&mut v)
        }
        None => t6zone::sound::Names::default(),
    };
    let (mut z, _, _, _) = load(&exe, &zone_path);
    let mut v = view::View::new(&z.state, &mut z.mem);
    let mut out = String::new();
    for (_, _, h, _) in v.assets(Some("sound"), None) {
        let b = t6zone::sound::read_bank(&mut v, h, &names);
        out.clear();
        b.to_json(&mut out);
        println!("{out}");
    }
}

fn sab_main(args: &[String]) {
    use std::io::{Read, Seek, SeekFrom};
    let path = args.first().cloned().unwrap_or_else(|| fail("usage: t6zone sab <file.sabl|file.sabs> [--extract <dir>]"));
    let mut f = std::fs::File::open(&path).unwrap_or_else(|e| fail(&format!("{path}: {e}")));
    let mut read = |o: u64, n: usize| -> Vec<u8> {
        let mut b = vec![0u8; n];
        f.seek(SeekFrom::Start(o)).unwrap();
        let k = f.read(&mut b).unwrap_or(0);
        b.truncate(k);
        b
    };
    let bank = t6zone::sound::AssetBank::parse(&mut read).unwrap_or_else(|e| fail(&format!("{path}: {e}")));
    let mut out = String::new();
    bank.summary().to_json(&mut out);
    println!("{out}");
    if let Some(dir) = args.iter().position(|a| a == "--extract").and_then(|i| args.get(i + 1)) {
        std::fs::create_dir_all(dir).unwrap();
        for e in &bank.entries {
            let (ext, data) = t6zone::sound::AssetBank::audio(e, read(e.offset as u64, e.size as usize));
            std::fs::write(format!("{dir}/{:08X}.{ext}", e.id), data).unwrap();
        }
    }
}

fn anim_main(args: &[String]) {
    let (exe, zone_path) = match (args.first(), args.get(1)) {
        (Some(e), Some(z)) => (e.clone(), z.clone()),
        _ => fail("usage: t6zone anim <exe> <zone.ff> [--name N]"),
    };
    let name = args.iter().position(|a| a == "--name").and_then(|i| args.get(i + 1)).cloned();
    let (mut z, _, _, _) = load(&exe, &zone_path);
    let mut v = view::View::new(&z.state, &mut z.mem);
    let mut out = String::new();
    for (_, n, h, _) in v.assets(Some("xanim"), name.as_deref()) {
        let a = t6zone::xanim::Anim::new(&mut v, h).read().unwrap_or_else(|e| {
            view::Value::Map(vec![
                ("name".into(), n.map(view::Value::Str).unwrap_or(view::Value::Null)),
                ("error".into(), view::Value::Str(e)),
            ])
        });
        out.clear();
        a.to_json(&mut out);
        println!("{out}");
    }
}

fn material_main(args: &[String]) {
    let (exe, zone_path) = match (args.first(), args.get(1)) {
        (Some(e), Some(z)) => (e.clone(), z.clone()),
        _ => fail("usage: t6zone material <exe> <zone.ff> [--name N]"),
    };
    let name = args.iter().position(|a| a == "--name").and_then(|i| args.get(i + 1)).cloned();
    let (mut z, _, _, _) = load(&exe, &zone_path);
    let mut v = view::View::new(&z.state, &mut z.mem);
    let mut out = String::new();
    for h in v.linked_headers("material") {
        let mut m = t6zone::material::Material::new(&mut v, h);
        if name.is_some() && m.name() != name {
            continue;
        }
        let r = m.read();
        out.clear();
        r.to_json(&mut out);
        println!("{out}");
    }
}

fn collision_main(args: &[String]) {
    let (Some(exe), Some(zone_path)) = (args.first(), args.get(1)) else {
        fail("usage: t6zone collision <exe> <map zone.ff>");
    };
    let (mut z, _, _, _) = load(exe, zone_path);
    let mut v = view::View::new(&z.state, &mut z.mem);
    let mut maps: Vec<u64> = v.assets(Some("col_map_mp"), None).into_iter().map(|a| a.2).collect();
    maps.extend(v.assets(Some("col_map_sp"), None).into_iter().map(|a| a.2));
    let mut out = String::new();
    for h in maps {
        out.clear();
        t6zone::collision::Collision::new(&mut v, h).read().to_json(&mut out);
        println!("{out}");
    }
}

fn world_main(args: &[String]) {
    let (Some(exe), Some(zone_path)) = (args.first(), args.get(1)) else {
        fail("usage: t6zone world <exe> <map zone.ff>");
    };
    let (mut z, _, _, _) = load(exe, zone_path);
    let mut v = view::View::new(&z.state, &mut z.mem);
    let worlds: Vec<u64> = v.assets(Some("gfx_map"), None).into_iter().map(|a| a.2).collect();
    let mut out = String::new();
    for h in worlds {
        let mut w = t6zone::world::World::new(&mut v, h);
        out.clear();
        w.header().to_json(&mut out);
        println!("{out}");
        for i in 0..w.surface_count() {
            out.clear();
            w.surface(i, true).to_json(&mut out);
            println!("{out}");
        }
    }
}

fn images_main(args: &[String]) {
    let (Some(exe), Some(zone_path)) = (args.first(), args.get(1)) else {
        fail("usage: t6zone images <exe> <zone.ff>");
    };
    let (mut z, _, _, _) = load(exe, zone_path);
    let mut v = view::View::new(&z.state, &mut z.mem);
    for (name, kind, id) in t6zone::image::list(&mut v) {
        println!("{}\t{}\t{}", name, kind.name(), id);
    }
}

fn part_main(args: &[String]) {
    for path in args {
        let raw = std::fs::read(path).unwrap_or_else(|e| fail(&format!("{path}: {e}")));
        let line = match t6zone::ipak::decode_part(&raw).map_err(|e| e.to_string()).and_then(|data| {
            let i = t6zone::iwi::parse(&data)?;
            let mips: Vec<String> = i
                .mips
                .iter()
                .map(|m| format!("[{}, {}, {}, {}, {}, {}]", m.level, m.face, m.width, m.height, m.offset, m.size))
                .collect();
            Ok(format!(
                "{{\"file\": \"{path}\", \"crc\": {}, \"size\": {}, \"format\": {}, \"dxgi\": {}, \"flags\": {}, \"width\": {}, \"height\": {}, \"depth\": {}, \"faces\": {}, \"levels\": {}, \"mips\": [{}]}}",
                crc32(&data), data.len(), i.format, i.dxgi, i.flags, i.width, i.height, i.depth, i.faces, i.levels, mips.join(", ")
            ))
        }) {
            Ok(l) => l,
            Err(e) => format!("{{\"file\": \"{path}\", \"error\": \"{}\"}}", e.replace('"', "'")),
        };
        println!("{line}");
    }
}

fn fail(msg: &str) -> ! {
    eprintln!("t6zone: {msg}");
    std::process::exit(1);
}
