import struct, zlib, os, collections, sys

# ---- PNG reader (RGBA/RGB/palette, 8-bit) ----
def read_png(path):
    data = open(path, 'rb').read()
    assert data[:8] == b'\x89PNG\r\n\x1a\n'
    pos = 8
    w = h = bd = ct = None
    idat = b''
    plte = None
    trns = None
    while pos < len(data):
        ln, typ = struct.unpack_from('>I4s', data, pos)
        payload = data[pos + 8: pos + 8 + ln]
        pos += 12 + ln
        if typ == b'IHDR':
            w, h, bd, ct = struct.unpack('>IIBB', payload[:10])
        elif typ == b'IDAT':
            idat += payload
        elif typ == b'PLTE':
            plte = payload
        elif typ == b'tRNS':
            trns = payload
        elif typ == b'IEND':
            break
    raw = zlib.decompress(idat)
    channels = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[ct]
    stride = (w * channels * bd + 7) // 8
    bpp = max(1, channels * bd // 8)
    out = bytearray(h * stride)
    prev = bytearray(stride)
    p = 0
    for y in range(h):
        ft = raw[p]; p += 1
        row = bytearray(raw[p:p + stride]); p += stride
        if ft == 1:
            for i in range(bpp, stride): row[i] = (row[i] + row[i - bpp]) & 0xFF
        elif ft == 2:
            for i in range(stride): row[i] = (row[i] + prev[i]) & 0xFF
        elif ft == 3:
            for i in range(stride):
                a = row[i - bpp] if i >= bpp else 0
                row[i] = (row[i] + ((a + prev[i]) >> 1)) & 0xFF
        elif ft == 4:
            for i in range(stride):
                a = row[i - bpp] if i >= bpp else 0
                c = prev[i - bpp] if i >= bpp else 0
                bb = prev[i]
                pp = a + bb - c
                pa, pb, pc = abs(pp - a), abs(pp - bb), abs(pp - c)
                pr = a if (pa <= pb and pa <= pc) else (bb if pb <= pc else c)
                row[i] = (row[i] + pr) & 0xFF
        out[y * stride:(y + 1) * stride] = row
        prev = row
    img = []
    for y in range(h):
        line = []
        for x in range(w):
            o = y * stride + x * channels
            if ct == 6:
                line.append((out[o], out[o+1], out[o+2], out[o+3]))
            elif ct == 2:
                line.append((out[o], out[o+1], out[o+2], 255))
            elif ct == 3:
                k = out[o]
                a = trns[k] if trns and k < len(trns) else 255
                line.append((plte[k*3], plte[k*3+1], plte[k*3+2], a))
            else:
                v = out[o]; line.append((v, v, v, 255))
        img.append(line)
    return w, h, img

def write_png(path, w, h, rgba):
    raw = b''.join(b'\x00' + bytes(rgba[y*w*4:(y+1)*w*4]) for y in range(h))
    def chunk(t, payload):
        c = struct.pack('>I', len(payload)) + t + payload
        return c + struct.pack('>I', zlib.crc32(t + payload) & 0xFFFFFFFF)
    png = b'\x89PNG\r\n\x1a\n'
    png += chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0))
    png += chunk(b'IDAT', zlib.compress(raw, 9))
    png += chunk(b'IEND', b'')
    open(path, 'wb').write(png)

# ---- frame segmentation ----
def segment(img, w, h):
    # background = most common border color
    border = collections.Counter()
    for x in range(w):
        border[img[0][x]] += 1
        border[img[h-1][x]] += 1
    for y in range(h):
        border[img[y][0]] += 1
        border[img[y][w-1]] += 1
    bg = border.most_common(1)[0][0]
    def is_fg(c):
        if c[3] == 0:
            return False
        return not (abs(c[0]-bg[0]) + abs(c[1]-bg[1]) + abs(c[2]-bg[2]) <= 12)
    seen = [[False]*w for _ in range(h)]
    boxes = []
    for y in range(h):
        for x in range(w):
            if seen[y][x] or not is_fg(img[y][x]):
                continue
            stack = [(x, y)]
            seen[y][x] = True
            minx = maxx = x
            miny = maxy = y
            n = 0
            while stack:
                cx, cy = stack.pop()
                n += 1
                minx = min(minx, cx); maxx = max(maxx, cx)
                miny = min(miny, cy); maxy = max(maxy, cy)
                for dx in (-1, 0, 1):
                    for dy in (-1, 0, 1):
                        nx, ny = cx+dx, cy+dy
                        if nx < 0 or nx >= w or ny < 0 or ny >= h or seen[ny][nx]:
                            continue
                        if not is_fg(img[ny][nx]):
                            continue
                        seen[ny][nx] = True
                        stack.append((nx, ny))
            if n >= 6:
                boxes.append([minx, miny, maxx, maxy, n])
    # merge overlapping boxes (frames touching each other)
    merged = True
    while merged:
        merged = False
        for i in range(len(boxes)):
            for j in range(i+1, len(boxes)):
                a, b = boxes[i], boxes[j]
                if a[0] <= b[2]+1 and b[0] <= a[2]+1 and a[1] <= b[3]+1 and b[1] <= a[3]+1:
                    boxes[i] = [min(a[0], b[0]), min(a[1], b[1]), max(a[2], b[2]), max(a[3], b[3]), a[4]+b[4]]
                    boxes.pop(j)
                    merged = True
                    break
            if merged:
                break
    boxes.sort(key=lambda b: (b[1] // 8, b[0]))
    return bg, boxes

NAMES = ['Erik', 'Baleog', 'Olaf', 'Fang', 'Scorch']
SRC = r'C:\Users\dias\Downloads\SNES - The Lost Vikings 2 - Playable Characters - %s.png'
OUT = r'C:\Users\dias\AppData\Local\Temp\lvnx-title\lv2_sheets'
os.makedirs(OUT, exist_ok=True)

for name in NAMES:
    p = SRC % name
    if not os.path.exists(p):
        print('missing', p)
        continue
    w, h, img = read_png(p)
    bg, boxes = segment(img, w, h)
    print('%-7s %4dx%-4d bg=%s frames=%d' % (name, w, h, bg, len(boxes)))
    # contact sheet of the frames, 1:1, in a grid
    cell_w = max(b[2]-b[0]+1 for b in boxes) + 4
    cell_h = max(b[3]-b[1]+1 for b in boxes) + 4
    cols = max(1, min(16, 1200 // cell_w))
    rows = (len(boxes) + cols - 1) // cols
    W, H = cols * cell_w, rows * cell_h
    sheet = bytearray(W * H * 4)
    for k, b in enumerate(boxes):
        ox, oy = (k % cols) * cell_w, (k // cols) * cell_h
        for y in range(b[1], b[3] + 1):
            for x in range(b[0], b[2] + 1):
                c = img[y][x]
                dx, dy = ox + (x - b[0]), oy + (y - b[1])
                o = (dy * W + dx) * 4
                sheet[o:o+4] = bytes(c)
    write_png(os.path.join(OUT, name + '_frames.png'), W, H, sheet)
    with open(os.path.join(OUT, name + '_boxes.txt'), 'w') as f:
        for b in boxes:
            f.write('%d %d %d %d\n' % (b[0], b[1], b[2], b[3]))
print('done ->', OUT)
