#!/usr/bin/env python3
"""Extra expressions for the v5–v7 plush 'kawaii' face (theme_face / art_face_*).

Default expression reuses the original art.h masks exactly. This writes only the
new wink / sleepy / happy eye, highlight and mouth masks as kawaii_expr.h,
plus 720x720 previews and the v9b contact sheet.
"""
import math, os, sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter, ImageFont

# Same geometry as tools/gen_art.py (shared kawaii face constants).
SS = 6
FACE = 360
import gen_art as _ga
EYE_R, EYES_Y, EYES_SPREAD = _ga.EYE_R, _ga.EYES_Y, _ga.EYES_SPREAD
HI_R, HI_DX, HI_DY = _ga.HI_R, _ga.HI_DX, _ga.HI_DY
NOSE_X, NOSE_Y, NOSE_W, NOSE_H = _ga.NOSE_X, _ga.NOSE_Y, _ga.NOSE_W, _ga.NOSE_H
MOUTH_Y = _ga.MOUTH_Y
BLUSH_SPREAD, BLUSH_Y, BLUSH_EW, BLUSH_EH = _ga.BLUSH_SPREAD, _ga.BLUSH_Y, _ga.BLUSH_EW, _ga.BLUSH_EH
# Closed-eye wink/sleepy stroke, scaled with EYE_R (was 18 / 3.4 at EYE_R=28).
EYE_LID_W = 18 * (EYE_R / 28.0)
EYE_LID_R = 3.4 * (EYE_R / 28.0)

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
# Prefer the worktree copy of gen_art helpers if we need render_face_rgb
sys.path.insert(0, str(HERE))

def canvas(w, h):
    return Image.new("L", (w * SS, h * SS), 0)

def finish(im, w, h):
    return im.resize((w, h), Image.LANCZOS)

def _bezier(p0, p1, p2, n=50):
    pts = []
    for i in range(n + 1):
        t = i / n
        u = 1 - t
        x = u * u * p0[0] + 2 * u * t * p1[0] + t * t * p2[0]
        y = u * u * p0[1] + 2 * u * t * p1[1] + t * t * p2[1]
        pts.append((x, y))
    return pts

def crop_mask(im, pad=4):
    bbox = im.getbbox()
    if not bbox:
        return im, 0, 0
    x0 = max(0, bbox[0] - pad); y0 = max(0, bbox[1] - pad)
    x1 = min(im.width, bbox[2] + pad); y1 = min(im.height, bbox[3] + pad)
    return im.crop((x0, y0, x1, y1)), x0, y0

def stroke_arc(d, cx, cy, w, up, rad, S):
    """Closed-eye curve. up=True is a wink /^\\ ; up=False is sleepy.\\_/ """
    sign_y = -1 if up else 1
    p0 = (cx - w, cy)
    p1 = (cx, cy + sign_y * w * 0.72)
    p2 = (cx + w, cy)
    for x, y in _bezier(p0, p1, p2, 72):
        d.ellipse(((x - rad) * S, (y - rad) * S, (x + rad) * S, (y + rad) * S), fill=255)

def open_eye(d, cx, cy, S):
    d.ellipse(((cx - EYE_R) * S, (cy - EYE_R) * S, (cx + EYE_R) * S, (cy + EYE_R) * S), fill=255)

def open_hi(d, cx, cy, S):
    hx, hy = cx + HI_DX, cy + HI_DY
    d.ellipse(((hx - HI_R) * S, (hy - HI_R) * S, (hx + HI_R) * S, (hy + HI_R) * S), fill=255)

def default_mouth_on(d, S, widen=1.0, drop=1.0):
    rad = 2.15
    nose_bot = NOSE_Y + NOSE_H / 2 - 3
    sx, sy = 180, MOUTH_Y
    for i in range(28):
        t = i / 27
        x, y = 180, nose_bot + (sy - nose_bot) * t
        d.ellipse(((x - rad) * S, (y - rad) * S, (x + rad) * S, (y + rad) * S), fill=255)
    for sign in (-1, 1):
        for x, y in _bezier((sx, sy),
                            (sx + sign * 8 * widen, sy + 5.5 * drop),
                            (sx + sign * 15.5 * widen, sy + 6.5 * drop), 56):
            d.ellipse(((x - rad) * S, (y - rad) * S, (x + rad) * S, (y + rad) * S), fill=255)

# ---- new masks ----
def eyes_wink():
    im = canvas(FACE, FACE); d = ImageDraw.Draw(im); S = SS
    open_eye(d, 180 - EYES_SPREAD, EYES_Y, S)          # left open
    stroke_arc(d, 180 + EYES_SPREAD, EYES_Y + 2, EYE_LID_W, True, EYE_LID_R, S)  # right wink
    return crop_mask(finish(im, FACE, FACE))

def hi_wink():
    im = canvas(FACE, FACE); d = ImageDraw.Draw(im); S = SS
    open_hi(d, 180 - EYES_SPREAD, EYES_Y, S)           # highlight only on open eye
    return crop_mask(finish(im, FACE, FACE))

def eyes_sleepy():
    im = canvas(FACE, FACE); d = ImageDraw.Draw(im); S = SS
    for sign in (-1, 1):
        stroke_arc(d, 180 + sign * EYES_SPREAD, EYES_Y + 2, EYE_LID_W, False, EYE_LID_R, S)
    return crop_mask(finish(im, FACE, FACE))

def mouth_sleepy():
    # smaller, softer default Y
    im = canvas(FACE, FACE); d = ImageDraw.Draw(im); S = SS
    default_mouth_on(d, S, widen=0.72, drop=0.7)
    return crop_mask(finish(im, FACE, FACE))

def eyes_happy():
    # same wide round eyes as the original
    im = canvas(FACE, FACE); d = ImageDraw.Draw(im); S = SS
    for sign in (-1, 1):
        open_eye(d, 180 + sign * EYES_SPREAD, EYES_Y, S)
    return crop_mask(finish(im, FACE, FACE))

def hi_happy():
    im = canvas(FACE, FACE); d = ImageDraw.Draw(im); S = SS
    for sign in (-1, 1):
        open_hi(d, 180 + sign * EYES_SPREAD, EYES_Y, S)
    return crop_mask(finish(im, FACE, FACE))

def mouth_happy():
    # wider, more upturned two-curve Y (still not an omega)
    im = canvas(FACE, FACE); d = ImageDraw.Draw(im); S = SS
    default_mouth_on(d, S, widen=1.45, drop=1.35)
    return crop_mask(finish(im, FACE, FACE))

ART = {
    "kaw_wink_eyes": eyes_wink(),
    "kaw_wink_hi": hi_wink(),
    "kaw_sleepy_eyes": eyes_sleepy(),
    "kaw_sleepy_mouth": mouth_sleepy(),
    "kaw_happy_eyes": eyes_happy(),
    "kaw_happy_hi": hi_happy(),
    "kaw_happy_mouth": mouth_happy(),
}

def write_header(out: Path):
    out.parent.mkdir(parents=True, exist_ok=True)
    with out.open("w") as f:
        f.write("/* GENERATED by tools/gen_kawaii_expr.py. Extra expressions for the\n")
        f.write("   v5–v7 plush kawaii face (default expression still uses art.h). */\n")
        f.write("#pragma once\n#include <lvgl.h>\n")
        for n, (im, x, y) in ART.items():
            w, h = im.size
            data = ",".join(str(v) for v in im.tobytes())
            f.write(f"#define KAW_{n}_X {x}\n#define KAW_{n}_Y {y}\n")
            f.write(f"static const uint8_t {n}_map[] = {{{data}}};\n")
            f.write(f"static const lv_img_dsc_t {n} = {{ {{LV_IMG_CF_ALPHA_8BIT, 0, 0, {w}, {h}}}, {w*h}, {n}_map }};\n")
    print("wrote", out, out.stat().st_size)

# ---- full-face RGB render (scale=2 → 720) ----
# Import original default renderer so expr 01 is pixel-faithful to v5–v7.
import gen_art as ga

def paste_mask(im, col, mask360, x, y, scale):
    """mask is a cropped 360-space alpha; paste at (x,y) into a (360*scale) image."""
    m = mask360.resize((mask360.width * scale, mask360.height * scale), Image.Resampling.LANCZOS)
    layer = Image.new("RGBA", im.size, col + (0,))
    a = Image.new("L", im.size, 0)
    a.paste(m, (x * scale, y * scale))
    layer.putalpha(a)
    base = im.convert("RGBA")
    return Image.alpha_composite(base, layer).convert("RGB")

def render_expr(kind, scale=2):
    """kind: default|wink|sleepy|happy. Returns 360*scale RGB, then round-masked RGBA."""
    if kind == "default":
        rgb = ga.render_face_rgb(scale=scale)
    else:
        # start from default then replace eyes/hi/mouth
        rgb = ga.render_face_rgb(scale=scale)
        # redraw cream over eye/mouth region? easier to paint from scratch like render_face_rgb
        cream = (0xFF, 0xF6, 0xE3)
        eye, white = (0x1A, 0x1A, 0x1A), (255, 255, 255)
        nose_c, mouth_c, blush_c = (0xF4, 0xA0, 0xB0), (0x8A, 0x6E, 0x79), (0xF4, 0xB6, 0xC8)
        S = FACE * scale
        W = S * SS
        im = Image.new("RGB", (W, W), cream)
        def X(x): return x * scale * SS
        def Y(y): return y * scale * SS
        def paste(col, mask):
            im.paste(Image.new("RGB", (W, W), col), (0, 0), mask)
        # blush (same)
        m = Image.new("L", (W, W), 0); d = ImageDraw.Draw(m)
        for sign in (-1, 1):
            cx, cy = 180 + sign * BLUSH_SPREAD, BLUSH_Y
            d.ellipse((X(cx - BLUSH_EW), Y(cy - BLUSH_EH), X(cx + BLUSH_EW), Y(cy + BLUSH_EH)), fill=255)
        m = m.filter(ImageFilter.GaussianBlur(radius=7 * scale * SS / 2)).point(lambda v: int(v * 0.55))
        paste(blush_c, m)
        # eyes
        m = Image.new("L", (W, W), 0); d = ImageDraw.Draw(m)
        if kind == "wink":
            # draw in 360-space then... we're in supersampled space. Use stroke in this scale.
            # Rebuild using ellipse in X/Y coords.
            # left open
            cx, cy = 180 - EYES_SPREAD, EYES_Y
            d.ellipse((X(cx - EYE_R), Y(cy - EYE_R), X(cx + EYE_R), Y(cy + EYE_R)), fill=255)
            # right wink arc
            rad = EYE_LID_R
            p0 = (180 + EYES_SPREAD - EYE_LID_W, EYES_Y + 2)
            p1 = (180 + EYES_SPREAD, EYES_Y + 2 - EYE_LID_W * 0.72)
            p2 = (180 + EYES_SPREAD + EYE_LID_W, EYES_Y + 2)
            for x, y in _bezier(p0, p1, p2, 72):
                d.ellipse((X(x - rad), Y(y - rad), X(x + rad), Y(y + rad)), fill=255)
        elif kind == "sleepy":
            rad = EYE_LID_R
            for sign in (-1, 1):
                p0 = (180 + sign * EYES_SPREAD - EYE_LID_W, EYES_Y + 2)
                p1 = (180 + sign * EYES_SPREAD, EYES_Y + 2 + EYE_LID_W * 0.72)
                p2 = (180 + sign * EYES_SPREAD + EYE_LID_W, EYES_Y + 2)
                for x, y in _bezier(p0, p1, p2, 72):
                    d.ellipse((X(x - rad), Y(y - rad), X(x + rad), Y(y + rad)), fill=255)
        else:  # happy: original open eyes
            for sign in (-1, 1):
                cx, cy = 180 + sign * EYES_SPREAD, EYES_Y
                d.ellipse((X(cx - EYE_R), Y(cy - EYE_R), X(cx + EYE_R), Y(cy + EYE_R)), fill=255)
        paste(eye, m)
        # highlights
        if kind != "sleepy":
            m = Image.new("L", (W, W), 0); d = ImageDraw.Draw(m)
            signs = (-1,) if kind == "wink" else (-1, 1)
            for sign in signs:
                cx, cy = 180 + sign * EYES_SPREAD + HI_DX, EYES_Y + HI_DY
                d.ellipse((X(cx - HI_R), Y(cy - HI_R), X(cx + HI_R), Y(cy + HI_R)), fill=255)
            paste(white, m)
        # nose (same)
        m = Image.new("L", (W, W), 0); d = ImageDraw.Draw(m)
        nx, ny, w, h = NOSE_X, NOSE_Y, NOSE_W, NOSE_H
        top, bot, left, right = ny - h / 2, ny + h / 2, nx - w / 2, nx + w / 2
        d.polygon([(X(left + 1.5), Y(top + 5)), (X(right - 1.5), Y(top + 5)), (X(nx), Y(bot))], fill=255)
        for px, py, r in ((left + 6, top + 5.5, 5.2), (right - 6, top + 5.5, 5.2), (nx, bot - 3.2, 4.2)):
            d.ellipse((X(px - r), Y(py - r), X(px + r), Y(py + r)), fill=255)
        d.rounded_rectangle((X(left + 3), Y(top), X(right - 3), Y(top + 10)),
                            radius=max(1, int(5.5 * scale * SS)), fill=255)
        m = m.filter(ImageFilter.GaussianBlur(radius=0.7 * scale * SS / 2))
        m = m.point(lambda v: min(255, int(v * 1.15)) if v > 8 else 0)
        paste(nose_c, m)
        # mouth
        m = Image.new("L", (W, W), 0); d = ImageDraw.Draw(m)
        rad = 2.15
        nose_bot = NOSE_Y + NOSE_H / 2 - 3
        sx, sy = 180, MOUTH_Y
        widen, drop = (0.72, 0.7) if kind == "sleepy" else (1.45, 1.35) if kind == "happy" else (1.0, 1.0)
        # wink uses default mouth
        if kind == "wink":
            widen, drop = 1.0, 1.0
        for i in range(28):
            t = i / 27
            x, y = 180, nose_bot + (sy - nose_bot) * t
            d.ellipse((X(x - rad), Y(y - rad), X(x + rad), Y(y + rad)), fill=255)
        for sign in (-1, 1):
            for x, y in _bezier((sx, sy), (sx + sign * 8 * widen, sy + 5.5 * drop),
                                (sx + sign * 15.5 * widen, sy + 6.5 * drop), 56):
                d.ellipse((X(x - rad), Y(y - rad), X(x + rad), Y(y + rad)), fill=255)
        paste(mouth_c, m)
        rgb = im.resize((S, S), Image.Resampling.LANCZOS)

    # round mask
    out = rgb.convert("RGBA")
    m = Image.new("L", out.size, 0)
    ImageDraw.Draw(m).ellipse((0, 0, out.size[0] - 1, out.size[1] - 1), fill=255)
    out.putalpha(m)
    return out

def font(sz):
    for fp in (
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
        "/workspace/yofu-puck-face/fw/tools/fonts/Nunito-Bold.ttf",
    ):
        if Path(fp).exists():
            return ImageFont.truetype(fp, sz)
    return ImageFont.load_default()

def make_previews():
    prev = Path("/workspace/puck-preview")
    prev.mkdir(parents=True, exist_ok=True)
    kinds = [("default", "Default"), ("wink", "Wink"), ("sleepy", "Sleepy"), ("happy", "Happy")]
    kaw = []
    for i, (k, lab) in enumerate(kinds, 1):
        im = render_expr(k, scale=2)
        p = prev / f"v9b_kawaii_0{i}.png"
        # dark chrome behind, like other v9 previews
        bg = Image.new("RGBA", (720, 720), (16, 10, 31, 255))
        bg.paste(im, (0, 0), im)
        bg.save(p)
        kaw.append((bg, lab, p))
        print("preview", p)

    # Small 4-up sheet of the enlarged-eye Kawaii expressions
    cell, gap, pad, title_h, label_h = 260, 24, 36, 64, 40
    sw = pad * 2 + 4 * cell + 3 * gap
    sh_h = title_h + cell + label_h + pad
    small = Image.new("RGB", (sw, sh_h), (18, 10, 32))
    sd = ImageDraw.Draw(small)
    sd.text((sw // 2, title_h // 2), "Kawaii  ·  eyes +18%", font=font(28), fill="#F7F2FB", anchor="mm")
    for ci, (im, lab, _p) in enumerate(kaw):
        x0 = pad + ci * (cell + gap)
        face = im.resize((cell, cell), Image.Resampling.LANCZOS)
        small.paste(face, (x0, title_h), face)
        sd.text((x0 + cell // 2, title_h + cell + 20), f"{ci+1}. {lab}", font=font(18), fill="#F7F2FB", anchor="mm")
    small_path = prev / "v9c_kawaii.png"
    small.save(small_path)
    print("kawaii sheet", small_path, small.size)

    # Consent-return flow: use existing v8/v9 yofu screen previews if present,
    # else we only have kawaii. Prefer v8_*.png generated earlier.
    flow_src = [
        (prev / "v8_listening.png", "Listening", "Recording"),
        (prev / "v8_micoff.png", "Mic off", "~1.5 s, double-tap works"),
        (prev / "v8_consent.png", "Can I listen?", "Then back to consent"),
    ]
    flow_imgs = []
    for p, title, cap in flow_src:
        if p.exists():
            im = Image.open(p).convert("RGBA").resize((720, 720), Image.Resampling.LANCZOS)
            flow_imgs.append((im, title, cap))
        else:
            print("missing flow src", p)

    # Contact sheet: Kawaii row + Wisp/Berry/Night from official PNGs + flow strip
    # Layout similar to v9_sheet, plus a Kawaii row on top and a flow row at the bottom.
    from pathlib import Path as P
    yofu = Path("/workspace/yofu-faces/v2")
    rows = [("Kawaii", kaw)]
    char_rows = [
        ("Wisp", "wisp", ["01-wink", "02-boo", "03-sleepy", "04-love"], ["Wink", "Boo!", "Sleepy", "Love"]),
        ("Berry", "berry", ["01-happy", "02-playful", "03-sleepy", "04-shy"], ["Happy", "Playful", "Sleepy", "Shy"]),
        ("Night Mode", "night-mode", ["01-glow", "02-wink", "03-sleepy", "04-starry"], ["Glow", "Wink", "Sleepy", "Starry"]),
    ]
    def load_official(folder, fn):
        src = Image.open(yofu / folder / f"{fn}.png").convert("RGBA")
        # already 720 round
        bg = Image.new("RGBA", (720, 720), (16, 10, 31, 255))
        bg.paste(src, (0, 0), src)
        return bg
    for label, folder, files, labs in char_rows:
        items = []
        for fn, lab in zip(files, labs):
            items.append((load_official(folder, fn), lab, None))
        rows.append((label, items))

    cell, gap, left, top_title, label_h = 240, 28, 200, 90, 44
    cols = 4
    n_char_rows = len(rows)
    flow_h = 0 if not flow_imgs else (cell + label_h + 70)
    W = left + cols * (cell + gap) + 20
    H = top_title + n_char_rows * (cell + label_h + 20) + flow_h + 30
    sh = Image.new("RGB", (W, H), (18, 10, 32))
    d = ImageDraw.Draw(sh)
    F1, F2, F3, F4 = font(32), font(22), font(18), font(16)
    d.text((W // 2, 40), "Yofu v9  ·  swipe = character,  tap = expression",
           font=F1, fill="#F7F2FB", anchor="mm")
    y0 = top_title
    for label, items in rows:
        d.text((left // 2, y0 + cell // 2), label, font=F2, fill="#FFB0C8", anchor="mm")
        for ci, (im, lab, _p) in enumerate(items):
            x0 = left + ci * (cell + gap)
            face = im.resize((cell, cell), Image.Resampling.LANCZOS)
            sh.paste(face, (x0, y0), face)
            d.text((x0 + cell // 2, y0 + cell + 18), f"{ci+1}. {lab}",
                   font=F3, fill="#F7F2FB", anchor="mm")
        y0 += cell + label_h + 20

    if flow_imgs:
        d.text((W // 2, y0 + 8), "After recording stops:  Mic off briefly, then back to consent",
               font=F2, fill="#FFB0C8", anchor="mm")
        y0 += 36
        # center 3 flow cells
        total_w = 3 * cell + 2 * gap
        xstart = (W - total_w) // 2
        for i, (im, title, cap) in enumerate(flow_imgs):
            x0 = xstart + i * (cell + gap)
            face = im.resize((cell, cell), Image.Resampling.LANCZOS)
            sh.paste(face, (x0, y0), face)
            d.text((x0 + cell // 2, y0 + cell + 16), f"{i+1}. {title}",
                   font=F3, fill="#F7F2FB", anchor="mm")
            d.text((x0 + cell // 2, y0 + cell + 34), cap,
                   font=F4, fill="#D08CFF", anchor="mm")
            if i < 2:
                # arrow between cells
                ax = x0 + cell + gap // 2
                ay = y0 + cell // 2
                d.polygon([(ax - 8, ay - 8), (ax + 8, ay), (ax - 8, ay + 8)], fill="#FFB0C8")

        # also save a standalone flow strip
        fw = 80 + 3 * 280 + 2 * 40
        fh = 80 + 280 + 70
        fl = Image.new("RGB", (fw, fh), (18, 10, 32))
        fd = ImageDraw.Draw(fl)
        fd.text((fw // 2, 36), "After stop  ·  Mic off ~1.5 s, then “Can I listen?”",
                font=F2, fill="#F7F2FB", anchor="mm")
        for i, (im, title, cap) in enumerate(flow_imgs):
            x0 = 40 + i * (280 + 40)
            face = im.resize((280, 280), Image.Resampling.LANCZOS)
            fl.paste(face, (x0, 64), face)
            fd.text((x0 + 140, 64 + 280 + 18), f"{i+1}. {title}", font=F3, fill="#F7F2FB", anchor="mm")
            fd.text((x0 + 140, 64 + 280 + 38), cap, font=F4, fill="#D08CFF", anchor="mm")
            if i < 2:
                ax = x0 + 280 + 20
                ay = 64 + 140
                fd.polygon([(ax - 8, ay - 8), (ax + 8, ay), (ax - 8, ay + 8)], fill="#FFB0C8")
        flow_path = prev / "v9b_consent_flow.png"
        fl.save(flow_path)
        print("flow", flow_path, fl.size)

    sheet = prev / "v9b_sheet.png"
    sh.save(sheet)
    print("sheet", sheet, sh.size)

if __name__ == "__main__":
    write_header(ROOT / "puck_home" / "kawaii_expr.h")
    make_previews()
