"""Generate the app icon (res/app.ico) for WiimoteAirMouse.

A dark rounded square with a blue-violet glow and a white Wii remote glyph.
Rendered at 4x and downsampled for clean edges.
"""
import os
from PIL import Image, ImageDraw

OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "res", "app.ico")
S = 1024  # supersampled canvas


def lerp(a, b, t):
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))


def rounded_mask(size, radius):
    m = Image.new("L", (size, size), 0)
    d = ImageDraw.Draw(m)
    d.rounded_rectangle([0, 0, size - 1, size - 1], radius=radius, fill=255)
    return m


def main():
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)

    # background: vertical gradient inside a rounded square
    bg = Image.new("RGB", (S, S))
    bd = ImageDraw.Draw(bg)
    top = (36, 42, 66)
    bot = (16, 18, 26)
    for y in range(S):
        bd.line([(0, y), (S, y)], fill=lerp(top, bot, y / S))
    img.paste(bg, (0, 0), rounded_mask(S, int(S * 0.22)))

    # soft accent glow behind the remote
    glow = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    gd = ImageDraw.Draw(glow)
    gd.ellipse([S * 0.12, S * 0.06, S * 0.88, S * 0.82], fill=(108, 140, 255, 70))
    glow = glow.filter(__import__("PIL.ImageFilter", fromlist=["ImageFilter"]).GaussianBlur(S * 0.09))
    img.alpha_composite(glow)

    # ---- Wii remote body (vertical rounded bar, slightly tilted)
    body_w, body_h = int(S * 0.30), int(S * 0.62)
    body = Image.new("RGBA", (body_w, body_h), (0, 0, 0, 0))
    bdd = ImageDraw.Draw(body)
    bdd.rounded_rectangle([0, 0, body_w - 1, body_h - 1], radius=int(body_w * 0.42), fill=(246, 248, 252, 255))

    # A button
    ax, ay, ar = body_w * 0.5, body_h * 0.215, body_w * 0.19
    bdd.ellipse([ax - ar, ay - ar, ax + ar, ay + ar], fill=(90, 120, 245, 255))
    bdd.ellipse([ax - ar * 0.62, ay - ar * 0.62, ax + ar * 0.62, ay + ar * 0.62], fill=(126, 152, 255, 255))

    # speaker holes
    for i in range(3):
        yy = body_h * 0.36 + i * body_w * 0.085
        bdd.ellipse([body_w * 0.30, yy, body_w * 0.42, yy + body_w * 0.12], fill=(206, 212, 224, 255))

    # d-pad cross
    cx, cy = body_w * 0.5, body_h * 0.62
    t = body_w * 0.10
    arm = body_w * 0.30
    bdd.rectangle([cx - t, cy - arm, cx + t, cy + arm], fill=(206, 212, 224, 255))
    bdd.rectangle([cx - arm, cy - t, cx + arm, cy + t], fill=(206, 212, 224, 255))

    # minus / plus hint at the bottom
    bdd.rounded_rectangle([body_w * 0.24, body_h * 0.845, body_w * 0.40, body_h * 0.875],
                          radius=int(body_w * 0.02), fill=(206, 212, 224, 255))
    bdd.rounded_rectangle([body_w * 0.60, body_h * 0.845, body_w * 0.76, body_h * 0.875],
                          radius=int(body_w * 0.02), fill=(206, 212, 224, 255))
    bdd.rounded_rectangle([body_w * 0.655, body_h * 0.818, body_w * 0.705, body_h * 0.902],
                          radius=int(body_w * 0.02), fill=(206, 212, 224, 255))

    body = body.rotate(-8, resample=Image.BICUBIC, expand=True)

    # drop shadow
    shadow = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    sd = ImageDraw.Draw(shadow)
    bx = (S - body.width) // 2
    by = int(S * 0.17)
    sd.rounded_rectangle([bx + 8, by + 18, bx + body.width + 8, by + body.height + 18],
                         radius=int(body.width * 0.42), fill=(0, 0, 0, 120))
    from PIL import ImageFilter
    shadow = shadow.filter(ImageFilter.GaussianBlur(S * 0.022))
    img.alpha_composite(shadow)

    img.alpha_composite(body, (bx, by))

    # subtle border
    d.rounded_rectangle([2, 2, S - 3, S - 3], radius=int(S * 0.22), outline=(60, 70, 100, 160), width=6)

    sizes = [(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)]
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    img.save(OUT, format="ICO", sizes=sizes)
    big = img.resize((256, 256), Image.LANCZOS)
    big.save(os.path.join(os.path.dirname(OUT), "app_256.png"))
    print("wrote", OUT, os.path.getsize(OUT), "bytes")


if __name__ == "__main__":
    main()
