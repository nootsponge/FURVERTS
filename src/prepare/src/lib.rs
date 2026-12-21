//! Makes FURVERTS' colour and face files from the player's own game. Read-only on the game's files.
//! A port of palette.py and regions/prepare.py; the mod checks every file by SHA-256 before it uses it.
//! The pool, layout and tile code follows VISE's scripts/stream-texture/ttpf.py (MIT, letilav0/VISE).
//! The archives are read with vicerpf-core (MIT, Ethan Aldrich).
use std::fs::{self, File};
use std::io::{Read, Seek, SeekFrom};
use std::path::{Path, PathBuf};
use vicerpf_core::{exe::Exe, hash, rpf::Archive};

type Res<T> = Result<T, String>;
const BUILD: u32 = 1794606036;

fn u16_at(b: &[u8], o: usize) -> Res<u16> {
    b.get(o..o + 2).map(|v| u16::from_le_bytes([v[0], v[1]])).ok_or_else(|| "short data".into())
}
fn u32_at(b: &[u8], o: usize) -> Res<u32> {
    b.get(o..o + 4).map(|v| u32::from_le_bytes(v.try_into().unwrap())).ok_or_else(|| "short data".into())
}
fn u64_at(b: &[u8], o: usize) -> Res<u64> {
    b.get(o..o + 8).map(|v| u64::from_le_bytes(v.try_into().unwrap())).ok_or_else(|| "short data".into())
}
fn text<E: std::fmt::Display>(what: &str) -> impl Fn(E) -> String + '_ {
    move |e| format!("{what}: {e:#}")
}

fn check(game: &Path) -> Res<()> {
    let mut f = File::open(game.join("game_scarlett_master.exe")).map_err(text("game executable"))?;
    let mut head = vec![0u8; 4096];
    let n = f.read(&mut head).map_err(text("game executable"))?;
    let pe = u32_at(&head[..n], 60)? as usize;
    if u32_at(&head[..n], pe + 8)? != BUILD {
        return Err("unsupported game version".into());
    }
    Ok(())
}

// Some names are used twice, for a file and for an archive, so the type has to match too.
fn entry(exe: &Exe, a: &Archive, name: u64, kind: &str) -> Res<Vec<u8>> {
    let e = a.entries.iter().find(|e| e.name == name && e.ty.and_then(|t| exe.ext(t)) == Some(kind)).ok_or_else(|| format!("{name:016x} is missing"))?;
    a.read(exe, e).map_err(text("archive entry"))
}

// ---- Gfx10 tiles ----
const TILE_4K: [[i32; 12]; 5] = [
    [1, 2, 3, 4, -1, -2, -3, -4, -5, 5, -6, 6],
    [0, 1, 2, 3, -1, -2, -3, 4, -4, 5, -5, 6],
    [0, 0, 1, 2, -1, -2, -3, 3, -4, 4, -5, 5],
    [0, 0, 0, 1, -1, -2, 2, 3, -3, 4, -4, 5],
    [0, 0, 0, 0, -1, -2, 1, 2, -3, 3, -4, 4],
];
const TILE_64K: [[i32; 16]; 5] = [
    [1, 2, 3, -2, -1, -3, 4, -4, -5, 5, -6, 6, -7, 7, -8, 8],
    [0, 1, 2, 3, -1, -2, -3, 4, -4, 5, -5, 6, -6, 7, -7, 8],
    [0, 0, 1, 2, -1, -2, 3, -3, -4, 4, -5, 5, -6, 6, -7, 7],
    [0, 0, 0, 1, -1, 2, 3, -2, -3, 4, -4, 5, -5, 6, -6, 7],
    [0, 0, 0, 0, -1, -2, 1, 2, -3, 3, -4, 4, -5, 5, -6, 6],
];
const TAIL_GRID: [(usize, usize); 5] = [(16, 16), (16, 8), (8, 8), (8, 4), (4, 4)];

fn part(pattern: &[i32], v: usize, from_x: bool) -> usize {
    let mut acc = 0;
    for (bit, &s) in pattern.iter().enumerate() {
        if from_x && s > 0 {
            acc |= ((v >> (s - 1)) & 1) << bit;
        } else if !from_x && s < 0 {
            acc |= ((v >> (-s - 1)) & 1) << bit;
        }
    }
    acc
}

struct Level { across: usize, down: usize, stored: usize, tx: usize, ty: usize, offset: usize, region: usize, tail: bool }
struct Layout { tile: usize, element: usize, tile_across: usize, tile_down: usize, levels: Vec<Level>, size: usize }

impl Layout {
    fn new(width: usize, height: usize, mips: usize, format: u32, tile: usize) -> Res<Layout> {
        let element = match format { 71 | 72 | 80 | 81 => 8, 77 | 78 | 83 | 84 | 95 | 96 | 98 | 99 => 16,
            _ => return Err(format!("texture format {format}")) };
        if mips < 1 { return Err("no mips".into()); }
        let log = if element == 8 { 3 } else { 4 };
        let (across, down) = (width.div_ceil(4), height.div_ceil(4));
        let (half, max_tail) = if tile == 4096 { (6, 8) } else { (8, 12) };
        let (tile_across, tile_down) = (1usize << (half - log / 2), 1usize << (half - (log + 1) / 2));
        let size_of = |l: usize| (((across + (1 << l) - 1) >> l).max(1), ((down + (1 << l) - 1) >> l).max(1));
        let mut levels = Vec::new();
        let mut tail = mips;
        for i in 0..mips {
            let (w, h) = size_of(i);
            if mips > 1 && w <= tile_across / 2 && h <= tile_down && mips - i <= max_tail { tail = i; break; }
            let stored = w.div_ceil(tile_across) * tile_across;
            let region = stored * h.div_ceil(tile_down) * tile_down * element;
            levels.push(Level { across: w, down: h, stored, tx: 0, ty: 0, offset: 0, region, tail: false });
        }
        let mut offset = if tail < mips { tile } else { 0 };
        for l in levels.iter_mut().rev() { l.offset = offset; offset += l.region; }
        let (gx, gy) = TAIL_GRID[log];
        for i in tail..mips {
            let e = max_tail - 1 - (i - tail);
            let place = if e > 6 { 16usize << e } else { e << 8 };
            let (mut x, mut y) = (0, 0);
            for bit in 0..6 { x |= ((place >> (9 + 2 * bit)) & 1) << bit; y |= ((place >> (8 + 2 * bit)) & 1) << bit; }
            let (w, h) = size_of(i);
            levels.push(Level { across: w, down: h, stored: tile_across, tx: x * gx, ty: y * gy, offset: 0, region: tile, tail: true });
        }
        Ok(Layout { tile, element, tile_across, tile_down, levels, size: offset })
    }
    // Where each block of a level sits, row by row.
    fn offsets(&self, l: &Level) -> Vec<usize> {
        let log = if self.element == 8 { 3 } else { 4 };
        let pat: &[i32] = if self.tile == 4096 { &TILE_4K[log] } else { &TILE_64K[log] };
        let xs: Vec<usize> = (0..l.across).map(|x| part(pat, x + l.tx, true)).collect();
        let mut out = Vec::with_capacity(l.across * l.down);
        for y in 0..l.down {
            let yy = part(pat, y + l.ty, false);
            let row = (y / self.tile_down) * (l.stored / self.tile_across);
            for (x, ix) in xs.iter().enumerate() {
                out.push(l.offset + self.tile * (row + x / self.tile_across) + (yy | ix));
            }
        }
        out
    }
}

// ---- texture pools ----
struct Chunk { off: u64, end: u64, va: i64, size: i64, codec: u32, pad: u64 }

fn fetch(game: &Path, key: u64) -> Res<([u8; 16], Layout, Vec<u8>, Vec<u32>)> {
    let path = game.join(format!("data/ttdb/peds/ttdb_peds_{}_3.ttpf", key & 3));
    let mut f = File::open(&path).map_err(text("texture pool"))?;
    let mut get = |at: u64, n: usize| -> Res<Vec<u8>> {
        let mut b = vec![0u8; n];
        f.seek(SeekFrom::Start(at)).map_err(text("texture pool"))?;
        f.read_exact(&mut b).map_err(text("texture pool"))?;
        Ok(b)
    };
    let head = get(0, 16)?;
    let count = u32_at(&head, 4)? as usize;
    if &head[..4] != b"RDS5" || !(3..=4_000_000).contains(&count) { return Err("not a texture pool".into()); }
    let raw = get(16, count * 8)?;
    let etpf = ((24 + (count - 1) * 8).div_ceil(256) * 256) as u64;
    let h = get(etpf, 16)?;
    let n = u32_at(&h, 8)? as usize;
    if &h[..4] != b"ETPF" || u32_at(&h, 4)? != 634 || n == 0 || n > 1_000_000 { return Err("unknown texture pool".into()); }
    let listed = get(etpf + 16, n * 24)?;
    let i = (0..n).find(|&i| u64_at(&listed, n * 16 + i * 8) == Ok(key)).ok_or("texture is missing")?;
    let rec: [u8; 16] = listed[i * 16..i * 16 + 16].try_into().unwrap();
    let (a, b, c) = (u32_at(&rec, 0)?, u32_at(&rec, 4)?, u32_at(&rec, 8)?);
    let page = c & 0x1F_FFFF;
    if page == 0 || page == 0x1F_FFFF { return Err("texture has no place in its pool".into()); }
    let base = page as i64 * 4096;
    let tile = if ((b >> 23) >> 1) & 15 == 0 { 65536 } else { 4096 };
    let layout = Layout::new((a & 0x3FFF) as usize + 1, ((a >> 14) & 0x3FFF) as usize + 1, ((a >> 28) + (b & 7)) as usize, (b >> 3) & 0x7F, tile)?;
    let rows: Vec<u64> = (0..count).map(|i| u64_at(&raw, i * 8).unwrap()).collect();
    let end = base + layout.size as i64;
    let chunks: Vec<Chunk> = rows.windows(2).map(|w| {
        let va = |v: u64| (((v >> 30) & 0x3F_FFFF) * 4096) as i64;
        Chunk { off: (w[0] & 0x3FF_FFFF) * 256, end: (w[1] & 0x3FF_FFFF) * 256, va: va(w[0]), size: va(w[1]) - va(w[0]),
            codec: (w[0] >> 26) as u32 & 15, pad: w[0] >> 52 }
    }).filter(|c| c.va < end && c.va + c.size > base).collect();
    let mut data = Vec::with_capacity(layout.size);
    for c in &chunks {
        let len = c.end.checked_sub(c.off + c.pad).filter(|&l| l < 1 << 28).ok_or("bad texture chunk")?;
        let mut p = get(c.off, len as usize)?;
        if c.codec & 8 != 0 {
            let mut plain = Vec::new();
            flate2::read::ZlibDecoder::new(&p[..]).read_to_end(&mut plain).map_err(text("texture chunk"))?;
            p = plain;
        }
        if c.codec & 7 != 0 { return Err("texture chunk needs another decoder".into()); }
        let start = c.va - base;
        if p.len() as i64 != c.size || start.max(0) != data.len() as i64 { return Err("texture chunk does not fit".into()); }
        data.extend_from_slice(&p[(-start).max(0) as usize..((layout.size as i64 - start).min(c.size)) as usize]);
    }
    if data.len() != layout.size { return Err("texture is cut short".into()); }
    let whole = chunks.first().map(|c| c.va) == Some(base) && chunks.iter().map(|c| c.size).sum::<i64>() == layout.size as i64
        && chunks.len() <= 32 && chunks.iter().all(|c| c.size % 4096 == 0);
    let pieces = if whole { chunks.iter().map(|c| c.size as u32).collect() } else { pieces(&layout) };
    Ok((rec, layout, data, pieces))
}
fn pieces(l: &Layout) -> Vec<u32> {
    let mut big: Vec<&Level> = l.levels.iter().filter(|v| !v.tail).collect();
    let small = l.size - big.iter().map(|v| v.region).sum::<usize>();
    let mut out = Vec::new();
    if small > 0 { out.push(small as u32); }
    big.sort_by_key(|v| v.offset);
    for v in big {
        let mut left = v.region;
        while left > 0 { let n = left.min(1 << 20); out.push(n as u32); left -= n; }
    }
    out
}

// ---- face regions ----
fn rgb(k: u32) -> [i32; 3] { [((k >> 11) * 255 / 31) as i32, (((k >> 5) & 63) * 255 / 63) as i32, ((k & 31) * 255 / 31) as i32] }
fn bc1(b: &[u8]) -> [[i32; 3]; 16] {
    let (a, c) = (u16::from_le_bytes([b[0], b[1]]) as u32, u16::from_le_bytes([b[2], b[3]]) as u32);
    let m = u32::from_le_bytes([b[4], b[5], b[6], b[7]]);
    let (x, y) = (rgb(a), rgb(c));
    let mix = |p: i32, q: i32, d: i32| [0, 1, 2].map(|i| (p * x[i] + q * y[i]) / d);
    let pal = if a <= c { [x, y, mix(1, 1, 2), [0; 3]] } else { [x, y, mix(2, 1, 3), mix(1, 2, 3)] };
    std::array::from_fn(|i| pal[(m >> (2 * i)) as usize & 3])
}

/// Codes 1 to 7 follow the material IDs, 8 to 10 are the painted eye, then ear tips, extra markings, teeth and crown.
fn region(cat: bool, x: f64, y: f64, c: [i32; 3], p: i32) -> u8 {
    let [r, g, b] = c;
    let (hi, lo) = (r.max(g).max(b), r.min(g).min(b));
    let (mut eye, u, v, iris);
    if cat {
        eye = 326. < x && x < 433. && y < 92.;
        u = (x - 401.) / 24.; v = (y - 50.) / 38.;
        iris = b > r + 13 && b > g + 5;
        if eye && r > b + 18 && r > 100 { eye = false; }
    } else {
        eye = 422. < x && x < 511. && 346. < y && y < 426.;
        u = (x - 485.) / 23.5; v = (y - 388.) / 31.;
        iris = r > b + 15 && r > g + 5 && u * u + v * v < 1.14;
    }
    let d = u * u + v * v;
    if eye && (p == 7 || iris || (hi - lo < 16 && lo > 105)) {
        if d < 0.44 && (hi < 87 || (cat && r < 92 && b < 165)) { return 9; }
        if !cat && d < 0.29 && r < 175 && g < 115 && b < 80 { return 9; }
        if cat && !iris && hi - lo > 30 { return 0; }
        if (iris || d < 1.03) && lo < 219 { return 8; }
        if lo > 85 && hi - lo < 35 { return 10; }
        return 0;
    }
    if p == 7 { return 0; }
    if cat {
        if x < 78. && y > 451. { return 13; }
        if 222. < x && x < 294. && 358. < y && y < 388. && g < 145 { return 4; }
        if 148. < x && x < 367. && y > 418. && g < 154 { return 5; }
        if 188. < x && x < 322. && 379. < y && y < 457. && g > 168 { return 3; }
        if x < 208. && y < 65. && lo < 84 { return 6; }
        if 180. < x && x < 333. && 141. < y && y < 203. && g > 175 { return 12; }
        if 126. < x && x < 386. && 116. < y && y < 258. && p == 1 { return 2; }
        if p == 6 { return 7; }
        if y > 353. && (x < 146. || x > 366.) { return 11; }
    } else {
        if 454. < x && 180. < y && y < 253. && hi < 85 { return 6; }
        if 110. < x && x < 182. && 315. < y && y < 410. && (p == 2 || lo > 84) { return 13; }
        if ((x < 56. && 266. < y && y < 397.) || (343. < x && x < 403. && 294. < y && y < 411.)) && r > g + 38 { return 7; }
        if 198. < x && x < 305. && 363. < y && y < 435. && (p == 3 || (hi < 65 && r - g < 15)) { return 4; }
        if y > 405. && (x < 240. || x > 272.) {
            return if p == 4 || ((128. < x && x < 235.) || (278. < x && x < 385.)) { 5 } else { 11 };
        }
        if y > 152. && y < 390. && ((lo > 98 && hi - lo < 60)
            || ((x < 186. || x > 325.) && 177. < y && y < 295. && (x < 136. || x > 376.))) { return 2; }
        if 184. < x && x < 329. && 224. < y && y < 365. {
            return if r < 169 && y < 300. && (x < 247. || x > 267.) { 12 } else { 3 };
        }
    }
    if 154. < x && x < 358. && y < 126. { return 14; }
    if (3..=6).contains(&p) { return p as u8 + 1; }
    1
}

const HEADS: [u64; 3] = [0x43C1BFCBEEFC5EC2, 0xE2D403B69A7123DD, 0x535CC4DEB6BBEC59];
const IDS: [u64; 2] = [0xD7AACCDAD8592C0C, 0x248BBB2E084089A5];

// The red and alpha channels of the 1024 x 1024 part map.
fn part_map(game: &Path, cat: bool) -> Res<Vec<[u8; 2]>> {
    let (_, l, data, _) = fetch(game, IDS[cat as usize])?;
    let top = &l.levels[0];
    if l.element != 16 || top.across != 256 || top.down != 256 { return Err("unexpected part map".into()); }
    let mut out = vec![[0u8; 2]; 1 << 20];
    for (i, o) in l.offsets(top).into_iter().enumerate() {
        let mut px = [0u8; 64];
        bcdec_rs::bc7(data.get(o..o + 16).ok_or("short part map")?, &mut px, 16);
        for j in 0..16 {
            out[(i / 256 * 4 + j / 4) * 1024 + i % 256 * 4 + j % 4] = [px[j * 4], px[j * 4 + 3]];
        }
    }
    Ok(out)
}

fn face(game: &Path, index: usize) -> Res<Vec<u8>> {
    let key = HEADS[index];
    let (rec, layout, stock, pieces) = fetch(game, key)?;
    if layout.element != 8 || layout.size != 700416 || pieces.len() > 32 { return Err("unexpected face texture".into()); }
    let mut out = vec![0u8; 512];
    let mut put = |at: usize, b: &[u8]| out[at..at + b.len()].copy_from_slice(b);
    // VISE DGTX v2 replacement. The GPU base is assigned at load.
    put(0, b"DGTX");
    for (i, v) in [2u32, 1, layout.tile as u32].into_iter().enumerate() { put(4 + 4 * i, &v.to_le_bytes()); }
    put(16, &key.to_le_bytes());
    put(24, &rec);
    put(32, &(u32_at(&rec, 8)? & !0x1F_FFFF).to_le_bytes());
    put(40, &(stock.len() as u32).to_le_bytes());
    put(44, &(pieces.len() as u32).to_le_bytes());
    for (i, v) in pieces.iter().enumerate() { put(48 + 4 * i, &v.to_le_bytes()); }
    let rel = format!("data\\ttdb\\peds\\ttdb_peds_{}_3.ttpf", key & 3);
    put(176, &(rel.len() as u16).to_le_bytes());
    put(178, rel.as_bytes());
    let cat = index == 2;
    let map = part_map(game, cat)?;
    let mut mask = vec![0u8; stock.len() * 2];
    for (mip, l) in layout.levels.iter().enumerate() {
        for (i, o) in layout.offsets(l).into_iter().enumerate() {
            let (x0, y0) = (i % l.across * 4, i / l.across * 4);
            for (j, c) in bc1(&stock[o..o + 8]).into_iter().enumerate() {
                let x = ((x0 + j % 4) << mip) + (1 << mip) / 2;
                let y = ((y0 + j / 4) << mip) + (1 << mip) / 2;
                let [id, alpha] = *map.get(1024 * y + x).ok_or("face texture does not match its part map")?;
                let p = if alpha > 120 { (id as i32 / 4).min(7) } else { -1 };
                mask[o * 2 + j] = region(cat, x as f64 / 2., y as f64 / 2., c, p);
            }
        }
    }
    out.extend_from_slice(&stock);
    out.extend_from_slice(&mask);
    Ok(out)
}

// ---- the 256 suit colours ----
fn palette(game: &Path, exe: &Exe) -> Res<Vec<u8>> {
    const NAME: u32 = 0x1A5E6FBF;
    let outer = Archive::open(exe, &game.join("textures.rpf")).map_err(text("textures.rpf"))?;
    let e = outer.entries.iter().find(|e| e.name == 0x66e64c2d0772ecb8).ok_or("palette archive is missing")?;
    let inner = outer.nested(exe, e, "palette").map_err(text("palette archive"))?;
    let data = entry(exe, &inner, 0xb8629fb6c04b2981, "ztd")?;
    let at = |o: usize| -> Res<usize> { (u64_at(&data, o)? as usize).checked_sub(0x5000_0000).ok_or_else(|| "bad pointer".into()) };
    let count = u16_at(&data, 0x28)? as usize;
    let (names, list) = (at(0x20)?, at(0x30)?);
    let i = (0..count).find(|&i| u32_at(&data, names + 4 * i) == Ok(NAME)).ok_or("palette is missing")?;
    let t = at(list + 8 * i)?;
    let offset = u64_at(&data, t + 0x18)? as usize & 0x0FFF_FFFF;
    if (u16_at(&data, t + 0x38)?, u16_at(&data, t + 0x3A)?, data.get(t + 0x3F)) != (64, 256, Some(&29)) { return Err("unexpected palette".into()); }
    let start = data.len().checked_sub(0x2177000).ok_or("palette is cut short")? + offset;
    let block = data.get(start..start + 65536).ok_or("palette is cut short")?;
    let mut out = b"FPAL".to_vec();
    for v in [1u16, 256, 64, 29] { out.extend_from_slice(&v.to_le_bytes()); }
    for v in [NAME, BUILD] { out.extend_from_slice(&v.to_le_bytes()); }
    for y in 0..256 {
        for x in 0..64 {
            let p = (y / 32) * 2 * 4096 + (x / 32) * 4096 + (part(&TILE_4K[2], x, true) | part(&TILE_4K[2], y, false));
            out.extend_from_slice(&block[p..p + 3]);
        }
    }
    // Known colours must come out exactly.
    for (row, want) in [(0, [0x15, 0x15, 0x15]), (5, [0xB4, 0xB4, 0xB4]), (19, [0xDB, 0xDE, 0xA0]), (111, [0xC4, 0xA4, 0xD6]), (142, [0x16, 0x4E, 0xE4])] {
        if out[20 + row * 192 + 87..][..3] != want { return Err("palette layout check failed".into()); }
    }
    let sum = out.iter().fold(0u32, |s, &b| (s * 31 + b as u32) & 0xFFFF);
    out.extend_from_slice(&(sum as u16).to_le_bytes());
    Ok(out)
}

fn save(path: PathBuf, data: &[u8]) -> Res<()> {
    let tmp = path.with_extension("tmp");
    fs::write(&tmp, data).map_err(text("could not write"))?;
    fs::rename(&tmp, &path).map_err(text("could not write"))
}

pub fn prepare(game: &Path, out: &Path) -> Res<()> {
    check(game)?;
    let dir = out.join("regions-080");
    fs::create_dir_all(&dir).map_err(text("data folder"))?;
    let exe = Exe::load(&game.join("game_scarlett_master.exe")).map_err(text("game executable"))?;
    let packs = Archive::open(&exe, &game.join("packs.rpf")).map_err(text("packs.rpf"))?;
    for c in ["c", "m", "g", "s", "b"] {
        let name = hash::name64(&format!("packs/base/models/metapeds_{c}"));
        save(dir.join(format!("strand-{c}.bin")), &entry(&exe, &packs, name, "zmt")?)?;
    }
    let data = Archive::open(&exe, &game.join("data.rpf")).map_err(text("data.rpf"))?;
    save(dir.join("materials.bin"), &entry(&exe, &data, 0x4cea80659ef19fb7, "zmt")?)?;
    for i in 0..3 { save(dir.join(format!("face-{i}.bin")), &face(game, i)?)?; }
    // Last, so a finished palette means a finished setup.
    save(out.join("palette-vibrant.bin"), &palette(game, &exe)?)
}

/// 0 when every file was made, 1 when not (the reason is in `why`), 2 on an internal fault.
/// # Safety
/// The paths are NUL-terminated UTF-16; `why` holds `cap` bytes.
#[no_mangle]
pub unsafe extern "C" fn furverts_prepare(game: *const u16, out: *const u16, why: *mut u8, cap: usize) -> i32 {
    let path = |p: *const u16| -> PathBuf {
        let n = (0..32768).take_while(|&i| *p.add(i) != 0).count();
        #[cfg(windows)]
        { use std::os::windows::ffi::OsStringExt; std::ffi::OsString::from_wide(std::slice::from_raw_parts(p, n)).into() }
        #[cfg(not(windows))]
        { String::from_utf16_lossy(std::slice::from_raw_parts(p, n)).into() }
    };
    let (g, o) = (path(game), path(out));
    let (code, msg) = match std::panic::catch_unwind(|| prepare(&g, &o)) {
        Ok(Ok(())) => (0, String::new()),
        Ok(Err(e)) => (1, e),
        Err(_) => (2, "internal fault".to_string()),
    };
    if cap > 0 {
        let n = msg.len().min(cap - 1);
        std::ptr::copy_nonoverlapping(msg.as_ptr(), why, n);
        *why.add(n) = 0;
    }
    code
}
