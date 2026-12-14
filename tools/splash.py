#!/usr/bin/env python3
"""bodhi's splash screen: बोधि, BODHI, and a lotus on water at dusk, drawn here (Pillow with raqm shapes the
Devanagari) and written as a 256-colour bitmap for the firmware: app/splash_img.h. Run it again after a change:
    python3 tools/splash.py [preview.png]
"""
import math, os, sys
from PIL import Image, ImageDraw, ImageFont, ImageFilter

S = 4                                    # drawn at 4x, then reduced: smooth edges
W = H = 240 * S
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "app", "splash_img.h")
DEVA = "/usr/share/fonts/truetype/noto/NotoSerifDevanagari-SemiBold.ttf"
LATIN = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
SAFFRON = (236, 150, 48)
WATER_Y = 184 * S                        # the horizon of the pond


def lerp(a, b, t):
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))


def sky_and_water(img):
    d = ImageDraw.Draw(img)
    top, mid = (14, 10, 34), (70, 34, 66)          # indigo night to a dusk rose at the horizon
    for y in range(WATER_Y):
        t = (y / WATER_Y) ** 1.6
        d.line([(0, y), (W, y)], fill=lerp(top, mid, t))
    wa, wb = (36, 30, 62), (8, 10, 26)             # the pond: the sky's light near the lotus, dark at the edge
    for y in range(WATER_Y, H):
        t = (y - WATER_Y) / (H - WATER_Y)
        d.line([(0, y), (W, y)], fill=lerp(wa, wb, t))


def petal(cx, cy, length, width, angle, col_base, col_tip):
    """a pointed petal from (cx, cy) along angle (degrees, 0 = up), shaded base to tip"""
    layer = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    steps = 48
    a = math.radians(angle)
    ux, uy = math.sin(a), -math.cos(a)            # along the petal
    px, py = -uy, ux                               # across it
    for i in range(steps, 0, -1):                  # from the tip in: each band a little wider and nearer the base
        f = i / steps
        pts = []
        for k in range(33):
            s = k / 32
            w = width * math.sin(math.pi * s) ** 0.85 * f
            l = length * s * f
            pts.append((cx + ux * l + px * w, cy + uy * l + py * w))
        for k in range(32, -1, -1):
            s = k / 32
            w = width * math.sin(math.pi * s) ** 0.85 * f
            l = length * s * f
            pts.append((cx + ux * l - px * w, cy + uy * l - py * w))
        d.polygon(pts, fill=lerp(col_tip, col_base, 1 - f) + (255,))
    return layer


def lotus(img):
    cx, cy = 120 * S, 182 * S
    k = 0.82                             # the flower's size
    # the pad, flat on the water, with its notch
    d = ImageDraw.Draw(img)
    d.ellipse([cx - 58 * S, cy - 7 * S, cx + 58 * S, cy + 9 * S], fill=(22, 64, 46))
    d.ellipse([cx - 53 * S, cy - 6 * S, cx + 53 * S, cy + 7 * S], fill=(34, 92, 58))
    d.polygon([(cx + 30 * S, cy + 1 * S), (cx + 54 * S, cy - 2 * S), (cx + 54 * S, cy + 5 * S)], fill=(22, 64, 46))
    # the petals: back row, middle, front, each brighter
    rows = [
        (58, 22, [-62, -36, 36, 62], (150, 50, 92), (236, 150, 186)),
        (62, 20, [-40, -14, 14, 40], (186, 66, 112), (250, 186, 212)),
        (60, 17, [-22, 0, 22], (214, 92, 136), (255, 222, 236)),
    ]
    for length, width, angles, cb, ct in rows:
        for ang in angles:
            img.alpha_composite(petal(cx, cy, length * k * S, width * k * S, ang, cb, ct))
    # the seed head's glow
    glow = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    ImageDraw.Draw(glow).ellipse([cx - 12 * S, cy - 30 * S, cx + 12 * S, cy - 12 * S], fill=SAFFRON + (90,))
    img.alpha_composite(glow.filter(ImageFilter.GaussianBlur(8 * S)))


def reflection_and_ripples(img):
    top = img.crop((0, WATER_Y - 70 * S, W, WATER_Y))
    refl = top.transpose(Image.FLIP_TOP_BOTTOM).filter(ImageFilter.GaussianBlur(2 * S))
    mask = Image.linear_gradient("L").resize(refl.size).point(lambda v: int((255 - v) * 0.32))
    base = img.crop((0, WATER_Y, W, WATER_Y + refl.size[1]))
    img.paste(Image.composite(refl, base, mask), (0, WATER_Y))
    d = ImageDraw.Draw(img)
    layer = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    dl = ImageDraw.Draw(layer)
    for y, x0, half, a in [(194, 112, 46, 60), (200, 138, 30, 45), (205, 96, 38, 40), (212, 128, 52, 30),
                           (219, 104, 26, 24), (226, 142, 36, 18), (233, 110, 44, 14)]:
        dl.ellipse([(x0 - half) * S, y * S - S // 2, (x0 + half) * S, y * S + S // 2], fill=(190, 160, 210, a))
    img.alpha_composite(layer.filter(ImageFilter.GaussianBlur(S // 2)))


def stars(img):
    d = ImageDraw.Draw(img)
    import random
    r = random.Random(108)
    for _ in range(46):
        x, y = r.uniform(4, 236), r.uniform(4, 160)
        b = r.randint(70, 200)
        d.ellipse([x * S - S, y * S - S, x * S + S, y * S + S], fill=(b, b, min(255, b + 30), 255))


def text(img):
    d = ImageDraw.Draw(img)
    f = ImageFont.truetype(DEVA, 56 * S, layout_engine=ImageFont.Layout.RAQM)
    t = "बोधि"
    l, tp, r, b = d.textbbox((0, 0), t, font=f, language="hi")
    d.text(((W - (r - l)) / 2 - l, 20 * S - tp), t, font=f, fill=SAFFRON, language="hi")
    g = ImageFont.truetype(LATIN, 17 * S)
    t2 = "B O D H I"
    l, tp, r, b = d.textbbox((0, 0), t2, font=g)
    d.text(((W - (r - l)) / 2 - l, 90 * S - tp), t2, font=g, fill=(226, 206, 196))


def draw():
    img = Image.new("RGBA", (W, H))
    sky_and_water(img)
    stars(img)
    lotus(img)
    reflection_and_ripples(img)
    text(img)
    return img.convert("RGB").resize((240, 240), Image.LANCZOS)


def write(img):
    q = img.quantize(colors=256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.FLOYDSTEINBERG)
    pal = q.getpalette()[:768]
    px = q.tobytes()
    with open(OUT, "w") as o:
        o.write("/* bodhi's splash screen, 240 x 240, 256 colours: written by tools/splash.py (don't edit) */\n")
        o.write("static const uint8_t SPLASH_PAL[256][3] = {\n")
        for i in range(256):
            o.write(" {%d,%d,%d}," % tuple(pal[i * 3:i * 3 + 3]) + ("\n" if i % 8 == 7 else ""))
        o.write("};\nstatic const uint8_t SPLASH_PX[240 * 240] = {\n")
        for y in range(240):
            o.write(",".join(str(v) for v in px[y * 240:(y + 1) * 240]) + ",\n")
        o.write("};\n")
    return q.convert("RGB")


if __name__ == "__main__":
    img = draw()
    shown = write(img)
    if len(sys.argv) > 1:
        shown.resize((480, 480), Image.NEAREST).save(sys.argv[1])
