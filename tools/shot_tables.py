"""Writes port/src/game/shot_tables.h: the player's shots' data tables (ship 0, 0x821F5DD0), from the
XBLA default.exe. The header is generated from the game's data, so it stays local (never uploaded).
Usage: shot_tables.py DEFAULT_EXE OUT_H"""
import struct
import sys

# (comment, address, name, rows, columns): 32-bit big-endian words, row by row
TABLES = [
    ('shots counted per weapon level (player +0x28)', 0x82031E60, 'kCap', 1, 8),
    ("a shot's reach by its kind (left, up, right, down)", 0x82031E80, 'kShotBox', 7, 4),
    ('types 2,5-8,0xA,0x17,0x2D,0x2E,0x3C by state (row 0 = state -1 of type 2)', 0x820300E8, 'kType2', 9, 4),
    ('type 0x1D: three boxes', 0x82030178, 'kType1D', 3, 4),
    ('type 0x11 by params[2] (5-9 flip up/down, params[0] flips left/right)', 0x820301A8, 'kType11', 5, 4),
    ('type 0x12, the same way', 0x820301F8, 'kType12', 5, 4),
    ('type 0x2C by part', 0x82030248, 'kType2C', 11, 4),
    ('type 0x32: two boxes', 0x820302F8, 'kType32', 2, 4),
    ('type 0x47 (row 1 is the second box of the first ring)', 0x82030320, 'kType47', 2, 4),
    ('type 0x48: 23 boxes as (x0, y0, x1, y1) offsets', 0x82030360, 'kType48', 23, 4),
    ('type 0x49: three boxes', 0x820304D0, 'kType49', 3, 4),
    ('type 0x4B: points in each beam path', 0x820304FC, 'kType4BLen', 1, 40),
    ('type 0x4B: beam paths, three points each', 0x82030588, 'kType4BPath', 40, 6),
    ('bunker tiles: 28 shapes of 4 triangles (x0,y0,x1,y1,x2,y2; x0 -1 ends)', 0x82030960, 'kTiles', 112, 6),
]


def hexv(v):
    return '-0x%X' % -v if v < 0 else '0x%X' % v


def main(exe, out):
    d = open(exe, 'rb').read()
    lines = ['// Data tables of the player\'s shots (ship 0 0x821F5DD0), read from the XBLA default.exe.',
             '// Boxes are (left, top, right, bottom) reaches from the enemy\'s position unless noted.',
             '#pragma once', '#include <cstdint>', '', 'namespace game::shot_tables {']
    for comment, addr, name, rows, cols in TABLES:
        o = addr - 0x82000000
        w = struct.unpack('>%di' % (rows * cols), d[o:o + 4 * rows * cols])
        lines.append('// %s (0x%08X)' % (comment, addr))
        lines.append('inline constexpr int32_t %s[%d][%d] = {' % (name, rows, cols))
        for r in range(rows):
            lines.append('    {' + ', '.join(hexv(v) for v in w[r * cols:(r + 1) * cols]) + '},')
        lines.append('};')
    lines += ['', '}  // namespace game::shot_tables', '']
    open(out, 'w').write('\n'.join(lines))


if __name__ == '__main__':
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2])
