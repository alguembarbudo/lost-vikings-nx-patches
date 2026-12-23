"""Extract the IMG atlases of the Blizzard Arcade Collection .sprite files.

A .sprite is RIFF/SPRT with LIST/IMGS holding RIFF/IMG blocks:
  fmt  = [8B name][0xFE padding][u32 checksum]["lz4 "][u16 width][u16 height]
  data = one LZ4 block

Usage: bac_sprite_extract.py <sprites_dir> <out_dir>

Writes, per sprite file and IMG index, <name>_<k>.bin (the decompressed payload)
plus a manifest.txt with the dimensions from the fmt chunk. The payload is
4 bytes per pixel; the RGB channels carry small palette indices (the pixel
encoding is still undecoded - see PLAN).
"""
import os, struct, sys


def lz4_block(src):
    out = bytearray()
    i, n = 0, len(src)
    while i < n:
        token = src[i]; i += 1
        lit = token >> 4
        if lit == 15:
            while True:
                b = src[i]; i += 1
                lit += b
                if b != 255:
                    break
        out += src[i:i + lit]
        i += lit
        if i >= n:
            break
        off = src[i] | (src[i + 1] << 8); i += 2
        mlen = token & 0xF
        if mlen == 15:
            while True:
                b = src[i]; i += 1
                mlen += b
                if b != 255:
                    break
        mlen += 4
        start = len(out) - off
        for k in range(mlen):
            out.append(out[start + k])
    return bytes(out)


def extract(path, out_dir):
    d = open(path, 'rb').read()
    name = os.path.splitext(os.path.basename(path))[0]
    lines = []
    off = 0
    k = 0
    while True:
        off = d.find(b'RIFF', off)
        if off < 0 or off + 12 > len(d):
            break
        sz = struct.unpack_from('<I', d, off + 4)[0]
        if d[off + 8:off + 12] == b'IMG ':
            end = off + 8 + sz
            p = off + 12
            fmt = data = None
            while p + 8 <= end:
                cid = d[p:p + 4]
                csz = struct.unpack_from('<I', d, p + 4)[0]
                if cid == b'fmt ':
                    fmt = d[p + 8:p + 8 + csz]
                elif cid == b'data':
                    data = d[p + 8:p + 8 + csz]
                p += 8 + csz + (csz & 1)
            if fmt is not None and data is not None:
                # the last 4 bytes of fmt: u16 width, u16 height
                w, h = struct.unpack_from('<HH', fmt, len(fmt) - 4)
                dec = lz4_block(data)
                out = os.path.join(out_dir, '%s_%d.bin' % (name, k))
                open(out, 'wb').write(dec)
                ok = (len(dec) == w * h * 4)
                lines.append('%s_%d.bin %dx%d %d bytes %s' % (name, k, w, h, len(dec), 'OK' if ok else 'SIZE MISMATCH'))
                k += 1
        off += 12
    return lines


def main():
    src = sys.argv[1]
    out = sys.argv[2]
    os.makedirs(out, exist_ok=True)
    all_lines = []
    for fn in sorted(os.listdir(src)):
        if not fn.endswith('.sprite'):
            continue
        lines = extract(os.path.join(src, fn), out)
        print(fn, len(lines), 'images')
        all_lines += lines
    open(os.path.join(out, 'manifest.txt'), 'w').write('\n'.join(all_lines) + '\n')
    print('manifest written:', len(all_lines), 'entries')


if __name__ == '__main__':
    main()
