#!/usr/bin/env python3
"""Generate puck_home/yofu_art.h and preview PNGs for the Yofu face flow.
Original Yofu art from /workspace/yofu-puck-face (approved). 8-bit masks + one
true-colour bow. SVG coords are 400x400 with a 360 face at (200,200); puck
coords = SVG - 20.
"""
import io, math, os, struct, subprocess, sys
from PIL import Image, ImageDraw, ImageFont, ImageFilter

# Prefer cairosvg (accurate strokes/gradients); ImageMagick SVG is unreliable.
def _cairosvg():
    for d in ("/tmp/svgvenv/bin",):
        c = os.path.join(d, "python")
        if os.path.exists(c):
            return c
    return None

def rasterize_svg(svg_text, out_png):
    os.makedirs(os.path.dirname(out_png) or ".", exist_ok=True)
    in_svg = out_png + ".svg" if not out_png.endswith(".svg") else out_png
    if not out_png.endswith(".png"):
        pass
    tmp_svg = out_png.rsplit(".", 1)[0] + "_.svg"
    with open(tmp_svg, "w") as f:
        f.write(svg_text)
    py = _cairosvg()
    if py:
        subprocess.check_call([py, "-c",
            "import cairosvg,sys; cairosvg.svg2png(url=sys.argv[1], write_to=sys.argv[2], output_width=None)",
            tmp_svg, out_png])
    else:
        subprocess.check_call(["convert", "-background", "none", tmp_svg, out_png])
    return Image.open(out_png).convert("RGBA")

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, ".."))
YOFU = "/workspace/yofu-puck-face"
PREV = "/workspace/puck-preview"
FONT_B = os.path.join(YOFU, "fw/tools/fonts/Baloo2-ExtraBold.ttf")
FONT_N = os.path.join(YOFU, "fw/tools/fonts/Nunito-Bold.ttf")
FONT_NS = os.path.join(YOFU, "fw/tools/fonts/Nunito-SemiBold.ttf")

IVORY  = (0xF7, 0xF2, 0xFB, 255)
INK    = (0x16, 0x10, 0x1F, 255)
PINK   = (0xFF, 0xB0, 0xC8, 255)
MAG    = (0xFF, 0x3D, 0x9A, 255)
VIO    = (0x9B, 0x4D, 0xFF, 255)
ORCHID = (0xD0, 0x8C, 0xFF, 255)
WHITE  = (255, 255, 255, 255)
SHIFT  = 20  # svg -> puck

def S(x, y=None):
    """SVG 400-space to puck 360-space."""
    if y is None:
        return x - SHIFT if isinstance(x, (int, float)) else x
    return (x - SHIFT, y - SHIFT)

def font(path, size):
    return ImageFont.truetype(path, size)

def new360(fill=(0, 0, 0, 0)):
    return Image.new("RGBA", (360, 360), fill)

def tight(im, pad=1):
    a = im.getchannel("A") if im.mode == "RGBA" else im
    bb = a.getbbox()
    if not bb:
        return im, 0, 0
    x0, y0, x1, y1 = bb
    x0, y0 = max(0, x0 - pad), max(0, y0 - pad)
    x1, y1 = min(im.width, x1 + pad), min(im.height, y1 + pad)
    return im.crop((x0, y0, x1, y1)), x0, y0

def to_mask(im):
    """RGBA or L -> L alpha."""
    if im.mode == "L":
        return im
    if im.mode == "RGBA":
        return im.getchannel("A")
    return im.convert("L")

def render_text(text, fnt, fill=INK):
    # oversized canvas then crop
    im = Image.new("RGBA", (800, 200), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.text((20, 20), text, font=fnt, fill=fill)
    return tight(im, pad=2)

def w_mouth(d, x, y, q=10, rise=14, width=20, stroke=5, color=INK[:3]):
    """Two quadratic curves: M x,y q q,rise width,0 q q,rise width,0"""
    # discretize
    def quad(p0, c, p1, n=20):
        pts = []
        for i in range(n + 1):
            t = i / n
            u = 1 - t
            pts.append((
                u*u*p0[0] + 2*u*t*c[0] + t*t*p1[0],
                u*u*p0[1] + 2*u*t*c[1] + t*t*p1[1],
            ))
        return pts
    p0 = (x, y)
    p1 = (x + width, y)
    p2 = (x + 2 * width, y)
    c1 = (x + q, y + rise)
    c2 = (x + width + q, y + rise)
    pts = quad(p0, c1, p1) + quad(p1, c2, p2)[1:]
    w = max(1, int(round(stroke)))
    # draw with discs for even odd widths
    r = stroke / 2.0
    for x, y in pts:
        d.ellipse((x-r, y-r, x+r, y+r), fill=color)

def eye(d, cx, cy, r, hx=-5, hy=-6, hr=None, spark=None):
    d.ellipse((cx-r, cy-r, cx+r, cy+r), fill=INK[:3])
    if hr is None:
        hr = max(3.4, r * 0.3)
    d.ellipse((cx+hx-hr, cy+hy-hr, cx+hx+hr, cy+hy+hr), fill=(255, 255, 255))
    if spark:
        sx, sy, sr = spark
        d.ellipse((cx+sx-sr, cy+sy-sr, cx+sx+sr, cy+sy+sr), fill=(255, 255, 255))

def blush(d, cx, cy, rx, ry):
    # soft via a temp image? draw solid, blur later on layer
    d.ellipse((cx-rx, cy-ry, cx+rx, cy+ry), fill=PINK[:3])

# ---------- official bow (truecolor) ----------
def make_bow():
    svg = """<svg xmlns="http://www.w3.org/2000/svg" width="140" height="120" viewBox="34 0 140 120">
 <defs>
 <linearGradient id="satin" x1="0" y1="0" x2="1" y2="1">
  <stop offset="0" stop-color="#FF7DBA"/><stop offset="0.45" stop-color="#FF3D9A"/><stop offset="1" stop-color="#D81B7A"/>
 </linearGradient>
 </defs>
  <g transform="translate(104 58) rotate(-16)">
   <path d="M-6 6 L-20 40 L-9 35 L-3 46 L4 10 Z" fill="#D81B7A"/>
   <path d="M6 6 L18 40 L7 36 L1 46 L-2 10 Z" fill="#FF3D9A"/>
   <path d="M0 0 C-22 -28 -52 -22 -48 0 C-52 22 -22 28 0 0 Z" fill="url(#satin)" stroke="#16101F" stroke-width="3.5" stroke-linejoin="round"/>
   <path d="M0 0 C22 -28 52 -22 48 0 C52 22 22 28 0 0 Z" fill="url(#satin)" stroke="#16101F" stroke-width="3.5" stroke-linejoin="round"/>
   <path d="M-12 -9 C-24 -18 -38 -16 -40 -6" fill="none" stroke="#FFD3E6" stroke-width="3.5" stroke-linecap="round" opacity="0.9"/>
   <path d="M12 -9 C24 -18 38 -16 40 -6" fill="none" stroke="#FFD3E6" stroke-width="3.5" stroke-linecap="round" opacity="0.9"/>
   <rect x="-9" y="-10" width="18" height="20" rx="8" fill="#FF3D9A" stroke="#16101F" stroke-width="3.5"/>
   <path d="M-4 -5 q3 -2 6 0" stroke="#FFD3E6" stroke-width="2.5" fill="none" stroke-linecap="round"/>
  </g>
</svg>"""
    im = rasterize_svg(svg, "/tmp/yofu_art/bow.png")
    # viewBox starts at svg x=34; puck x = svg-20 so image x 0 is puck x = 14
    # tight crop
    crop, ix, iy = tight(im, pad=1)
    # position on 360 canvas: image (0,0) is svg (34, 0) -> puck (14, -20)
    px, py = 14 + ix, -20 + iy
    return crop, px, py

def make_heart(scale=0.7, color=PINK):
    """Same path as the time screen: M0 8 C-14 -4 ... scaled."""
    w, h = int(40 * scale), int(36 * scale)
    im = Image.new("RGBA", (w * 6, h * 6), (0, 0, 0, 0))  # oversize
    # draw at SS
    SS = 4
    canv = Image.new("L", (80 * SS, 80 * SS), 0)
    d = ImageDraw.Draw(canv)
    # original path around (0,0) with y up? SVG y down. Path:
    # M0 8 C-14 -4 -12 -16 -4 -16 C0 -16 0 -12 0 -10 C0 -12 0 -16 4 -16 C12 -16 14 -4 0 8 Z
    def bez(p0, p1, p2, p3, n=24):
        pts = []
        for i in range(n + 1):
            t = i / n; u = 1 - t
            pts.append((
                u**3*p0[0] + 3*u*u*t*p1[0] + 3*u*t*t*p2[0] + t**3*p3[0],
                u**3*p0[1] + 3*u*u*t*p1[1] + 3*u*t*t*p2[1] + t**3*p3[1],
            ))
        return pts
    # use polygon of the outline
    # I'll rasterize via a tiny SVG for fidelity
    return None  # filled below

def make_heart_svg(scale, color_hex):
    # original width about 28, height 24
    pad = 8
    w = int(36 * scale) + pad * 2
    h = int(32 * scale) + pad * 2
    # path in a viewBox, translated so it fits
    svg = f'''<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="{-18*scale} {-18*scale} {36*scale} {32*scale}">
      <g transform="scale({scale})">
        <path d="M0 8 C-14 -4 -12 -16 -4 -16 C0 -16 0 -12 0 -10 C0 -12 0 -16 4 -16 C12 -16 14 -4 0 8 Z" fill="{color_hex}"/>
      </g>
    </svg>'''
    im = rasterize_svg(svg, f"/tmp/yofu_art/heart_{color_hex[1:]}.png")
    return tight(im, pad=1)

def make_mic_icon():
    """Mic + slash, official paths in a 120x140 svg, then we'll place at (200,160) in 400-space = (180,140) on puck."""
    # The group is at translate(200 160), so local coords, then shift to puck.
    svg = '''<svg xmlns="http://www.w3.org/2000/svg" width="160" height="180" viewBox="-80 -90 160 180">
      <g stroke="#16101F" stroke-width="7" stroke-linecap="round" fill="none">
        <rect x="-17" y="-48" width="34" height="62" rx="17" fill="#FFB0C8"/>
        <path d="M-32 -6 a32 32 0 0 0 64 0"/>
        <path d="M0 26 v14 M-16 40 h32"/>
        <path d="M-40 -52 L40 36" stroke="#FF3D9A" stroke-width="8"/>
      </g>
    </svg>'''
    im = rasterize_svg(svg, "/tmp/yofu_art/mic.png")
    crop, ix, iy = tight(im, pad=1)
    # image (0,0) is local (-80,-90) at the group origin (180,140) on puck
    # puck pos of tight crop = (180-80+ix, 140-90+iy)
    return crop, 180 - 80 + ix, 140 - 90 + iy

def make_consent_features():
    """Eyes, blush, mouth of the consent face (no bow, no text). 360 canvas, then crop."""
    im = new360()
    d = ImageDraw.Draw(im)
    # blush (draw on a layer and blur slightly)
    bl = new360()
    bd = ImageDraw.Draw(bl)
    blush(bd, 112-20, 168-20, 22, 12)
    blush(bd, 288-20, 168-20, 22, 12)
    bl = bl.filter(ImageFilter.GaussianBlur(0.6))
    im = Image.alpha_composite(im, bl)
    d = ImageDraw.Draw(im)
    # eyes r=16, highlights + spark
    eye(d, 150-20, 136-20, 16, hx=144.5-150, hy=129.5-136, hr=5, spark=(155-150, 142-136, 2.2))
    eye(d, 250-20, 136-20, 16, hx=244.5-250, hy=129.5-136, hr=5, spark=(255-250, 142-136, 2.2))
    w_mouth(d, 182-20, 158-20, q=9, rise=13, width=18, stroke=5)
    return tight(im, pad=2)

def make_classic_features():
    """Listening face, eyes 1.5x (Lili)."""
    im = new360()
    bl = new360()
    bd = ImageDraw.Draw(bl)
    blush(bd, 108-20, 232-20, 24, 13)
    blush(bd, 292-20, 232-20, 24, 13)
    bl = bl.filter(ImageFilter.GaussianBlur(0.6))
    im = Image.alpha_composite(im, bl)
    d = ImageDraw.Draw(im)
    scale = 1.5
    r = 15 * scale
    # highlight offset also scales
    eye(d, 138-20, 190-20, r, hx=(133-138)*scale, hy=(184-190)*scale, hr=4.5*scale)
    eye(d, 262-20, 190-20, r, hx=(257-262)*scale, hy=(184-190)*scale, hr=4.5*scale)
    w_mouth(d, 180-20, 228-20, q=10, rise=14, width=20, stroke=5)
    return tight(im, pad=2)

def make_time_face():
    """Small face at the top of the time screen."""
    im = new360()
    bl = new360()
    bd = ImageDraw.Draw(bl)
    blush(bd, 146-20, 134-20, 15, 8)
    blush(bd, 254-20, 134-20, 15, 8)
    bl = bl.filter(ImageFilter.GaussianBlur(0.5))
    im = Image.alpha_composite(im, bl)
    d = ImageDraw.Draw(im)
    eye(d, 172-20, 116-20, 10, hx=168.5-172, hy=112-116, hr=3.4)
    eye(d, 228-20, 116-20, 10, hx=224.5-228, hy=112-116, hr=3.4)
    w_mouth(d, 188-20, 128-20, q=6, rise=8, width=12, stroke=3.5)
    return tight(im, pad=2)

def make_dotted_ring():
    """Time screen dashed pink ring, r=158 in 400-space = 158 in puck after -20 center...
    Center stays 180,180 after shift; radius stays 158 (it was around 200,200 r=158,
    so it sits 22px inside the 180 face edge... wait: circle at (200,200) r=158
    after -20 is (180,180) r=158, i.e. 22px from the puck edge. Good."""
    im = new360()
    d = ImageDraw.Draw(im)
    # stroke 3, dash 2 12, cap round. Draw as many dots.
    cx, cy, r = 180, 180, 158
    # dasharray 2 12 means 2px mark, 12px gap, approx 2*pi*158/14 marks
    circ = 2 * math.pi * r
    period = 14
    n = int(circ / period)
    for i in range(n):
        a = i * period / r  # 2px mark is tiny; use small circles for round caps
        x = cx + r * math.cos(a)
        y = cy + r * math.sin(a)
        d.ellipse((x-1.6, y-1.6, x+1.6, y+1.6), fill=PINK[:3])
    return tight(im, pad=2)

# ---------- emit C ----------
def pack_alpha(im_l):
    return bytes(im_l.tobytes())

def pack_tca(im):
    """RGB565 little-endian + A8, LV_COLOR_16_SWAP=0, LV_COLOR_DEPTH=16."""
    im = im.convert("RGBA")
    pix = im.tobytes()
    out = bytearray()
    for i in range(0, len(pix), 4):
        r, g, b, a = pix[i:i+4]
        c = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)
        out += struct.pack("<HB", c, a)
    return bytes(out)

def c_array(name, data, wrap=32):
    nums = ",".join(str(b) for b in data)
    return f"static const uint8_t {name}[] = {{{nums}}};\n"

# collect assets: name -> dict(kind='alpha'|'tca', im=, x=, y=, color_hint=)
ASSETS = {}

def add_alpha(name, im_or_l, x, y):
    if im_or_l.mode == "RGBA":
        # use alpha, but if image has color we still only store alpha (tinted later)
        m = im_or_l.getchannel("A")
    else:
        m = im_or_l.convert("L")
    ASSETS[name] = dict(kind="alpha", im=m, x=int(x), y=int(y))

def add_tca(name, im, x, y):
    ASSETS[name] = dict(kind="tca", im=im.convert("RGBA"), x=int(x), y=int(y))

def add_text_mask(name, text, fnt, x_center, y_baseline):
    """Render black text, store as alpha, place so the text is centered at x_center
    and the baseline is y_baseline (Pillow)."""
    im = Image.new("RGBA", (900, 260), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.text((40, 40), text, font=fnt, fill=(255, 255, 255, 255))
    # use the font's anchor to compute placement
    bbox = d.textbbox((40, 40), text, font=fnt)
    crop, ix, iy = tight(im, pad=2)
    # the (40,40) top-left of text; baseline is 40 + ascent
    # easier: compute center of tight box relative to intended center
    # We'll position by visual center / specified top.
    # Use textbbox to find the ink box relative to (40,40)
    # x = x_center - (bbox width)/2, but with tight crop offsets
    # ink left at bbox[0], so to center: x_center - (bbox[0]+bbox[2])/2 + 40? 
    # position of crop on canvas: we want text visually centered at x_center.
    cx = (bbox[0] + bbox[2]) / 2
    # crop left is ix; the center in crop-space is cx - ix
    # we want that at x_center: px = x_center - (cx - ix)
    px = int(round(x_center - (cx - ix)))
    # For y, use the bbox top (iy related): we want the visual to sit with
    # the *baseline* at y_baseline. In Pillow, text at (40,40) has baseline at
    # 40 + ascent. ascent = font.getmetrics()[0]
    ascent, descent = fnt.getmetrics()
    baseline = 40 + ascent
    py = int(round(y_baseline - (baseline - iy)))
    add_alpha(name, crop, px, py)
    return crop, px, py

def write_header():
    outp = os.path.join(ROOT, "puck_home", "yofu_art.h")
    os.makedirs(os.path.join(ROOT, "mock", "yofu"), exist_ok=True)
    lines = [
        "// GENERATED by tools/gen_yofu_art.py. Original Yofu doodles. Do not edit by hand.\n",
        "#pragma once\n#include <lvgl.h>\n",
    ]
    for n, a in ASSETS.items():
        im, x, y = a["im"], a["x"], a["y"]
        w, h = im.size
        if a["kind"] == "alpha":
            im.save(os.path.join(ROOT, "mock", "yofu", n + ".png"))
            data = pack_alpha(im)
            cf = "LV_IMG_CF_ALPHA_8BIT"
            data_size = w * h
        else:
            im.save(os.path.join(ROOT, "mock", "yofu", n + ".png"))
            data = pack_tca(im)
            cf = "LV_IMG_CF_TRUE_COLOR_ALPHA"
            data_size = w * h * 3
        lines.append(f"#define YF_{n}_X {x}\n#define YF_{n}_Y {y}\n")
        lines.append(c_array(f"yf_{n}_map", data))
        lines.append(
            f"static const lv_img_dsc_t yf_{n} = {{ {{ {cf}, 0, 0, {w}, {h} }}, {data_size}, yf_{n}_map }};\n"
        )
    with open(outp, "w") as f:
        f.write("".join(lines))
    print("wrote", outp, os.path.getsize(outp), "bytes,", len(ASSETS), "images")

# ---------- previews ----------
def ivory_face():
    im = Image.new("RGB", (360, 360), IVORY[:3])
    return im

def round_2x(im360, path):
    up = im360.resize((720, 720), Image.Resampling.LANCZOS).convert("RGBA")
    m = Image.new("L", (720, 720), 0)
    ImageDraw.Draw(m).ellipse((0, 0, 719, 719), fill=255)
    up.putalpha(m)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    up.save(path)
    print("preview", path, up.size, os.path.getsize(path))
    return up

def paste_asset(canvas, name, override=None):
    a = ASSETS[name]
    im = a["im"]
    x, y = a["x"], a["y"]
    if a["kind"] == "tca":
        canvas.paste(im, (x, y), im)
    else:
        col = override or INK[:3]
        layer = Image.new("RGB", im.size, col)
        canvas.paste(layer, (x, y), im)

def pill(canvas, box, fill, outline, width=3):
    d = ImageDraw.Draw(canvas)
    d.rounded_rectangle(box, radius=(box[3]-box[1])//2, fill=fill, outline=outline, width=width)

def build_previews():
    # --- consent ---
    c = ivory_face()
    paste_asset(c, "bow")
    paste_asset(c, "consent_face")
    paste_asset(c, "txt_listen")
    # Yes / No
    # svg: yes (76,276,118,50) -> (56,256,174,306)
    pill(c, (56, 256, 56+118, 256+50), MAG[:3], INK[:3], 3)
    paste_asset(c, "txt_yes", WHITE[:3])
    pill(c, (206-20, 276-20, 206-20+118, 276-20+50), WHITE[:3], VIO[:3], 3)
    paste_asset(c, "txt_no", VIO[:3])
    p1 = round_2x(c, os.path.join(PREV, "v8_consent.png"))

    # --- listening ---
    L = ivory_face()
    paste_asset(L, "classic_face")
    # slightly bigger pill: original (108,286,184,50) -> (88,266,272,316)
    # bigger: 200x56 centered at (180, 291)
    pw, ph = 200, 56
    px, py = 180 - pw//2, 291 - ph//2
    pill(L, (px, py, px+pw, py+ph), (255, 255, 255), PINK[:3], 3)
    # magenta dot
    d = ImageDraw.Draw(L)
    dx, dy, dr = px + 28, py + ph//2, 10
    d.ellipse((dx-dr-8, dy-dr-8, dx+dr+8, dy+dr+8), fill=None, outline=None)
    # glow
    glow = Image.new("RGBA", (360, 360), (0, 0, 0, 0))
    gd = ImageDraw.Draw(glow)
    gd.ellipse((dx-28, dy-28, dx+28, dy+28), fill=MAG[:3]+(70,))
    glow = glow.filter(ImageFilter.GaussianBlur(8))
    L = L.convert("RGBA")
    L = Image.alpha_composite(L, glow)
    d = ImageDraw.Draw(L)
    d.ellipse((dx-dr, dy-dr, dx+dr, dy+dr), fill=MAG[:3])
    paste_asset(L, "txt_listening")
    # soft edge glow
    ring = Image.new("RGBA", (360, 360), (0, 0, 0, 0))
    rd = ImageDraw.Draw(ring)
    rd.ellipse((3, 3, 356, 356), outline=MAG[:3]+(90,), width=7)
    L = Image.alpha_composite(L, ring)
    p2 = round_2x(L.convert("RGB"), os.path.join(PREV, "v8_listening.png"))

    # --- micoff ---
    M = ivory_face()
    paste_asset(M, "mic")
    paste_asset(M, "txt_micoff")
    paste_asset(M, "txt_notlisten", VIO[:3])
    paste_asset(M, "txt_hint", INK[:3])
    # hint is 55% — already can be baked; overlay at lower opa if stored as 255
    # We'll re-paste hint at 55% by blending; the firmware sets opa. For preview, fade it.
    # (paste_asset already used full ink; let's fade by overlaying ivory? skip, we'll
    #  generate hint at 55% alpha in add step)
    p3 = round_2x(M, os.path.join(PREV, "v8_micoff.png"))

    # --- time ---
    T = ivory_face()
    paste_asset(T, "time_ring", PINK[:3])
    paste_asset(T, "time_face")
    paste_asset(T, "txt_1215")
    # PM pill: svg rect (170,262,60,30) -> (150,242,210,272)
    pill(T, (150, 242, 210, 272), MAG[:3], None, 0)
    paste_asset(T, "txt_pm", WHITE[:3])
    # hearts
    paste_asset(T, "heart_pink")
    paste_asset(T, "heart_orchid")
    # recording dot at (200,322)->(180,302)
    d = ImageDraw.Draw(T)
    d.ellipse((180-6, 302-6, 180+6, 302+6), fill=MAG[:3])
    p4 = round_2x(T, os.path.join(PREV, "v8_time.png"))

    # contact sheet 2x2 + labels, also copy to v6_sheet.png as requested path
    faces = [
        (p1, "1  Can I listen?"),
        (p2, "2  Listening"),
        (p3, "3  Mic off"),
        (p4, "4  12:15 PM"),
    ]
    pad, gap, cap = 48, 36, 56
    fw = fh = 720
    W = pad * 2 + 2 * fw + gap
    H = pad * 2 + 2 * (fh + cap) + gap
    sheet = Image.new("RGB", (W, H), (0x16, 0x10, 0x1F))
    # slightly softer bg
    sheet = Image.new("RGB", (W, H), (0x1D, 0x12, 0x29))
    d = ImageDraw.Draw(sheet)
    fnt = font(FONT_N, 28)
    for i, (im, lab) in enumerate(faces):
        r, c = divmod(i, 2)
        x = pad + c * (fw + gap)
        y = pad + r * (fh + cap + gap)
        sheet.paste(im, (x, y), im)
        d.text((x + fw/2, y + fh + 28), lab, font=fnt, fill=ORCHID[:3], anchor="mm")
    sheet_path = os.path.join(PREV, "v8_sheet.png")
    sheet.save(sheet_path)
    sheet.save(os.path.join(PREV, "v6_sheet.png"))
    print("sheet", sheet_path, sheet.size)

def main():
    os.makedirs("/tmp/yofu_art", exist_ok=True)
    os.makedirs(PREV, exist_ok=True)

    bow, bx, by = make_bow()
    add_tca("bow", bow, bx, by)
    print("bow", bow.size, "at", bx, by)

    cf, x, y = make_consent_features()
    add_tca("consent_face", cf, x, y)
    print("consent_face", cf.size, "at", x, y)

    cl, x, y = make_classic_features()
    add_tca("classic_face", cl, x, y)
    print("classic_face", cl.size, "at", x, y)

    tf, x, y = make_time_face()
    add_tca("time_face", tf, x, y)
    print("time_face", tf.size, "at", x, y)

    mic, x, y = make_mic_icon()
    add_tca("mic", mic, x, y)
    print("mic", mic.size, "at", x, y)

    ring, x, y = make_dotted_ring()
    add_alpha("time_ring", ring, x, y)

    hp, x, y = make_heart_svg(0.7, "#FFB0C8")
    # svg time: translate(112 214) scale(.7) then -20 -> (92, 194) is the origin of the path
    # Our heart image has its own origin; we'll place by computing
    # The path is centred near (0,-4) in path space, drawn at (112,214)*scale in svg
    # Easier: put it at the official screen position by compositing into 360 and tight...
    # I'll just set position so the visual matches (112-20, 214-20) as the path origin.
    # After scale(.7), tight crop offset is unknown. Re-do placement below with a helper.
    add_tca("heart_pink", hp, 0, 0)  # temp
    ho, x, y = make_heart_svg(0.55, "#D08CFF")
    add_tca("heart_orchid", ho, 0, 0)

    # Re-place hearts by rendering them at official positions on a 360 canvas and storing crop+pos
    def place_heart(scale, color, origin_svg, name):
        im, _, _ = make_heart_svg(scale, color)
        # The SVG viewBox was (-18s, -18s, 36s, 32s). tight crop removes pad.
        # The path origin (0,0) in path space sits at (18s, 18s) in the uncropped svg image,
        # then tight() shifts it. Rebuild with known origin:
        canv = new360()
        # uncropped heart image: we don't have uncropped. Use a full paint:
        svg_im, ix, iy = make_heart_svg(scale, color)
        # In make_heart_svg, viewBox starts at -18*scale, -18*scale. tight ix,iy into that image.
        # Path origin (0,0) in the uncropped image is at (18*scale + ?) 
        # uncropped size was w = 36s+16, viewBox origin -18s. Image pixel 0 = -18s.
        # After tight, crop(ix,iy): path origin in crop = (18s + pad - ix? pad=8)
        # Let's just composite using the uncropped render instead.
        return svg_im, ix, iy  # unused

    # Paint hearts onto a 360 canvas using ImageMagick at exact transforms, then tight.
    def official_heart(scale, color, tx, ty, name):
        # tx,ty are SVG translate before -20
        svg = f'''<svg xmlns="http://www.w3.org/2000/svg" width="360" height="360" viewBox="20 20 360 360">
          <path transform="translate({tx} {ty}) scale({scale})"
                d="M0 8 C-14 -4 -12 -16 -4 -16 C0 -16 0 -12 0 -10 C0 -12 0 -16 4 -16 C12 -16 14 -4 0 8 Z" fill="{color}"/>
        </svg>'''
        im = rasterize_svg(svg, f"/tmp/yofu_art/{name}.png")
        crop, x, y = tight(im, pad=1)
        add_tca(name, crop, x, y)
        print(name, crop.size, "at", x, y)

    official_heart(0.7, "#FFB0C8", 112, 214, "heart_pink")
    official_heart(0.55, "#D08CFF", 292, 168, "heart_orchid")

    # Text. SVG y is the baseline of the text.
    add_text_mask("txt_listen", "Can I listen?", font(FONT_B, 40), 200-20, 240-20)
    add_text_mask("txt_yes", "Yes", font(FONT_B, 24), 135-20, 308-20)
    add_text_mask("txt_no", "No", font(FONT_B, 24), 265-20, 308-20)
    # listening label: originally at (162, 319) left-aligned in the pill.
    # With a bigger pill centered at 180, put "listening" so it sits to the right of the dot.
    # Dot at ~ (180-100+28, 291) = (108, 291). Text should start ~130 and be v-centered in the pill.
    # Official: text x=162 y=319 (baseline) in 400-space. Keep that (142, 299) on puck
    # even with a slightly bigger pill, so layout stays familiar.
    add_text_mask("txt_listening", "listening", font(FONT_B, 23), 0, 0)  # fix pos below
    # I'll compute: we want the left of the word near 162-20=142, baseline 319-20=299
    # add_text_mask centers on x. So pass a custom placer.

    def add_text_at(name, text, fnt, x_anchor, y_baseline, anchor="mm"):
        im = Image.new("RGBA", (900, 260), (0, 0, 0, 0))
        d = ImageDraw.Draw(im)
        d.text((40, 40), text, font=fnt, fill=(255, 255, 255, 255))
        bbox = d.textbbox((40, 40), text, font=fnt)
        crop, ix, iy = tight(im, pad=2)
        ascent, _ = fnt.getmetrics()
        baseline = 40 + ascent
        if anchor == "mm":
            cx = (bbox[0] + bbox[2]) / 2
            px = int(round(x_anchor - (cx - ix)))
        else:  # left, baseline
            px = int(round(x_anchor - (bbox[0] - ix)))
        py = int(round(y_baseline - (baseline - iy)))
        add_alpha(name, crop, px, py)
        print(name, "at", px, py, "size", crop.size)

    add_text_at("txt_listen", "Can I listen?", font(FONT_B, 40), 180, 220, "mm")
    add_text_at("txt_yes", "Yes", font(FONT_B, 24), 115, 288, "mm")
    add_text_at("txt_no", "No", font(FONT_B, 24), 245, 288, "mm")
    # bigger pill: text visually centered in the remaining space to the right of the dot
    # official left-aligned at 162; I'll center the word in the right part: mid of (130, 270) ≈ 200? 
    # Keep official left placement: 162-20=142
    add_text_at("txt_listening", "listening", font(FONT_B, 23), 142, 299, "left")
    add_text_at("txt_micoff", "Mic off", font(FONT_B, 38), 180, 242, "mm")
    add_text_at("txt_notlisten", "I'm not listening", font(FONT_N, 16), 180, 270, "mm")
    add_text_at("txt_hint", "double-tap to listen again", font(FONT_N, 14), 180, 302, "mm")
    # fade hint alpha to 55%
    ASSETS["txt_hint"]["im"] = ASSETS["txt_hint"]["im"].point(lambda v: int(v * 0.55))
    add_text_at("txt_1215", "12:15", font(FONT_B, 100), 180, 224, "mm")
    add_text_at("txt_pm", "PM", font(FONT_B, 20), 180, 264, "mm")

    write_header()
    build_previews()

if __name__ == "__main__":
    main()
