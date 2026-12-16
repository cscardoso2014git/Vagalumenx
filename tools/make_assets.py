#!/usr/bin/env python3
"""Extrai as 3 imagens do Vagalume.html e gera os assets do port para Switch.

Formato .rgba: uint32 largura, uint32 altura (little-endian) + pixels RGBA8.
Tudo e' pre-renderizado em 1280x720 (tela do Switch), escala 1.5x do original.
"""
import re, base64, io, os, struct, math
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "Vagalume.html")
OUT = os.path.join(HERE, "..", "romfs")
ICON = os.path.join(HERE, "..", "icon.jpg")
os.makedirs(OUT, exist_ok=True)
SS = 4  # supersampling p/ bordas suaves
W, H = 1280, 720

def save_rgba(name, img):
    arr = np.array(img.convert("RGBA"), dtype=np.uint8)
    h, w, _ = arr.shape
    with open(os.path.join(OUT, name), "wb") as f:
        f.write(struct.pack("<II", w, h))
        f.write(arr.tobytes())
    print(f"  {name}: {w}x{h}")

def photo(var):
    s = open(SRC, encoding="utf-8").read()
    m = re.search(r'var %s=new Image\(\);%s\.src="data:image/jpeg;base64,([^"]+)"' % (var, var), s)
    return Image.open(io.BytesIO(base64.b64decode(m.group(1)))).convert("RGB")

def circle_sprite(ph, size, r, ring_w, ring_rgb):
    big = size * SS
    c = big / 2
    d_ph = int(round(2 * r * SS))
    canvas = Image.new("RGBA", (big, big), (0, 0, 0, 0))
    off = int(round(c - d_ph / 2))
    canvas.paste(ph.resize((d_ph, d_ph), Image.LANCZOS).convert("RGBA"), (off, off))
    arr = np.array(canvas)
    yy, xx = np.mgrid[0:big, 0:big]
    d = np.hypot(xx + .5 - c, yy + .5 - c)
    arr[..., 3] = np.where(d <= r * SS, 255, 0)
    ring = np.abs(d - r * SS) <= ring_w * SS / 2
    arr[ring, :3] = ring_rgb
    arr[ring, 3] = 255
    return Image.fromarray(arr, "RGBA").resize((size, size), Image.LANCZOS)

def glow(rgb, a0, size=128):
    c = size / 2
    yy, xx = np.mgrid[0:size, 0:size]
    d = np.hypot(xx + .5 - c, yy + .5 - c) / c
    a = np.clip(a0 * (1 - d), 0, 1)
    arr = np.zeros((size, size, 4), np.uint8)
    arr[..., :3] = rgb
    arr[..., 3] = (a * 255).astype(np.uint8)
    return Image.fromarray(arr, "RGBA")

def dot(size=64):
    c = size / 2
    yy, xx = np.mgrid[0:size, 0:size]
    d = np.hypot(xx + .5 - c, yy + .5 - c)
    arr = np.full((size, size, 4), 255, np.uint8)
    arr[..., 3] = (np.clip(c - d + .5, 0, 1) * 255).astype(np.uint8)
    return Image.fromarray(arr, "RGBA")

def heart(height=40, rgb=(255, 244, 220)):
    n = 64 * SS
    j, i = np.mgrid[0:n, 0:n]
    x = (i / n - .5) * 2.8
    y = (.5 - j / n) * 2.8 + .1
    inside = (x * x + y * y - 1) ** 3 - x * x * y ** 3 <= 0
    arr = np.zeros((n, n, 4), np.uint8)
    arr[..., :3] = rgb
    arr[..., 3] = inside * 255
    ys, xs = np.where(inside)
    img = Image.fromarray(arr, "RGBA").crop((xs.min(), ys.min(), xs.max() + 1, ys.max() + 1))
    w = int(round(height * img.width / img.height))
    return img.resize((w, height), Image.LANCZOS)

def background():
    top = np.array([0x2b, 0x1b, 0x3d], float)
    bot = np.array([0x5a, 0x2d, 0x5e], float)
    t = np.linspace(0, 1, H)[:, None, None]
    col = (top * (1 - t) + bot * t) * np.ones((1, W, 1))
    base = Image.fromarray(col.astype(np.uint8), "RGB").convert("RGBA")
    # silhueta (mesma formula do original, escala 1.5)
    from PIL import ImageDraw
    m = Image.new("L", (W * SS, H * SS), 0)
    pts = [(0, H), (0, H - 60)]
    for x in range(0, W + 1, 45):
        pts.append((x, H - 60 - 27 * abs(math.sin(x / 1.5 * .05))))
    pts.append((W, H - 60 - 27 * abs(math.sin(W / 1.5 * .05))))
    pts.append((W, H))
    ImageDraw.Draw(m).polygon([(px * SS, py * SS) for px, py in pts], fill=255)
    m = m.resize((W, H), Image.LANCZOS)
    sil = Image.new("RGBA", (W, H), (0x1d, 0x10, 0x30, 255))
    base.paste(sil, (0, 0), m)
    return base

print("Gerando assets em", os.path.abspath(OUT))
face, girl, me = photo("face"), photo("girl"), photo("me")
S = 1.5
player = circle_sprite(face, 120, 35 * S, 4 * S, (255, 209, 102))
save_rgba("player.rgba", player)
save_rgba("good.rgba", circle_sprite(girl, 72, 20 * S, 3 * S, (255, 209, 102)))
save_rgba("wasp.rgba", circle_sprite(me, 72, 20 * S, 4 * S, (255, 107, 107)))
save_rgba("glow_gold.rgba", glow((255, 209, 102), .95))
save_rgba("glow_red.rgba", glow((255, 107, 107), .70))
save_rgba("dot.rgba", dot())
save_rgba("heart.rgba", heart())
bg = background()
save_rgba("bg.rgba", bg)

# icone do .nro (256x256 JPEG)
ic = bg.resize((256, 256), Image.LANCZOS).convert("RGBA")
ic.alpha_composite(circle_sprite(face, 256, 104, 12, (255, 209, 102)))
ic.convert("RGB").save(ICON, quality=92)
print("  icon.jpg: 256x256")
