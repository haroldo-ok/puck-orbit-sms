#!/usr/bin/env python3
"""Asset generator for PUCK ORBIT (original SMS air-hockey game).
Draws everything procedurally and writes src/gfx.c + src/gfx.h."""
import random, math, os, sys
random.seed(7)
OUT = sys.argv[1] if len(sys.argv) > 1 else "src"

def RGB(r, g, b): return r | (g << 2) | (b << 4)

# ---------------- palettes ----------------
BG_PAL = [RGB(0,0,0), RGB(0,0,1), RGB(1,1,2), RGB(3,3,3),   # 0 space,1 dust,2 dim star,3 bright star
          RGB(0,1,1), RGB(0,2,2), RGB(3,0,2), RGB(1,3,3),   # 4 table,5 crease,6 magenta line,7 rail hi
          RGB(0,1,2), RGB(0,0,1), RGB(3,3,3), RGB(3,3,0),   # 8 rail lo,9 slot,10 white,11 yellow
          RGB(2,2,2), RGB(1,1,1), RGB(3,2,0), RGB(0,3,0)]   # 12 robot,13 robot dark,14 accent,15 eye
SPR_PAL = [RGB(0,0,0), RGB(0,0,0), RGB(3,3,0), RGB(3,1,0),  # 1 outline,2 puck top,3 puck side
           RGB(3,0,0), RGB(1,0,0), RGB(3,2,2), RGB(0,1,3),  # 4 red,5 dark red,6 red hi,7 blue
           RGB(0,0,1), RGB(2,3,3), RGB(3,3,3), RGB(1,1,1),  # 8 dark blue,9 blue hi,10 white
           RGB(2,2,2), RGB(0,0,0), RGB(0,0,0), RGB(0,0,0)]
# per-opponent accent (14) and eye (15)
OPP_ACCENT = [(RGB(3,3,0), RGB(0,3,1)), (RGB(3,1,3), RGB(0,3,3)), (RGB(3,0,0), RGB(3,3,0))]

# ---------------- perspective ----------------
D = 1536.0; F = 112.0 * D; A = 344064.0; YINF = -40.0
def W(z): return F / (z + D)
def Y(z): return YINF + A / (z + D)
def Zof(y): return A / (y - YINF) - D
def disp(z):  # stereo half-disparity in px: +3 near (in front), -2 far (behind)
    return 3.0 - 5.0 * z / 2048.0

# ---------------- tiles ----------------
def enc_tile(px):  # px: 8 rows x 8 cols palette indices
    out = []
    for r in range(8):
        for p in range(4):
            b = 0
            for c in range(8):
                if (px[r][c] >> p) & 1: b |= 0x80 >> c
            out.append(b)
    return tuple(out)

def cut(img, tx, ty):
    return [img[ty*8+r][tx*8:tx*8+8] for r in range(8)]

class TileSet:
    def __init__(self, base, flips=True):
        self.base = base; self.tiles = []; self.index = {}; self.flips = flips
    def add(self, px):
        variants = [(px, 0)]
        if self.flips:
            fx = [row[::-1] for row in px]; fy = px[::-1]; fxy = [row[::-1] for row in fy]
            variants += [(fx, 0x200), (fy, 0x400), (fxy, 0x600)]
        for v, fl in variants:
            k = enc_tile(v)
            if k in self.index: return (self.index[k] + self.base) | fl
        k = enc_tile(px); self.index[k] = len(self.tiles); self.tiles.append(k)
        return (self.index[k] + self.base)

# ---------------- font (5x7) ----------------
FONT = {
 'A':["01110","10001","10001","11111","10001","10001","10001"],
 'B':["11110","10001","10001","11110","10001","10001","11110"],
 'C':["01111","10000","10000","10000","10000","10000","01111"],
 'D':["11110","10001","10001","10001","10001","10001","11110"],
 'E':["11111","10000","10000","11110","10000","10000","11111"],
 'F':["11111","10000","10000","11110","10000","10000","10000"],
 'G':["01111","10000","10000","10011","10001","10001","01111"],
 'H':["10001","10001","10001","11111","10001","10001","10001"],
 'I':["11111","00100","00100","00100","00100","00100","11111"],
 'J':["00111","00010","00010","00010","00010","10010","01100"],
 'K':["10001","10010","10100","11000","10100","10010","10001"],
 'L':["10000","10000","10000","10000","10000","10000","11111"],
 'M':["10001","11011","10101","10101","10001","10001","10001"],
 'N':["10001","11001","10101","10011","10001","10001","10001"],
 'O':["01110","10001","10001","10001","10001","10001","01110"],
 'P':["11110","10001","10001","11110","10000","10000","10000"],
 'Q':["01110","10001","10001","10001","10101","10010","01101"],
 'R':["11110","10001","10001","11110","10100","10010","10001"],
 'S':["01111","10000","10000","01110","00001","00001","11110"],
 'T':["11111","00100","00100","00100","00100","00100","00100"],
 'U':["10001","10001","10001","10001","10001","10001","01110"],
 'V':["10001","10001","10001","10001","10001","01010","00100"],
 'W':["10001","10001","10001","10101","10101","10101","01010"],
 'X':["10001","10001","01010","00100","01010","10001","10001"],
 'Y':["10001","10001","01010","00100","00100","00100","00100"],
 'Z':["11111","00001","00010","00100","01000","10000","11111"],
 '0':["01110","10011","10101","10101","10101","11001","01110"],
 '1':["00100","01100","00100","00100","00100","00100","01110"],
 '2':["01110","10001","00001","00110","01000","10000","11111"],
 '3':["11110","00001","00001","01110","00001","00001","11110"],
 '4':["00010","00110","01010","10010","11111","00010","00010"],
 '5':["11111","10000","11110","00001","00001","10001","01110"],
 '6':["00110","01000","10000","11110","10001","10001","01110"],
 '7':["11111","00001","00010","00100","01000","01000","01000"],
 '8':["01110","10001","10001","01110","10001","10001","01110"],
 '9':["01110","10001","10001","01111","00001","00010","01100"],
 '!':["00100","00100","00100","00100","00100","00000","00100"],
 '.':["00000","00000","00000","00000","00000","00000","00100"],
 ',':["00000","00000","00000","00000","00000","00100","01000"],
 "'":["00100","00100","01000","00000","00000","00000","00000"],
 '-':["00000","00000","00000","01110","00000","00000","00000"],
 ':':["00000","00100","00000","00000","00000","00100","00000"],
 '?':["01110","10001","00001","00110","00100","00000","00100"],
 '>':["01000","00100","00010","00001","00010","00100","01000"],
 '<':["00010","00100","01000","10000","01000","00100","00010"],
 '/':["00001","00010","00010","00100","01000","01000","10000"],
 '(':["00010","00100","01000","01000","01000","00100","00010"],
 ')':["01000","00100","00010","00010","00010","00100","01000"],
 '=':["00000","00000","11111","00000","11111","00000","00000"],
}

def font_tiles():
    tiles = []
    for ch in range(32, 96):
        g = FONT.get(chr(ch))
        px = [[0]*8 for _ in range(8)]
        if g:
            for r in range(7):
                for c in range(5):
                    if g[r][c] == '1':
                        px[r][c+1] = 10
                        if px[r+1][c+2] == 0: px[r+1][c+2] = 1   # drop shadow
            for r in range(7):
                for c in range(5):
                    if g[r][c] == '1': px[r][c+1] = 10
        tiles.append(enc_tile(px))
    return tiles

# ---------------- star tiles ----------------
def star_tile(kind):
    px = [[0]*8 for _ in range(8)]
    x, y = random.randrange(1, 7), random.randrange(1, 7)
    if kind == 0: px[y][x] = 2
    elif kind == 1: px[y][x] = 3
    elif kind == 2:
        px[y][x] = 3
        for dx, dy in ((1,0),(-1,0),(0,1),(0,-1)): px[y+dy][x+dx] = 2
    else:
        px[y][x] = 2; px[(y+3) % 8][(x+4) % 8] = 3
    return px
STARS = [star_tile(k % 4) for k in range(6)]

# ---------------- play-field background ----------------
def table_image(with_table=True):
    img = [[0]*256 for _ in range(192)]
    if not with_table: return img
    wf = W(2048); rwf = 6 * wf / 112
    for y in range(48, 192):
        for x in range(256):
            dx = x + 0.5 - 128
            c = 0
            if 56 <= y < 184:
                z = Zof(y + 0.5); wy = W(z); rw = 6 * wy / 112
                if abs(dx) < wy:
                    X = dx * 1024 / wy
                    c = 4
                    if abs(z - 1024) < 18: c = 6
                    r = math.hypot(X, z - 1024)
                    if abs(r - 300) < 16: c = 6
                    if abs(math.hypot(X, z) - 400) < 14: c = 5
                    if abs(math.hypot(X, 2048 - z) - 400) < 14: c = 5
                elif abs(dx) < wy + rw:
                    c = 7 if abs(dx) < wy + rw * 0.5 else 8
            elif 51 <= y < 56:
                if abs(dx) < wf + rwf:
                    c = 7 if y >= 53 else 8
                    if abs(dx) < 330 * wf / 1024: c = 9 if y >= 53 else 8
            elif 184 <= y < 191:
                if abs(dx) < 112 + 6:
                    c = 7 if y < 187 else 8
                    if abs(dx) < 330 * 112 / 1024: c = 9 if y < 188 else 8
            img[y][x] = c
    return img

def build_screen(img, ts, star_mask):
    """returns 32x24 map; places stars on empty cells allowed by star_mask(tx,ty)"""
    m = []
    for ty in range(24):
        for tx in range(32):
            px = cut(img, tx, ty)
            if all(v == 0 for row in px for v in row) and star_mask(tx, ty) and random.random() < 0.16:
                px = random.choice(STARS)
            m.append(ts.add(px))
    return m

# ---------------- portraits ----------------
def canvas(w, h): return [[0]*w for _ in range(h)]
def ell(img, cx, cy, rx, ry, col, fill=True, th=1.0):
    for y in range(len(img)):
        for x in range(len(img[0])):
            d = ((x + .5 - cx) / rx) ** 2 + ((y + .5 - cy) / ry) ** 2
            if fill and d <= 1: img[y][x] = col
            elif not fill and 1 - th * 2 / max(rx, ry) < d <= 1: img[y][x] = col
def rect(img, x0, y0, x1, y1, col):
    for y in range(max(0,y0), min(len(img),y1)):
        for x in range(max(0,x0), min(len(img[0]),x1)): img[y][x] = col
def pset(img, x, y, c):
    if 0 <= y < len(img) and 0 <= x < len(img[0]): img[y][x] = c

def eyes(img, cx, cy, sep, expr, style):
    for s in (-1, 1):
        ex = cx + s * sep
        if expr == 0:
            if style == 'round': ell(img, ex, cy, 3, 3, 15); pset(img, int(ex)-1, cy-2, 10)
            elif style == 'slit': rect(img, int(ex)-3, cy-1, int(ex)+3, cy+1, 15)
            else: rect(img, int(ex)-2, cy-2, int(ex)+2, cy+2, 15); pset(img, int(ex)-2, cy-2, 10)
        elif expr == 1:   # happy: arcs
            for i in range(-3, 4):
                pset(img, int(ex)+i, cy - 1 + abs(i)//2 * -1 + 1, 15)
                pset(img, int(ex)+i, cy - abs(i)//2, 15)
        else:             # sad: low lids + angled brow
            rect(img, int(ex)-3, cy+1, int(ex)+3, cy+3, 15)
            for i in range(-3, 4):
                pset(img, int(ex)+i, cy - 3 + (i*s)//2, 13 if style!='box' else 14)

def portrait(idx, expr):
    p = canvas(48, 40)
    if idx == 0:   # DOZER: dome cleaning bot with visor and brush whiskers
        rect(p, 6, 30, 42, 40, 13); rect(p, 8, 31, 40, 39, 12)
        for x in range(10, 39, 4): rect(p, x, 33, x+2, 37, 14)
        ell(p, 24, 22, 17, 14, 12); ell(p, 24, 22, 17, 14, 13, fill=False)
        rect(p, 10, 15, 38, 26, 1); rect(p, 11, 16, 37, 25, 13)
        eyes(p, 24, 20, 6, expr, 'round')
        rect(p, 23, 2, 25, 9, 13); ell(p, 24, 3, 3, 3, 14)
        if expr == 1: rect(p, 20, 27, 28, 29, 10)
        elif expr == 2: rect(p, 21, 28, 27, 29, 13)
        else: rect(p, 19, 28, 29, 29, 10)
    elif idx == 1:  # VEGA: sleek oval android with fins
        rect(p, 14, 32, 34, 40, 13); ell(p, 24, 40, 18, 6, 12)
        for s in (-1, 1):
            for i in range(10):
                rect(p, 24 + s*(14+i//2) - (1 if s>0 else 0), 8+i, 24 + s*(14+i//2) + (1 if s<0 else 0) + (0 if s<0 else 1), 9+i, 14)
        ell(p, 24, 19, 13, 16, 12); ell(p, 24, 19, 13, 16, 10, fill=False)
        rect(p, 13, 14, 35, 23, 1)
        eyes(p, 24, 18, 5, expr, 'slit')
        rect(p, 17, 5, 31, 7, 14)
        if expr == 1: ell(p, 24, 28, 4, 2, 1)
        elif expr == 2: rect(p, 21, 29, 27, 30, 1)
        else: rect(p, 20, 28, 28, 29, 1)
    else:           # MAGNAX: boxy brute with a magnet on its head
        rect(p, 2, 30, 46, 40, 13); rect(p, 4, 31, 44, 40, 12)
        rect(p, 8, 12, 40, 34, 13); rect(p, 9, 13, 39, 33, 12)
        rect(p, 12, 26, 36, 32, 13)
        for x in range(14, 35, 4): rect(p, x, 27, x+2, 31, 10)
        eyes(p, 24, 19, 7, expr, 'box')
        if expr == 0:
            for s in (-1, 1):
                for i in range(6): pset(p, 24 + s*(4+i), 14 + i//2, 1)
        # magnet
        rect(p, 14, 2, 20, 12, 14); rect(p, 28, 2, 34, 12, 14); rect(p, 14, 2, 34, 6, 14)
        rect(p, 14, 9, 20, 12, 10); rect(p, 28, 9, 34, 12, 10)
    return p

# ---------------- logo ----------------
def logo_image(text):
    w = len(text) * 16; img = canvas(w + 8, 24)
    for i, ch in enumerate(text):
        g = FONT.get(ch)
        if not g: continue
        for r in range(7):
            for c in range(5):
                if g[r][c] == '1':
                    for yy in range(3):
                        for xx in range(3):
                            img[2 + r*3 + yy][4 + i*16 + c*3 + xx] = 11 if r < 2 else (3 if r < 4 else (7 if r < 6 else 6))
    # outline
    out = [row[:] for row in img]
    for y in range(len(img)):
        for x in range(len(img[0])):
            if img[y][x] == 0:
                for dx, dy in ((1,0),(-1,0),(0,1),(0,-1),(1,1)):
                    yy, xx = y+dy, x+dx
                    if 0 <= yy < len(img) and 0 <= xx < len(img[0]) and img[yy][xx] not in (0,):
                        out[y][x] = 1; break
    return out

# ---------------- sprites ----------------
def spr_canvas(w, h): return [[0]*w for _ in range(h)]
def draw_puck(r):
    w, h = 16, 8; img = spr_canvas(w, h)
    ry = max(1.5, r * 0.45); th = max(1, round(r * 0.35))
    cx, cy = 8, 3.5
    for y in range(h):
        for x in range(w):
            dx = (x + .5 - cx) / r
            for t in range(th + 1):
                dy = (y + .5 - (cy + t - th/2 + 0.5)) / ry
                if dx*dx + dy*dy <= 1:
                    img[y][x] = 3 if t > 0 else 2
    # top face drawn last
    for y in range(h):
        for x in range(w):
            dx = (x + .5 - cx) / r; dy = (y + .5 - (cy - th/2 + 0.5)) / ry
            if dx*dx + dy*dy <= 1: img[y][x] = 2
            elif dx*dx + dy*dy <= 1.5 and img[y][x] == 0 and r > 4: pass
    return img, cx, cy

def draw_mallet(R, cols):
    base, dark, hi = cols
    ry = R * 0.45; knob_r = R * 0.45; knob_h = R * 0.8
    w = 24; h = int(math.ceil(ry * 2 + knob_h + 4)); h = (h + 7) // 8 * 8
    img = spr_canvas(w, h)
    cx = 12; cy = h - ry - 2   # contact centre
    def e(cx_, cy_, rx, ry_, col):
        for y in range(h):
            for x in range(w):
                if ((x+.5-cx_)/rx)**2 + ((y+.5-cy_)/ry_)**2 <= 1: img[y][x] = col
    e(cx, cy + 1, R, ry, 1)          # outline/shadow
    e(cx, cy, R, ry, dark)           # rim
    e(cx, cy - 1, R - 1, ry - 0.7, base)
    e(cx, cy - 1.5, R * 0.55, ry * 0.55, dark)   # dish
    # knob cylinder
    for y in range(h):
        for x in range(w):
            if abs(x + .5 - cx) <= knob_r and cy - 1.5 - knob_h <= y + .5 <= cy - 1.5:
                img[y][x] = base if x + .5 - cx < knob_r * 0.3 else dark
    e(cx, cy - 1.5 - knob_h, knob_r, knob_r * 0.5, hi)
    return img, cx, cy

class SprSet:
    def __init__(self): self.tiles = []; self.index = {}
    def add(self, px):
        k = enc_tile(px)
        if k not in self.index: self.index[k] = len(self.tiles); self.tiles.append(k)
        return self.index[k]
def spr_parts(sset, img, ax, ay):
    h, w = len(img), len(img[0]); parts = []
    for ty in range(h // 8):
        for tx in range(w // 8):
            px = cut(img, tx, ty)
            if all(v == 0 for row in px for v in row): continue
            parts.append((tx*8 - int(round(ax)), ty*8 - int(round(ay)), sset.add(px)))
    return parts

def main():
    os.makedirs(OUT, exist_ok=True)
    # ---- play screen ----
    ts = TileSet(0)
    blank = ts.add([[0]*8 for _ in range(8)]); assert blank == 0
    timg = table_image()
    def mask_play(tx, ty): return ty >= 2 and not (12 <= tx <= 19 and 2 <= ty <= 6) and 0 < tx < 31
    play_map = build_screen(timg, ts, mask_play)
    def mask_title(tx, ty): return 0 < tx < 31
    random.seed(11)
    title_map = build_screen(table_image(False), ts, mask_title)
    n_bg = len(ts.tiles)
    SLOT_BASE = n_bg
    # ---- portraits: per opponent, tiles shared across 3 expressions ----
    portraits = []
    max_slot = 0
    for o in range(3):
        pts = TileSet(SLOT_BASE, flips=False)
        maps = []
        for e in range(3):
            img = portrait(o, e); mp = []
            for ty in range(5):
                for tx in range(6): mp.append(pts.add(cut(img, tx, ty)))
            maps.append(mp)
        portraits.append((pts.tiles, maps)); max_slot = max(max_slot, len(pts.tiles))
    # ---- logo ----
    limg = logo_image("PUCK ORBIT")
    lw = len(limg[0]) // 8
    lts = TileSet(SLOT_BASE, flips=False)
    logo_map = [lts.add(cut(limg, tx, ty)) for ty in range(3) for tx in range(lw)]
    max_slot = max(max_slot, len(lts.tiles))
    FONT_BASE = SLOT_BASE + max_slot
    assert FONT_BASE + 64 <= 256, (n_bg, max_slot)
    print(f"bg tiles {n_bg}, slot {max_slot}, font at {FONT_BASE}", file=sys.stderr)

    # ---- sprites ----
    ss = SprSet(); ss.add([[0]*8 for _ in range(8)])
    pucks = []
    PUCK_R = [3, 4, 5, 6, 7]
    for r in PUCK_R:
        img, ax, ay = draw_puck(r); pucks.append(spr_parts(ss, img, ax, ay))
    MAL_R = [5, 6, 7, 8, 9, 10, 11, 12]
    red = (4, 5, 6); blue = (7, 8, 9)
    mal_p = []; mal_o = []
    for R in MAL_R:
        img, ax, ay = draw_mallet(R, red); mal_p.append(spr_parts(ss, img, ax, ay))
        img, ax, ay = draw_mallet(R, blue); mal_o.append(spr_parts(ss, img, ax, ay))
    assert len(ss.tiles) <= 192, len(ss.tiles)
    print(f"sprite tiles {len(ss.tiles)}", file=sys.stderr)

    # ---- LUTs over zi = z>>4, 0..128 ----
    ylut = []; wlut = []; dlut = []; pcls = []; mcls = []
    for zi in range(129):
        z = zi * 16
        ylut.append(int(round(Y(z)))); wlut.append(int(round(W(z))))
        dlut.append(int(round(disp(z))))
        rp = 64 * W(z) / 1024; rm = 120 * W(z) / 1024
        pcls.append(min(range(len(PUCK_R)), key=lambda i: abs(PUCK_R[i] - rp)))
        mcls.append(min(range(len(MAL_R)), key=lambda i: abs(MAL_R[i] - rm)))
    # band disparity (24-line bands), band 0 = HUD+stars (far)
    band = []
    for b in range(9):
        yc = b * 24 + 12
        if b == 0: band.append(-3)
        elif yc < 56: band.append(int(round(disp(2048))) - 1)
        elif yc >= 184: band.append(int(round(disp(0))))
        else: band.append(int(round(disp(Zof(yc)))))
    print("bands", band, file=sys.stderr)

    # ---- write C ----
    def arr(name, data, ctype="unsigned char", per=16, fmt="0x%02X"):
        s = f"const {ctype} {name}[{len(data)}] = {{\n"
        for i in range(0, len(data), per):
            s += "  " + ",".join(fmt % v for v in data[i:i+per]) + ",\n"
        return s + "};\n"
    flat = lambda tiles: [b for t in tiles for b in t]
    def parts_blob(name, lst):
        offs = []; blob = []
        for parts in lst:
            offs.append(len(blob)); blob.append(len(parts))
            for dx, dy, t in parts: blob += [dx & 0xFF, dy & 0xFF, t]
        return arr(name + "_data", blob, "signed char", fmt="%d".replace("%d", "%d")) .replace("const signed char", "const unsigned char") + \
               arr(name + "_ofs", offs, "unsigned int", fmt="%d")
    c = ['#include "gfx.h"\n']
    c.append(arr("bg_pal", BG_PAL)); c.append(arr("spr_pal", SPR_PAL))
    c.append(arr("opp_pal", [v for p in OPP_ACCENT for v in p]))
    c.append(arr("bg_tiles", flat(ts.tiles)))
    c.append(arr("play_map", play_map, "unsigned int", fmt="0x%04X"))
    c.append(arr("title_map", title_map, "unsigned int", fmt="0x%04X"))
    c.append(arr("font_tiles", flat(font_tiles())))
    for o, (tl, maps) in enumerate(portraits):
        c.append(arr(f"por{o}_tiles", flat(tl)))
        c.append(arr(f"por{o}_map", [v for m in maps for v in m], "unsigned int", fmt="0x%04X"))
    c.append("const unsigned char * const por_tiles[3] = {por0_tiles, por1_tiles, por2_tiles};\n")
    c.append("const unsigned int por_tiles_size[3] = {%s};\n" % ",".join(str(len(p[0])*32) for p in portraits))
    c.append("const unsigned int * const por_map[3] = {por0_map, por1_map, por2_map};\n")
    c.append(arr("logo_tiles", flat(lts.tiles)))
    c.append(arr("logo_map", logo_map, "unsigned int", fmt="0x%04X"))
    c.append(arr("spr_tiles", flat(ss.tiles)))
    c.append(parts_blob("spr_puck", pucks))
    c.append(parts_blob("spr_malp", mal_p))
    c.append(parts_blob("spr_malo", mal_o))
    c.append(arr("ylut", ylut)); c.append(arr("wlut", wlut))
    c.append(arr("dlut", dlut, "signed char", fmt="%d"))
    c.append(arr("pcls", pcls)); c.append(arr("mcls", mcls))
    c.append(arr("band_d", band, "signed char", fmt="%d"))
    notes = [min(1023, int(round(3579545 / (32 * 440 * 2 ** ((m - 69) / 12))))) for m in range(36, 97)]
    c.append(arr("note_tab", notes, "unsigned int", fmt="%d"))
    open(os.path.join(OUT, "gfx.c"), "w").write("".join(c))
    h = f"""#ifndef GFX_H
#define GFX_H
#define SLOT_BASE {SLOT_BASE}
#define FONT_BASE {FONT_BASE}
#define LOGO_W {lw}
#define BG_TILES_SIZE {len(ts.tiles)*32}
#define LOGO_TILES_SIZE {len(lts.tiles)*32}
#define SPR_TILES_SIZE {len(ss.tiles)*32}
extern const unsigned char bg_pal[16], spr_pal[16], opp_pal[6];
extern const unsigned char bg_tiles[], font_tiles[], logo_tiles[], spr_tiles[];
extern const unsigned int play_map[768], title_map[768], logo_map[];
extern const unsigned char * const por_tiles[3];
extern const unsigned int por_tiles_size[3];
extern const unsigned int * const por_map[3];
extern const unsigned char spr_puck_data[], spr_malp_data[], spr_malo_data[];
extern const unsigned int spr_puck_ofs[], spr_malp_ofs[], spr_malo_ofs[];
extern const unsigned char ylut[129], wlut[129], pcls[129], mcls[129];
extern const signed char dlut[129], band_d[9];
extern const unsigned int note_tab[61];
#endif
"""
    open(os.path.join(OUT, "gfx.h"), "w").write(h)
    # preview PNGs for eyeballing
    try:
        from PIL import Image
        def topng(img, pal, fn, scale=2):
            im = Image.new("RGB", (len(img[0]), len(img)))
            im.putdata([tuple(((pal[v] >> s) & 3) * 85 for s in (0,2,4)) for row in img for v in row])
            im.resize((im.width*scale, im.height*scale), Image.NEAREST).save(fn)
        os.makedirs("preview", exist_ok=True)
        pal = BG_PAL[:]; pal[14], pal[15] = OPP_ACCENT[0]
        topng(timg, pal, "preview/table.png")
        for o in range(3):
            pal = BG_PAL[:]; pal[14], pal[15] = OPP_ACCENT[o]
            row = [sum((portrait(o, e)[y] + [0]*4 for e in range(3)), []) for y in range(40)]
            topng(row, pal, f"preview/por{o}.png", 4)
        topng(limg, BG_PAL, "preview/logo.png", 3)
        imgs = [draw_mallet(R, red)[0] for R in MAL_R]
        hh = max(len(i) for i in imgs)
        row = [sum(((i[y] if y < len(i) else [0]*24) + [0]*2 for i in imgs), []) for y in range(hh)]
        topng(row, SPR_PAL[:1] + [RGB(0,0,0)] + SPR_PAL[2:], "preview/mallets.png", 4)
    except ImportError:
        pass

main()
