#!/usr/bin/env python3
"""Icona di MBDX7: telaio nero, display incassato col marchio MBSTUDIO91, uno schema FM a sei operatori
acceso in verde come sul display, la scritta MBDX7 e quattro tasti in gomma coi LED.
Uso: python3 make_icon.py  (scrive mbdx7_icon.png accanto allo script)"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter, ImageFont, ImageChops

HERE = Path(__file__).resolve().parent
UI = HERE.parent.parent / "MBStudioUI"
S = 4
N = 1024 * S


def hx(h, a=255):
    h = h.lstrip("#"); return (int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16), a)


def font(name, px): return ImageFont.truetype(str(UI / "fonts" / name), px)


img = Image.new("RGBA", (N, N), (0, 0, 0, 0))
inset, side, rad = int(N * 0.0977), int(N * 0.8047), int(N * 0.2237)
box = (inset, inset, inset + side, inset + side)
mask = Image.new("L", (N, N), 0)
ImageDraw.Draw(mask).rounded_rectangle(box, rad, fill=255)
grad = Image.new("RGBA", (N, N))
gd = ImageDraw.Draw(grad)
top, bot = hx("#1a1b1d"), hx("#0a0a0b")
for y in range(N):
    t = min(1, max(0, (y - inset) / side))
    gd.line([(0, y), (N, y)], fill=tuple(int(top[i] + (bot[i] - top[i]) * t) for i in range(3)) + (255,))
img.paste(grad, (0, 0), mask)
d = ImageDraw.Draw(img)
edge = Image.new("RGBA", (N, N), (0, 0, 0, 0))
ImageDraw.Draw(edge).rounded_rectangle(box, rad, outline=hx("#4a4c50"), width=3 * S)
fade = Image.linear_gradient("L").resize((N, N)).point(lambda v: 255 - int(v * 0.85))
edge.putalpha(ImageChops.multiply(edge.getchannel("A"), fade))
img.alpha_composite(edge)

# display incassato
dx0, dy0 = inset + int(side * 0.09), inset + int(side * 0.09)
dx1, dy1 = inset + side - int(side * 0.09), inset + int(side * 0.66)
d.rounded_rectangle((dx0, dy0, dx1, dy1), 10 * S, fill=hx("#050506"), outline=hx("#26282b"), width=2 * S)
dw, dh = dx1 - dx0, dy1 - dy0

wm = Image.open(UI / "brand" / "mbstudio91-wordmark.png").convert("RGBA")
ww = int(dw * 0.42); wh = int(wm.height * ww / wm.width)
wm = wm.resize((ww, wh), Image.LANCZOS)
white = Image.new("RGBA", wm.size, hx("#f3f3f1")); white.putalpha(ImageChops.multiply(wm.getchannel("A"), Image.new("L", wm.size, 240)))
img.alpha_composite(white, (dx0 + (dw - ww) // 2, dy0 + int(dh * 0.07)))

# schema FM: sei operatori (due pile da tre che entrano nella barra d'uscita), come un algoritmo sul display
diag = Image.new("RGBA", (N, N), (0, 0, 0, 0))
dd = ImageDraw.Draw(diag)
bw, bh = dw * 0.13, dh * 0.105
gapy = dh * 0.045
cols = [dx0 + dw * 0.30, dx0 + dw * 0.57]
top = dy0 + dh * 0.30
lw = 3 * S
green = hx("#3ee05c")
num = font("Antonio-Bold.ttf", int(bh * 0.62))
centres = []
for c, x in enumerate(cols):
    for r in range(3):
        y = top + r * (bh + gapy)
        box = (x, y, x + bw, y + bh)
        dd.rounded_rectangle(box, 4 * S, outline=green, width=lw)
        label = str(c * 3 + (3 - r))
        tw = dd.textlength(label, font=num)
        dd.text((x + (bw - tw) / 2, y + bh * 0.12), label, font=num, fill=green)
        if r > 0:
            dd.line([(x + bw / 2, y - gapy), (x + bw / 2, y)], fill=green, width=lw)
    centres.append(x + bw / 2)
# retroazione sull'operatore 6
fx = cols[1] + bw
fy0, fy1 = top + bh * 0.5, top - gapy * 0.8
dd.line([(fx, fy0), (fx + bw * 0.25, fy0), (fx + bw * 0.25, fy1), (centres[1], fy1), (centres[1], top)], fill=green, width=lw)
# barra d'uscita
oy = top + 3 * bh + 2 * gapy + gapy * 1.1
for cx in centres:
    dd.line([(cx, oy - gapy * 1.1), (cx, oy)], fill=green, width=lw)
dd.line([(centres[0] - bw * 0.2, oy), (centres[1] + bw * 0.2, oy)], fill=green, width=lw)
glow = diag.filter(ImageFilter.GaussianBlur(10 * S))
gl = Image.new("RGBA", (N, N), hx("#3ee05c", 0))
gl.putalpha(glow.getchannel("A").point(lambda v: int(v * 0.6)))
img.alpha_composite(gl)
img.alpha_composite(diag)

t = "MBDX7"
f = font("BebasNeue-Regular.ttf", int(dh * 0.13))
tw = d.textlength(t, font=f)
d.text((dx0 + (dw - tw) / 2, dy0 + dh * 0.835), t, font=f, fill=hx("#f3f3f1"))

# tasti in gomma coi LED
ky = inset + int(side * 0.74)
kw, kh = int(side * 0.15), int(side * 0.13)
kg = (side - 2 * int(side * 0.09) - 4 * kw) // 3
for i, led in enumerate(["#3d8bff", "#3ee05c", "#ffb020", "#ff3b30"]):
    kx = dx0 + i * (kw + kg)
    d.rounded_rectangle((kx, ky, kx + kw, ky + kh), 6 * S, fill=hx("#121314"), outline=hx("#34363a"), width=2 * S)
    d.line([(kx + 6 * S, ky + 3 * S), (kx + kw - 6 * S, ky + 3 * S)], fill=hx("#2a2c30"), width=2 * S)
    cx, cy, r = kx + kw // 2, ky + kh // 2, int(kh * 0.14)
    halo = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    ImageDraw.Draw(halo).ellipse((cx - r * 3, cy - r * 3, cx + r * 3, cy + r * 3), fill=hx(led, 110))
    img.alpha_composite(halo.filter(ImageFilter.GaussianBlur(8 * S)))
    d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=hx(led))

img.resize((1024, 1024), Image.LANCZOS).save(HERE / "mbdx7_icon.png")
print("scritto", HERE / "mbdx7_icon.png")
