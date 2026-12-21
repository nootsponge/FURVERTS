r"""Export the suit tint palette for Furry's colour picker. Read-only on the game files.

Usage: python palette.py "<your game folder>" [output folder]
Default output: %LOCALAPPDATA%\VODKA\plugins\Kerosene\addons\lee.furry\palette-vibrant.bin

The palette is ped_tint_garment_vibrant (joaat 1A5E6FBF), a 64 x 256 R8G8B8A8_SRGB texture in the global
texture dictionary of build 1794606036. Each of the 256 rows is one colour as a dark-to-light ramp, and an
item's three tint bytes pick rows. Column 29 is the swatch colour: it reproduces the hex values another
mod shows for rows 0, 5, 6, 16, 19, 24, 26, 111, 142 and 144. Nothing from the game is put in Furry.asi:
this file stays on the machine that made it, like the region templates.
"""
from pathlib import Path
import os, struct, sys

sys.path.insert(0, str(Path(__file__).resolve().parent / 'regions'))
import ttpf as tx  # MIT, see regions/VISE-LICENSE.txt
import vicerpf

BUILD = 1794606036
PALETTE = 0x1A5E6FBF
INNER, DICT = '66e64c2d0772ecb8.rpf', 'b8629fb6c04b2981.ztd'
ROWS, COLS, SWATCH = 256, 64, 29
# Rows whose swatch is known from the game and must decode exactly (sanity check on the layout).
ANCHORS = {0: '151515', 5: 'B4B4B4', 6: 'DADADA', 19: 'DBDEA0', 111: 'C4A4D6', 142: '164EE4', 144: '0F308B'}


def check(game):
    with (game / 'game_scarlett_master.exe').open('rb') as f:
        f.seek(60)
        f.seek(int.from_bytes(f.read(4), 'little') + 8)
        if int.from_bytes(f.read(4), 'little') != BUILD:
            raise SystemExit('Unsupported game build')


def texture(data, name):
    """Header of one texture in the dictionary: (physical offset, width, height, format)."""
    count = struct.unpack_from('<H', data, 0x28)[0]
    hashes = struct.unpack_from(f'<{count}I', data, struct.unpack_from('<Q', data, 0x20)[0] - 0x50000000)
    pointers = struct.unpack_from(f'<{count}Q', data, struct.unpack_from('<Q', data, 0x30)[0] - 0x50000000)
    t = pointers[hashes.index(name)] - 0x50000000
    width, height = struct.unpack_from('<HH', data, t + 0x38)
    return struct.unpack_from('<Q', data, t + 0x18)[0] & 0x0FFFFFFF, width, height, data[t + 0x3F]


def rows(game):
    check(game)
    exe = game / 'game_scarlett_master.exe'
    data = vicerpf.Archive(str(game / 'textures.rpf'), str(exe)).open(INNER).read(DICT)
    offset, width, height, fmt = texture(data, PALETTE)
    if (width, height, fmt) != (COLS, ROWS, 29):
        raise SystemExit(f'Unexpected palette texture {width}x{height} format {fmt}')
    # The physical segment ends the decoded resource. Its last texture ends at 0x2177000.
    block = data[len(data) - 0x2177000 + offset:][:COLS * ROWS * 4]
    pattern = tx.PATTERNS_4K[2]  # 4 KiB Gfx10 tiles of 32 x 32 four-byte texels
    xs = [tx._part(pattern, x, True) for x in range(COLS)]
    out = []
    for y in range(ROWS):
        yy = tx._part(pattern, y, False)
        row = bytearray()
        for x in range(COLS):
            at = (y // 32) * (COLS // 32) * 4096 + (x // 32) * 4096 + (xs[x] | yy)
            row += block[at:at + 3]
        out.append(bytes(row))
    for r, colour in ANCHORS.items():
        got = out[r][SWATCH * 3:SWATCH * 3 + 3].hex().upper()
        if got != colour:
            raise SystemExit(f'Palette layout check failed: row {r} is {got}, expected {colour}')
    return out


def write(path, ramps):
    body = struct.pack('<4sHHHHII', b'FPAL', 1, ROWS, COLS, SWATCH, PALETTE, BUILD) + b''.join(ramps)
    check = 0
    for b in body:
        check = (check * 31 + b) & 0xFFFF
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_suffix('.tmp')
    tmp.write_bytes(body + struct.pack('<H', check))
    os.replace(tmp, path)


if __name__ == '__main__':
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    folder = Path(sys.argv[2]) if len(sys.argv) > 2 else \
        Path(os.environ['LOCALAPPDATA']) / 'VODKA/plugins/Kerosene/addons/lee.furry'
    target = folder / 'palette-vibrant.bin'
    write(target, rows(Path(sys.argv[1])))
    print(f'Wrote {target} ({target.stat().st_size} bytes)')
