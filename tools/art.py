# Draws the launcher background (a night cricket ground) and the app icon for the DBC14 port. Our own drawing, no game art.
import math, random, sys
from PIL import Image, ImageDraw, ImageFilter
random.seed(14)
OUT = sys.argv[1]
W, H = 1920, 1080
S = 2
w, h = W * S, H * S
img = Image.new('RGB', (w, h))
px = ImageDraw.Draw(img)
# night sky
for y in range(h):
    t = y / h
    c = (int(4 + 14 * t), int(10 + 22 * t), int(26 + 30 * t))
    px.line([(0, y), (w, y)], fill=c)
hor = int(h * 0.42)
# stands: tiers as dark bands with crowd dots, curving
stand = Image.new('RGBA', (w, h), (0, 0, 0, 0))
sd = ImageDraw.Draw(stand)
for tier in range(5):
    top = int(h * (0.18 + tier * 0.05))
    bot = top + int(h * 0.05)
    col = (18 + tier * 6, 24 + tier * 6, 34 + tier * 7, 255)
    sd.rectangle([0, top, w, bot], fill=col)
    sd.line([(0, bot), (w, bot)], fill=(60, 70, 85, 255), width=3 * S)
    for i in range(1800):
        x = random.random() * w
        y = top + 6 + random.random() * (bot - top - 12)
        cc = random.choice([(230, 60, 60), (240, 200, 60), (60, 140, 230), (235, 235, 235), (90, 200, 110), (200, 120, 60)])
        k = 0.35 + 0.35 * random.random()
        sd.ellipse([x, y, x + 3 * S, y + 3 * S], fill=(int(cc[0] * k), int(cc[1] * k), int(cc[2] * k), 255))
# roof line
sd.polygon([(0, int(h * 0.15)), (w, int(h * 0.15)), (w, int(h * 0.185)), (0, int(h * 0.185))], fill=(10, 14, 22, 255))
img.paste(stand, (0, 0), stand)
# floodlight towers
glow = Image.new('RGB', (w, h))
gd = ImageDraw.Draw(glow)
for fx in (0.08, 0.3, 0.7, 0.92):
    x = int(w * fx)
    y = int(h * 0.06)
    px.line([(x, y + 40 * S), (x + (20 if fx < .5 else -20) * S, hor)], fill=(40, 46, 56), width=7 * S)
    px.rectangle([x - 60 * S, y - 20 * S, x + 60 * S, y + 40 * S], fill=(30, 34, 42))
    for r in range(3):
        for cidx in range(6):
            lx = x - 50 * S + cidx * 20 * S
            ly = y - 12 * S + r * 18 * S
            px.ellipse([lx, ly, lx + 14 * S, ly + 12 * S], fill=(255, 252, 235))
    gd.ellipse([x - 260 * S, y - 200 * S, x + 260 * S, y + 260 * S], fill=(120, 120, 100))
glow = glow.filter(ImageFilter.GaussianBlur(90 * S))
img = Image.blend(img, Image.eval(Image.merge('RGB', [a for a in img.split()]), lambda v: v), 0)
img = Image.fromarray(__import__('numpy').clip(__import__('numpy').asarray(img, dtype='int32') + __import__('numpy').asarray(glow, dtype='int32') * 0.42, 0, 255).astype('uint8'))
px = ImageDraw.Draw(img)
# outfield: an ellipse in perspective with mowing stripes
cx = w // 2
field_top = hor
import numpy as np
a = np.asarray(img).copy()
yy, xx = np.mgrid[0:h, 0:w]
ex, ey, rx, ry = cx, int(h * 0.96), int(w * 0.80), int(h * 0.50)
inside = ((xx - ex) / rx) ** 2 + ((yy - ey) / ry) ** 2 <= 1.0
depth = np.clip((yy - field_top) / (h - field_top), 0, 1)
stripe = ((xx - cx) / (40 + depth * 260) + 0.5).astype(int) % 2
g = np.stack([18 + 30 * depth + stripe * 10, 70 + 90 * depth + stripe * 22, 22 + 30 * depth + stripe * 8], -1)
outer = (yy >= int(h * 0.43)) & ~inside
a[outer] = (np.stack([10 + 14 * depth, 40 + 40 * depth, 14 + 14 * depth], -1)[outer]).astype('uint8')
a[inside] = g[inside].astype('uint8')
board = (yy >= int(h * 0.43)) & (yy < int(h * 0.455))
a[board] = (np.stack([20 + 0 * xx, 30 + 0 * xx, 60 + 70 * (((xx // (90 * S)) % 2)) ], -1)[board]).astype('uint8')
# boundary rope
ring = np.abs(((xx - ex) / rx) ** 2 + ((yy - ey) / ry) ** 2 - 1.0) < 0.004
a[ring] = (235, 235, 235)
img = Image.fromarray(a)
px = ImageDraw.Draw(img)
# pitch: a trapezoid in perspective
pt, pb = int(h * 0.50), int(h * 1.02)
tw, bw = 46 * S, 210 * S
px.polygon([(cx - tw, pt), (cx + tw, pt), (cx + bw, pb), (cx - bw, pb)], fill=(196, 170, 112))
for k in range(30):
    y = pt + (pb - pt) * k / 30
    px.line([(cx - tw - (bw - tw) * k / 30, y), (cx + tw + (bw - tw) * k / 30, y)], fill=(188, 160, 104), width=S)
def crease(yf, half):
    y = pt + (pb - pt) * yf
    hw = tw + (bw - tw) * yf
    px.line([(cx - hw * half, y), (cx + hw * half, y)], fill=(250, 250, 245), width=max(2, int(2 * S * (0.6 + yf))))
crease(0.08, 1.25); crease(0.14, 1.25); crease(0.80, 1.25); crease(0.90, 1.25)
def stumps(yf, scale):
    y = pt + (pb - pt) * yf
    for i in (-1, 0, 1):
        x = cx + i * 9 * S * scale
        px.rectangle([x - 2 * S * scale, y - 46 * S * scale, x + 2 * S * scale, y], fill=(250, 244, 226))
    px.rectangle([cx - 12 * S * scale, y - 48 * S * scale, cx + 12 * S * scale, y - 45 * S * scale], fill=(255, 200, 60))
stumps(0.08, 0.55); stumps(0.90, 1.5)
# the ball, flying, with a light trail
bx, by, br = int(w * 0.585), int(h * 0.58), 15 * S
for i in range(14):
    k = i / 14
    px.ellipse([bx - 240 * S * (1 - k) - br * k, by + 60 * S * (1 - k) - br * k, bx - 240 * S * (1 - k) + br * k, by + 60 * S * (1 - k) + br * k], fill=(int(140 + 100 * k), int(30 + 20 * k), int(30 + 20 * k)))
px.ellipse([bx - br, by - br, bx + br, by + br], fill=(200, 24, 30))
px.arc([bx - br, by - br, bx + br, by + br], 60, 240, fill=(250, 240, 230), width=2 * S)
img = img.resize((W, H), Image.LANCZOS)
img.save(OUT + '/bg.jpg', quality=86, optimize=True)

# ---- icon: a red ball with its seam in front of a crossed bat and stumps on a green disc
def icon(size):
    s = size * 4
    im = Image.new('RGBA', (s, s), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.ellipse([0, 0, s, s], fill=(12, 58, 22))
    d.ellipse([s * .04, s * .04, s * .96, s * .96], fill=(22, 96, 34))
    for i in range(7):
        x0 = s * .04 + i * s * .92 / 7
        if i % 2: d.rectangle([x0, 0, x0 + s * .92 / 7, s], fill=None)
    # stumps
    for i in (-1, 0, 1):
        x = s / 2 + i * s * .09
        d.rounded_rectangle([x - s * .022, s * .2, x + s * .022, s * .78], radius=s * .01, fill=(246, 238, 214))
    d.rectangle([s / 2 - s * .13, s * .18, s / 2 + s * .13, s * .21], fill=(255, 196, 40))
    # bat, tilted
    bat = Image.new('RGBA', (s, s), (0, 0, 0, 0))
    bd = ImageDraw.Draw(bat)
    bd.rounded_rectangle([s * .45, s * .08, s * .55, s * .32], radius=s * .03, fill=(40, 40, 46))
    bd.rounded_rectangle([s * .39, s * .30, s * .61, s * .88], radius=s * .06, fill=(236, 200, 134))
    bd.line([(s * .5, s * .34), (s * .5, s * .84)], fill=(212, 172, 108), width=int(s * .012))
    bat = bat.rotate(-32, resample=Image.BICUBIC, center=(s / 2, s / 2))
    im.alpha_composite(bat)
    # ball
    r = s * .19; bx, by = s * .64, s * .66
    d = ImageDraw.Draw(im)
    d.ellipse([bx - r, by - r, bx + r, by + r], fill=(196, 20, 28))
    d.ellipse([bx - r * .8, by - r * .85, bx - r * .1, by - r * .2], fill=(228, 70, 70))
    d.arc([bx - r * .7, by - r * 1.3, bx + r * 1.9, by + r * 1.2], 150, 215, fill=(250, 244, 230), width=int(s * .016))
    # ring
    d.ellipse([s * .015, s * .015, s * .985, s * .985], outline=(255, 210, 60), width=int(s * .025))
    return im.resize((size, size), Image.LANCZOS)
for name, px_ in (('mdpi', 48), ('hdpi', 72), ('xhdpi', 96), ('xxhdpi', 144), ('xxxhdpi', 192)):
    icon(px_).save(f'{OUT}/ic_launcher-{name}.png')
    fgs = int(px_ * 2.25)
    fg = Image.new('RGB', (fgs, fgs), (0, 0, 0))
    ic = icon(int(fgs * 0.66)).convert('RGBA')
    fg.paste(ic, ((fgs - ic.width) // 2, (fgs - ic.height) // 2), ic)
    fg.save(f'{OUT}/ic_launcher_fg-{name}.png')
icon(512).save(OUT + '/icon-512.png')
