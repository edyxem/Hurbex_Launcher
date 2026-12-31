"""Draws the two pre-drawn images of the home screen (run: python scripts/make_ui_images.py).

Why images and not CSS gradients: on a modest graphics chip (Intel UHD 600) a full-screen
radial gradient and a blurred box-shadow are computed again for every pixel at every frame,
which halved the frame rate (bench/README.md). A small texture stretched by the GPU costs
almost nothing. The RmlUi DX11 backend reads uncompressed 32-bit TGA only.

- ambient-vignette.tga: black, transparent in the middle, the same stops as the former
  radial-gradient(ellipse farthest-corner at 55% 42%, transparent 0%, #000000b4 55%, #000 100%).
- card-shadow.tga: a soft black ellipse under the selected card (former box-shadow #0008 0 18dp 40dp).
- scanlines.tga: dark lines one row out of two, like an old TV (retro mode, Konami code).
- card-glass.tga: what lies over a carousel card, in one picture: the shade at the bottom
  (former vertical-gradient(#00000000 #000000a6)) and the diagonal glass reflection (former
  linear-gradient(115deg, #ffffff00 38%, #ffffff33 46%, #ffffff0a 52%, #ffffff00 57%)), with the
  card's rounded corners. Two gradients on every card halved the frame rate on a full screen.
- card-gloss.tga: the glass reflection alone, for the grid tiles (same gradient, 5:7 tile).
- backdrop-shade.tga: everything that darkens the game's banner behind Home (mockup screen
  LogoKeyArt), in one picture: the banner at 72 %, the shade from the left (under the sheet)
  linear-gradient(90deg, #000000c7 0, #0000006b 26%, transparent 52%) and from the bottom (under
  the hints) linear-gradient(transparent 62%, #000000a6), then the vignette. Drawn as four layers,
  they cost a third of the frames on a full screen (bench/README.md).
- game-spine.tga: what makes a flat strip look like the side of a new game case (Shelf view): the
  reflection of its plastic and the light on its edges.
Made by the Hurbex project: same licence as the code (MIT).
"""
import math
import os
import struct

HERE = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'assets', 'images')


def write_tga(path, width, height, alpha_of):
    """Black pixels; alpha_of(x, y) gives 0-255. Top-left origin (descriptor bit 5) + 8 alpha bits."""
    header = struct.pack('<BBBHHBHHHHBB', 0, 0, 2, 0, 0, 0, 0, 0, width, height, 32, 0x28)
    pixels = bytearray()
    for y in range(height):
        for x in range(width):
            pixels += bytes((0, 0, 0, max(0, min(255, int(round(alpha_of(x, y)))))))
    with open(path, 'wb') as f:
        f.write(header + pixels)


VIGNETTE_CENTRE = (0.55, 0.42)


def vignette_alpha(u, v):
    """Alpha 0-255 of the vignette at (u, v), in 0-1 of the window (stays right when stretched)."""
    cx, cy = VIGNETTE_CENTRE
    # farthest-corner ellipse, in "fraction of the width / height" units
    rx = max(cx, 1 - cx) * math.sqrt(2)
    ry = max(cy, 1 - cy) * math.sqrt(2)
    d = math.hypot((u - cx) / rx, (v - cy) / ry)
    if d <= 0.55:
        return 180 * d / 0.55
    return 180 + (255 - 180) * min(1.0, (d - 0.55) / 0.45)


def vignette(width=320, height=200):
    bayer = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]  # dither: no visible bands

    def alpha(x, y):
        return vignette_alpha((x + 0.5) / width, (y + 0.5) / height) + (bayer[y % 4][x % 4] / 16 - 0.5)

    write_tga(os.path.join(HERE, 'ambient-vignette.tga'), width, height, alpha)


def card_shadow(width=128, height=56):
    def alpha(x, y):
        u = (x + 0.5) / width * 2 - 1
        v = (y + 0.5) / height * 2 - 1
        d2 = u * u + v * v
        # gaussian-like falloff that reaches exactly 0 at the border
        return 136 * max(0.0, (math.exp(-3 * d2) - math.exp(-3)) / (1 - math.exp(-3)))

    write_tga(os.path.join(HERE, 'card-shadow.tga'), width, height, alpha)


def write_tga_rgba(path, width, height, rgba_of):
    """rgba_of(x, y) gives (r, g, b, a) 0-255, straight alpha (the renderer premultiplies)."""
    header = struct.pack('<BBBHHBHHHHBB', 0, 0, 2, 0, 0, 0, 0, 0, width, height, 32, 0x28)
    pixels = bytearray()
    for y in range(height):
        for x in range(width):
            r, g, b, a = (max(0, min(255, int(round(c)))) for c in rgba_of(x, y))
            pixels += bytes((b, g, r, a))
    with open(path, 'wb') as f:
        f.write(header + pixels)


def gloss_alpha(u, v, width, height, angle=115.0):
    """The CSS linear-gradient(115deg, ...) of the gloss at (u, v) in 0-1 of a width x height box."""
    a = math.radians(angle)
    dx, dy = math.sin(a), -math.cos(a)
    length = abs(width * dx) + abs(height * dy)
    t = 0.5 + ((u - 0.5) * width * dx + (v - 0.5) * height * dy) / length
    stops = [(0.38, 0), (0.46, 0x33), (0.52, 0x0a), (0.57, 0)]
    if t <= stops[0][0] or t >= stops[-1][0]:
        return 0.0
    for (t0, a0), (t1, a1) in zip(stops, stops[1:]):
        if t0 <= t <= t1:
            return a0 + (a1 - a0) * (t - t0) / (t1 - t0)
    return 0.0


def corner_cover(x, y, width, height, radius):
    """1 inside a rounded rectangle, 0 outside, soft on the edge (2x2 samples)."""
    inside = 0
    for sx in (0.25, 0.75):
        for sy in (0.25, 0.75):
            px, py = x + sx, y + sy
            cx = min(max(px, radius), width - radius)
            cy = min(max(py, radius), height - radius)
            inside += (px - cx) ** 2 + (py - cy) ** 2 <= radius * radius
    return inside / 4


def card_glass(width=250, height=350, radius=15):
    def rgba(x, y):
        u = (x + 0.5) / width
        v = (y + 0.5) / height
        shade = 0xa6 * v / 255           # black, darker toward the bottom
        gloss = gloss_alpha(u, v, width, height) / 255  # white band
        out = gloss + shade * (1 - gloss)  # white over black
        white = 255 * gloss / out if out > 0 else 0
        return white, white, white, 255 * out * corner_cover(x, y, width, height, radius)

    write_tga_rgba(os.path.join(HERE, 'card-glass.tga'), width, height, rgba)


def card_gloss(width=136, height=190, radius=11):
    def rgba(x, y):
        a = gloss_alpha((x + 0.5) / width, (y + 0.5) / height, width, height)
        return 255, 255, 255, a * corner_cover(x, y, width, height, radius)

    write_tga_rgba(os.path.join(HERE, 'card-gloss.tga'), width, height, rgba)


BACKDROP_OPACITY = 0.72  # the banner behind Home: seen, but quieter than the covers


def backdrop_shade(width=320, height=200):
    """Everything over the banner, in one picture: the banner dimmed to 72 %, the shade from the
    left and from the bottom (itself at 72 %, as when it lay inside the banner's layer), then the
    vignette. One full-screen layer instead of four (bench/README.md)."""
    bayer = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]  # dither: no visible bands

    def alpha(x, y):
        u = (x + 0.5) / width
        v = (y + 0.5) / height
        if u <= 0.26:
            left = 0.78 + (0.42 - 0.78) * u / 0.26
        elif u <= 0.52:
            left = 0.42 * (0.52 - u) / 0.26
        else:
            left = 0.0
        bottom = 0.65 * max(0.0, (v - 0.62) / 0.38)
        shade = 1 - (1 - left) * (1 - bottom)  # one layer over the other
        # What is left of the banner: dimmed, under the shade, under the vignette.
        keep = BACKDROP_OPACITY * (1 - BACKDROP_OPACITY * shade) * (1 - vignette_alpha(u, v) / 255)
        return (1 - keep) * 255 + (bayer[y % 4][x % 4] / 16 - 0.5)

    write_tga(os.path.join(HERE, 'backdrop-shade.tga'), width, height, alpha)


def over(layers):
    """Layers of (grey 0-1, alpha 0-1), the last one on top, in one straight-alpha pixel."""
    grey, alpha = 0.0, 0.0
    for g, a in layers:
        out = a + alpha * (1 - a)
        grey = (g * a + grey * alpha * (1 - a)) / out if out > 0 else 0.0
        alpha = out
    return grey, alpha


def game_spine(width=92, height=672, radius=8):
    def rgba(x, y):
        u = (x + 0.5) / width
        v = (y + 0.5) / height
        layers = [(0.0, 0.30 * max(0.0, (u - 0.62) / 0.38) ** 1.5)]  # the side away from the light
        if 0.09 < u < 0.40:
            layers.append((1.0, 0.17 - 0.13 * v))  # the plastic: a reflection with a sharp edge
        if x < 2:
            layers.append((1.0, 0.42 - 0.24 * v))  # the light caught by the edge
        if y < 2:
            layers.append((1.0, 0.30))
        grey, alpha = over(layers)
        return 255 * grey, 255 * grey, 255 * grey, 255 * alpha * corner_cover(x, y, width, height, radius)

    write_tga_rgba(os.path.join(HERE, 'game-spine.tga'), width, height, rgba)


def scanlines(width=4, height=400):
    write_tga(os.path.join(HERE, 'scanlines.tga'), width, height, lambda x, y: 90 if y % 2 == 0 else 0)


if __name__ == '__main__':
    vignette()
    card_shadow()
    scanlines()
    card_glass()
    card_gloss()
    backdrop_shade()
    game_spine()
    print('ok')
