# license:GPLv3+
# Copyright (c) 2026 Skitzelles - Visual Pinball for Xbox
# Draws the app's tiles: a steel ball above two flippers. python make_art.py <folder>
import sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

out = sys.argv[1]
S = 1200

def glow(size, centre, radius, colour, strength):
    y, x = np.mgrid[0:size[1], 0:size[0]]
    d = np.hypot(x - centre[0], y - centre[1]) / radius
    return np.clip(1 - d, 0, 1)[..., None] ** 2 * np.array(colour) * strength

def flipper(big, small, r1, r2, top, low):
    n = 2
    m = Image.new("L", (S * n, S * n))
    d = ImageDraw.Draw(m)
    a, b = np.array(big, float), np.array(small, float)
    v = (b - a) / np.hypot(*(b - a))
    side = np.array([-v[1], v[0]])
    d.polygon([tuple((p * n)) for p in (a + side * r1, b + side * r2, b - side * r2, a - side * r1)], fill=255)
    for c, r in ((a, r1), (b, r2)):
        d.ellipse([*( (c - r) * n), *((c + r) * n)], fill=255)
    m = m.resize((S, S), Image.LANCZOS)
    t = np.clip((np.mgrid[0:S, 0:S][0] - (a[1] - r1)) / (b[1] + r2 - a[1] + r1), 0, 1)[..., None]
    img = Image.fromarray((np.array(top) * (1 - t) + np.array(low) * t).astype("uint8")).convert("RGBA")
    img.putalpha(m)
    shade = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(shade)
    d.ellipse([a[0] - r1 * .42, a[1] - r1 * .42, a[0] + r1 * .42, a[1] + r1 * .42], fill=(255, 255, 255, 235))
    d.ellipse([a[0] - r1 * .2, a[1] - r1 * .2, a[0] + r1 * .2, a[1] + r1 * .2], fill=(60, 8, 36, 255))
    img.alpha_composite(shade)
    return img

def symbol():
    img = Image.new("RGBA", (S, S))
    for x in (1, -1):
        c = S / 2
        f = flipper((c - x * 400, 760), (c - x * 95, 965), 88, 46, (255, 92, 176), (196, 20, 104))
        blur = Image.new("RGBA", (S, S), (0, 0, 0, 0))
        blur.putalpha(f.getchannel("A").filter(ImageFilter.GaussianBlur(22)).point(lambda v: int(v * .6)))
        img.alpha_composite(blur, (0, 16))
        img.alpha_composite(f)
    # the ball: a lit sphere with a horizon reflected in it
    r, cx, cy = 285, S / 2, 395
    y, x = np.mgrid[0:S, 0:S]
    nx, ny = (x - cx) / r, (y - cy) / r
    d2 = nx ** 2 + ny ** 2
    nz = np.sqrt(np.clip(1 - d2, 0, 1))
    up = -2 * nz * ny          # where the mirror looks: up or down
    sky = np.clip(up * 1.1, 0, 1)[..., None]
    floor = np.clip(-up * 1.2, 0, 1)[..., None]
    col = np.array([128, 134, 150.]) * (1 - sky) * (1 - floor) + np.array([246, 248, 255.]) * sky + np.array([46, 34, 58.]) * floor
    col += np.exp(-((ny - .72) ** 2 * 60 + nx ** 2 * 5))[..., None] * np.array([255, 60, 150.]) * .75   # the flippers' colour
    col *= (.42 + .58 * nz[..., None] ** .6)
    col += np.exp(-((nx + .34) ** 2 + (ny + .42) ** 2) * 34)[..., None] * 255                            # the lamp
    alpha = np.clip((1 - np.sqrt(d2)) * r + .5, 0, 1) * 255
    ball = Image.fromarray(np.dstack([np.clip(col, 0, 255), alpha]).astype("uint8"), "RGBA")
    img.alpha_composite(ball)
    return img

art = symbol()
def tile(name, w, h, part):
    n = 4
    W, H = w * n, h * n
    t = np.mgrid[0:H, 0:W][0][..., None] / H
    bg = np.array([22, 20, 34.]) * (1 - t) + np.array([8, 8, 14.]) * t
    bg = bg + glow((W, H), (W / 2, H * .42), H * .75, (120, 40, 110), .55)
    img = Image.fromarray(np.clip(bg, 0, 255).astype("uint8")).convert("RGBA")
    s = int(H * part)
    a = art.resize((s, s), Image.LANCZOS)
    img.alpha_composite(a, ((W - s) // 2, (H - s) // 2))
    img.convert("RGB").resize((w, h), Image.LANCZOS).save(f"{out}/{name}.png")

tile("Square150x150Logo", 300, 300, .84)
tile("Square44x44Logo", 88, 88, .94)
tile("StoreLogo", 100, 100, .92)
tile("Wide310x150Logo", 620, 300, .88)
tile("SplashScreen", 1240, 600, .8)
