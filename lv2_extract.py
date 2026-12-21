"""Extract sprite records from Lost Vikings 2 .LVL files (first working pass).

Findings (2026-12-20):
- A .LVL starts with the magic "DATA".
- Sprites live in tagged records: [u32 "TRPS"][u32 width][u32 height][width*height bytes]
  (one byte per pixel, palette indices, uncompressed). "TRPS" is the tag as stored;
  read as a little-endian u32 it is "SPRT".
- T1.LVL holds 2274 such records (8x8 tiles up to 33x32 character frames).

Usage:
    python lv2_extract.py <file.LVL> <out_dir> [--min 16]

Writes one PGM (8-bit gray of the palette index) per record and prints a summary.
Palettes are not decoded yet - the next step is finding the palette records (or the
palette inside LOSTV.EXE) to produce real RGB output.
"""
import collections, os, struct, sys


def main():
    src = sys.argv[1]
    out_dir = sys.argv[2] if len(sys.argv) > 2 else 'lv2_out'
    min_size = 16
    if '--min' in sys.argv:
        min_size = int(sys.argv[sys.argv.index('--min') + 1])
    d = open(src, 'rb').read()
    if d[:4] != b'DATA':
        print('warning: no DATA magic at 0')
    os.makedirs(out_dir, exist_ok=True)
    recs = []
    i = d.find(b'TRPS')
    while i >= 0:
        if i + 12 <= len(d):
            w, h = struct.unpack_from('<II', d, i + 4)
            if 1 <= w <= 320 and 1 <= h <= 320 and i + 12 + w * h <= len(d):
                recs.append((i, w, h, d[i + 12:i + 12 + w * h]))
        i = d.find(b'TRPS', i + 4)
    print('%s: %d sprite records' % (os.path.basename(src), len(recs)))
    sizes = collections.Counter((w, h) for _, w, h, _ in recs)
    for (w, h), n in sizes.most_common(10):
        print('   %dx%d x%d' % (w, h, n))
    written = 0
    for n, (off, w, h, data) in enumerate(recs):
        if w < min_size or h < min_size:
            continue
        path = os.path.join(out_dir, 'spr_%04d_%dx%d_%06X.pgm' % (n, w, h, off))
        with open(path, 'wb') as f:
            f.write(b'P5\n%d %d\n255\n' % (w, h))
            f.write(data)
        written += 1
    print('   wrote %d images (min %d) to %s' % (written, min_size, out_dir))


if __name__ == '__main__':
    main()
