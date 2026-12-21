# Directory and layout helpers from letilav0/VISE scripts/stream-texture/ttpf.py (MIT, see VISE-LICENSE.txt).
"""Texture pool (.ttpf) directory reading, PNG -> BC encoding and Gfx10 tiling.

Used by scripts/stream-texture/stream_texture.py to build .dgtex add/replace files.
Only the pool directory (header, key/record lists, chunk table) is read from the stock
pool; no game file is ever written. PNG encoding uses Pillow and (for BC7) NumPy.
"""

from __future__ import annotations

import struct
from pathlib import Path

# DXGI BC format numbers used by GTA VI 1.0.2.1 texture pools.
FORMAT_NAMES = {
    71: "BC1_UNORM",
    72: "BC1_UNORM_SRGB",
    77: "BC3_UNORM",
    78: "BC3_UNORM_SRGB",
    80: "BC4_UNORM",
    81: "BC4_SNORM",
    83: "BC5_UNORM",
    84: "BC5_SNORM",
    95: "BC6H_UF16",
    96: "BC6H_SF16",
    98: "BC7_UNORM",
    99: "BC7_UNORM_SRGB",
}
ELEMENT_BYTES = {
    71: 8, 72: 8,
    77: 16, 78: 16,
    80: 8, 81: 8,
    83: 16, 84: 16,
    95: 16, 96: 16,
    98: 16, 99: 16,
}
BLOCK_FORMATS = set(range(70, 85)) | {95, 96, 98, 99}

# Gfx10 4 KiB / 64 KiB tile swizzle patterns (Mesa addrlib, MIT).
PATTERNS_4K = [
    [1, 2, 3, 4, -1, -2, -3, -4, -5, 5, -6, 6],
    [0, 1, 2, 3, -1, -2, -3, 4, -4, 5, -5, 6],
    [0, 0, 1, 2, -1, -2, -3, 3, -4, 4, -5, 5],
    [0, 0, 0, 1, -1, -2, 2, 3, -3, 4, -4, 5],
    [0, 0, 0, 0, -1, -2, 1, 2, -3, 3, -4, 4],
]
PATTERNS_64K = [
    [1, 2, 3, -2, -1, -3, 4, -4, -5, 5, -6, 6, -7, 7, -8, 8],
    [0, 1, 2, 3, -1, -2, -3, 4, -4, 5, -5, 6, -6, 7, -7, 8],
    [0, 0, 1, 2, -1, -2, 3, -3, -4, 4, -5, 5, -6, 6, -7, 7],
    [0, 0, 0, 1, -1, 2, 3, -2, -3, 4, -4, 5, -5, 6, -6, 7],
    [0, 0, 0, 0, -1, -2, 1, 2, -3, 3, -4, 4, -5, 5, -6, 6],
]
TAIL_GRID = [(16, 16), (16, 8), (8, 8), (8, 4), (4, 4)]


def format_name(fmt: int) -> str:
    return FORMAT_NAMES.get(fmt, f"format{fmt}")


def tile_for_mode(mode: int) -> int:
    """Stock pools with mode 0 use 64 KiB tiles; other modes (e.g. 4) use 4 KiB tiles."""
    return 65536 if ((mode >> 1) & 0xF) == 0 else 4096


def element_bytes(fmt: int) -> int:
    if fmt not in ELEMENT_BYTES:
        raise ValueError(f"unsupported texture format {fmt}")
    return ELEMENT_BYTES[fmt]


def descriptor_fields(desc: bytes) -> dict:
    a, b, c = struct.unpack_from("<III", desc)
    base = (c & 0x1FFFFF) * 4096 if (c & 0x1FFFFF) not in (0, 0x1FFFFF) else None
    return {
        "width": (a & 0x3FFF) + 1,
        "height": ((a >> 14) & 0x3FFF) + 1,
        "mips": (a >> 28) + (b & 7),
        "format": (b >> 3) & 0x7F,
        "depth": ((b >> 10) & 0x7FF) + 1,
        "dimension": (b >> 21) & 3,
        "mode": b >> 23,
        "base": base,
    }


# ---- Gfx10 tiling ---------------------------------------------------------------------------------

def _part(pattern, v: int, from_x: bool) -> int:
    acc = 0
    for bit, shift in enumerate(pattern):
        if from_x and shift > 0:
            acc |= ((v >> (shift - 1)) & 1) << bit
        elif not from_x and shift < 0:
            acc |= ((v >> (-shift - 1)) & 1) << bit
    return acc


class Level:
    __slots__ = ("across", "down", "stored_across", "tile_x", "tile_y", "offset", "region", "tail")

    def __init__(self, across, down, stored_across, tile_x, tile_y, region, tail=False):
        self.across = across
        self.down = down
        self.stored_across = stored_across
        self.tile_x = tile_x
        self.tile_y = tile_y
        self.offset = 0
        self.region = region
        self.tail = tail


class Layout:
    """Maps mip levels of one 2D texture into a tiled GPU allocation."""

    def __init__(self, width: int, height: int, mips: int, fmt: int, tile: int):
        if tile not in (4096, 65536):
            raise ValueError(f"unsupported tile size {tile}")
        element = element_bytes(fmt)
        log = element.bit_length() - 1
        block = 4 if fmt in BLOCK_FORMATS else 1
        across = (width + block - 1) // block
        down = (height + block - 1) // block
        if mips < 1:
            raise ValueError("mips must be >= 1")
        half_bits, max_tail = (6, 8) if tile == 4096 else (8, 12)
        self.tile = tile
        self.element = element
        self.tile_across = 1 << (half_bits - log // 2)
        self.tile_down = 1 << (half_bits - (log + 1) // 2)

        def size_of(level):
            return max(1, (across + (1 << level) - 1) >> level), max(1, (down + (1 << level) - 1) >> level)

        levels = []
        tail = mips
        for i in range(mips):
            w, h = size_of(i)
            if mips > 1 and w <= self.tile_across // 2 and h <= self.tile_down and mips - i <= max_tail:
                tail = i
                break
            stored_across = ((w + self.tile_across - 1) // self.tile_across) * self.tile_across
            stored_down = ((h + self.tile_down - 1) // self.tile_down) * self.tile_down
            levels.append(Level(w, h, stored_across, 0, 0, stored_across * stored_down * element))
        offset = tile if tail < mips else 0
        for level in reversed(levels):
            level.offset = offset
            offset += level.region
        grid_x, grid_y = TAIL_GRID[log]
        for i in range(tail, mips):
            entry = max_tail - 1 - (i - tail)
            place = (16 << entry) if entry > 6 else (entry << 8)
            x = y = 0
            for bit in range(6):
                x |= ((place >> (9 + 2 * bit)) & 1) << bit
                y |= ((place >> (8 + 2 * bit)) & 1) << bit
            w, h = size_of(i)
            levels.append(Level(w, h, self.tile_across, x * grid_x, y * grid_y, tile, tail=True))
        self.levels = levels
        self.tail = tail
        self.size = offset

    def _encode_level(self, level_index: int, data: bytes, out: bytearray, tail_buf: bytearray | None):
        level = self.levels[level_index]
        element = self.element
        expect = level.across * level.down * element
        if len(data) != expect:
            raise ValueError(f"level {level_index}: expected {expect} bytes, got {len(data)}")
        pattern = PATTERNS_4K if self.tile == 4096 else PATTERNS_64K
        pat = pattern[element.bit_length() - 1]
        tiles_across = level.stored_across // self.tile_across
        xparts = [_part(pat, x + level.tile_x, True) for x in range(level.across)]
        src = 0
        if level.tail:
            for y in range(level.down):
                ypart = _part(pat, y + level.tile_y, False)
                for x in range(level.across):
                    at = xparts[x] | ypart
                    tail_buf[at:at + element] = data[src:src + element]
                    src += element
            return
        for y in range(level.down):
            row = (y // self.tile_down) * tiles_across
            ypart = _part(pat, y, False)
            for x in range(level.across):
                tile_index = row + x // self.tile_across
                at = level.offset + tile_index * self.tile + (xparts[x] | ypart)
                out[at:at + element] = data[src:src + element]
                src += element

    def tiled(self, levels: list[bytes]) -> bytes:
        """Tile mip payloads (largest first, linear block rows) into one allocation."""
        if len(levels) != len(self.levels):
            raise ValueError(f"expected {len(self.levels)} mip levels, got {len(levels)}")
        out = bytearray(self.size)
        tail_buf = bytearray(self.tile) if self.tail < len(self.levels) else None
        for i, data in enumerate(levels):
            self._encode_level(i, data, out, tail_buf)
        if tail_buf is not None:
            out[0:self.tile] = tail_buf
        return bytes(out)


# ---- stock pool directory -------------------------------------------------------------------------

def read_pool_directory(path: Path) -> dict:
    """Read a stock .ttpf pool's header, records, keys and chunk table (no texture data)."""
    path = Path(path)
    with open(path, "rb") as f:
        head = f.read(16)
        if len(head) < 16 or head[:4] != b"RDS5":
            raise ValueError(f"{path}: not an RDS5 texture pool")
        chunk_count = struct.unpack_from("<I", head, 4)[0]
        virtual_size = struct.unpack_from("<Q", head, 8)[0] & 0x00FFFFFFFFFFFFFF
        if chunk_count < 3 or chunk_count > 4000000:
            raise ValueError(f"{path}: impossible chunk count {chunk_count}")
        rows_raw = f.read(chunk_count * 8)
        if len(rows_raw) != chunk_count * 8:
            raise ValueError(f"{path}: chunk table is truncated")
        rows = list(struct.unpack_from(f"<{chunk_count}Q", rows_raw, 0))
        etpf = (24 + (chunk_count - 1) * 8 + 255) // 256 * 256
        f.seek(etpf)
        header = f.read(16)
        if len(header) < 16 or header[:4] != b"ETPF":
            raise ValueError(f"{path}: pool has no ETPF table")
        version, count, record_bytes = struct.unpack_from("<III", header, 4)
        if version != 634:
            raise ValueError(f"{path}: unsupported ETPF version {version}")
        if count == 0 or count > 1000000:
            raise ValueError(f"{path}: impossible texture count {count}")
        listed = f.read(count * 24)
    if len(listed) != count * 24:
        raise ValueError(f"{path}: pool directory is truncated")
    records = [listed[i * 16:i * 16 + 16] for i in range(count)]
    keys = list(struct.unpack_from(f"<{count}Q", listed, count * 16))
    for i in range(1, count):
        if keys[i] <= keys[i - 1]:
            raise ValueError(f"{path}: texture keys are not sorted")
    chunks = []
    for word, nxt in zip(rows, rows[1:]):
        off, end = (word & 0x3FFFFFF) * 256, (nxt & 0x3FFFFFF) * 256
        va, va_end = ((word >> 30) & 0x3FFFFF) * 4096, ((nxt >> 30) & 0x3FFFFF) * 4096
        chunks.append({
            "off": off, "end": end, "va": va, "size": va_end - va,
            "codec": (word >> 26) & 15, "pad": word >> 52,
        })
    return {
        "path": str(path), "chunk_count": chunk_count, "virtual_size": virtual_size,
        "etpf": etpf, "count": count, "record_bytes": record_bytes,
        "records": records, "keys": keys, "index_of": {k: i for i, k in enumerate(keys)},
        "chunks": chunks,
    }


def template_pieces(pool: dict, record: bytes, layout_size: int) -> list[int] | None:
    """Piece sizes for .dgtex: the template texture's own chunk split when it holds only it."""
    info = descriptor_fields(record)
    base = info["base"]
    if base is None:
        return None
    hits = [c for c in pool["chunks"] if c["va"] < base + layout_size and c["va"] + c["size"] > base]
    if (hits and hits[0]["va"] == base and sum(c["size"] for c in hits) == layout_size
            and len(hits) <= 32 and all(c["size"] % 4096 == 0 for c in hits)):
        return [c["size"] for c in hits]
    return None


def level_pieces(layout: Layout) -> list[int]:
    """Fallback split: small mips in one piece, large mips in pieces of at most 1 MiB."""
    big = [level for level in layout.levels if not level.tail]
    out = []
    small = layout.size - sum(level.region for level in big)
    if small:
        out.append(small)
    for level in sorted(big, key=lambda item: item.offset):
        left = level.region
        while left:
            take = min(left, 1 << 20)
            out.append(take)
            left -= take
    return out


# ---- PNG -> BC mip payloads -----------------------------------------------------------------------
