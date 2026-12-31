"""Turns the line icons of the mockup (its HTML screens, inline SVG, 24 x 24 view box)
into the 64 x 64 TGA images the RmlUi DX11 backend can load (uncompressed 32-bit, top-left).

Only what the mockup uses is supported: <path> (M L H V C S A Z, absolute and relative),
<circle> and <rect>, stroked or filled. Drawn 16 times larger, then scaled down (smooth edges).

Usage:
  python scripts/svg_icons.py sheet <out.png>      contact sheet of every icon, numbered
  python scripts/svg_icons.py export <names.txt>   writes assets/icons/<name>.tga (+ -dark)
names.txt: one line per icon to keep, "<number> <name>" (numbers from the sheet).
Icons the mockup does not draw (EXTRA below) are drawn here in the same style (24 x 24 view
box, 2-unit round strokes), so the whole set looks the same. They are Hurbex's own work.

The mockup files (design/ecrans) stay on the owner's PC and are not in the repository: the
icons in assets/icons are the reference. Without the mockup, this script cannot rebuild them.
"""
import glob
import math
import os
import re
import sys

from PIL import Image, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SCALE = 16          # supersampling: a 24-unit view box becomes 384 px
SIZE = 64           # final image size
LIGHT = (242, 242, 242)
DARK = (10, 10, 10)


STROKE_HEAD = 'viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"'
FILL_HEAD = 'viewBox="0 0 24 24" fill="currentColor"'
EXTRA = {
    'star': (STROKE_HEAD, '<path d="M12 3l2.7 5.6 6.1.9-4.4 4.3 1 6.1L12 17l-5.4 2.9 1-6.1-4.4-4.3 6.1-.9z"/>'),
    'star-full': (FILL_HEAD, '<path d="M12 3l2.7 5.6 6.1.9-4.4 4.3 1 6.1L12 17l-5.4 2.9 1-6.1-4.4-4.3 6.1-.9z"/>'),
    'gamepad': (STROKE_HEAD, '<path d="M7 8h10a5 5 0 015 5v1a3 3 0 01-5.4 1.8L15 14H9l-1.6 1.8A3 3 0 012 14v-1a5 5 0 015-5zM8 10v4M6 12h4"/>'
                             '<circle cx="16" cy="11" r=".6"/><circle cx="18" cy="13" r=".6"/>'),
    'save': (STROKE_HEAD, '<path d="M5 3h11l3 3v15H5zM8 3v5h7V3M8 21v-7h8v7"/>'),
    'restore': (STROKE_HEAD, '<path d="M3 12a9 9 0 103-6.7L3 8M3 3v5h5"/>'),
    'trophy': (STROKE_HEAD, '<path d="M8 4h8v5a4 4 0 01-8 0zM8 6H5a3 3 0 003 4M16 6h3a3 3 0 01-3 4M12 13v4M8 21h8M10 17h4v4h-4z"/>'),
    'medal': (STROKE_HEAD, '<path d="M8 3l4 6 4-6M12 21a6 6 0 100-12 6 6 0 000 12z"/>'),
    'locked': (STROKE_HEAD, '<path d="M6 11h12v10H6zM8 11V7a4 4 0 018 0v4"/>'),
    'sound-off': (STROKE_HEAD, '<path d="M11 5L6 9H3v6h3l5 4zM16 9l6 6M22 9l-6 6"/>'),
    'wrench': (STROKE_HEAD, '<path d="M14.7 6.3a4 4 0 00-5.4 5.4L3 18l3 3 6.3-6.3a4 4 0 005.4-5.4l-2.6 2.6-2.4-.6-.6-2.4z"/>'),
    'clock': (STROKE_HEAD, '<path d="M12 21a9 9 0 100-18 9 9 0 000 18zM12 7v5l3 2"/>'),
    'note': (STROKE_HEAD, '<path d="M4 20h4L19 9l-4-4L4 16zM13 7l4 4"/>'),
    'heart-full': (FILL_HEAD, '<path d="M12 21s-8-5-8-11a4.5 4.5 0 018-3 4.5 4.5 0 018 3c0 6-8 11-8 11z"/>'),
    'shelf': (STROKE_HEAD, '<path d="M4 4h4v16H4zM12 4v16M16 4v16M20 4v16"/>'),
    'chevron-down': (STROKE_HEAD, '<path d="M6 9l6 6 6-6"/>'),
    'moon': (STROKE_HEAD, '<path d="M21 12.8A9 9 0 1111.2 3a7 7 0 009.8 9.8z"/>'),
    'sun': (STROKE_HEAD, '<circle cx="12" cy="12" r="4"/><path d="M12 2v2M12 20v2M4.9 4.9l1.4 1.4M17.7 17.7l1.4 1.4M2 12h2M20 12h2M4.9 19.1l1.4-1.4M17.7 6.3l1.4-1.4"/>'),
    'mail': (STROKE_HEAD, '<path d="M3 6h18v13H3zM3 7l9 7 9-7"/>'),
    'more': (FILL_HEAD, '<circle cx="5" cy="12" r="2"/><circle cx="12" cy="12" r="2"/><circle cx="19" cy="12" r="2"/>'),
    'block': (STROKE_HEAD, '<path d="M12 21a9 9 0 100-18 9 9 0 000 18zM5.6 5.6l12.8 12.8"/>'),
    # The logo of Discord, a trademark of Discord Inc.: only on the buttons that lead to Discord,
    # never redrawn nor recoloured. fill="hole" cuts the eyes out.
    'discord': (FILL_HEAD, '<path d="'
                         'M20.317 4.3698a19.7913 19.7913 0 0 0 -4.8851-1.5152.0741.0741 0 0 0 '
                         '-.0785.0371c-.211.3753-.4447.8648-.6083 1.2495-1.8447-.2762-3.68-.2762-5.4868 '
                         '0-.1636-.3933-.4058-.8742-.6177-1.2495a.077.077 0 0 0 -.0785-.037 19.7363 19.7363 0 0 0 -4.8852 '
                         '1.515.0699.0699 0 0 0 -.0321.0277C.5334 9.0458-.319 13.5799.0992 18.0578a.0824.0824 0 0 0 '
                         '.0312.0561c2.0528 1.5076 4.0413 2.4228 5.9929 3.0294a.0777.0777 0 0 0 '
                         '.0842-.0276c.4616-.6304.8731-1.2952 1.226-1.9942a.076.076 0 0 0 '
                         '-.0416-.1057c-.6528-.2476-1.2743-.5495-1.8722-.8923a.077.077 0 0 1 '
                         '-.0076-.1277c.1258-.0943.2517-.1923.3718-.2914a.0743.0743 0 0 1 .0776-.0105c3.9278 1.7933 8.18 '
                         '1.7933 12.0614 0a.0739.0739 0 0 1 .0785.0095c.1202.099.246.1981.3728.2924a.077.077 0 0 1 '
                         '-.0066.1276 12.2986 12.2986 0 0 1 -1.873.8914.0766.0766 0 0 0 -.0407.1067c.3604.698.7719 1.3628 '
                         '1.225 1.9932a.076.076 0 0 0 .0842.0286c1.961-.6067 3.9495-1.5219 6.0023-3.0294a.077.077 0 0 0 '
                         '.0313-.0552c.5004-5.177-.8382-9.6739-3.5485-13.6604a.061.061 0 0 0 -.0312-.0286z'
                         '"/><path fill="hole" d="M8.02 15.3312c-1.1825 0-2.1569-1.0857-2.1569-2.419 0-1.3332.9555-2.4189 2.157-2.4189 1.2108 0 2.1757 1.0952 2.1568 2.419 0 1.3332-.9555 2.4189-2.1569 2.4189z'
                         'M15.9948 15.3312c-1.1825 0-2.1569-1.0857-2.1569-2.419 0-1.3332.9554-2.4189 2.1569-2.4189 1.2108 0 2.1757 1.0952 2.1568 2.419 0 1.3332-.946 2.4189-2.1568 2.4189z"/>'),
    # The four PlayStation face button symbols (shortcut hints when a PlayStation controller is used).
    'ps-cross': (STROKE_HEAD, '<path d="M6 6l12 12M18 6L6 18"/>'),
    'ps-circle': (STROKE_HEAD, '<circle cx="12" cy="12" r="7"/>'),
    'ps-square': (STROKE_HEAD, '<rect x="5.5" y="5.5" width="13" height="13"/>'),
    'ps-triangle': (STROKE_HEAD, '<path d="M12 5l7.5 13h-15z"/>'),
}


def collect():
    """Unique <svg> elements of the mockup, in the order they appear."""
    seen, icons = set(), []
    for path in sorted(glob.glob(os.path.join(ROOT, 'design', 'ecrans', '*.dc.html'))):
        text = open(path, encoding='utf-8').read()
        for m in re.finditer(r'<svg([^>]*)>(.*?)</svg>', text, re.S):
            body = re.sub(r'\s+', ' ', m.group(2)).strip()
            if '{{' in body or body in seen:
                continue  # template values are not real icons
            seen.add(body)
            icons.append((m.group(1), body, os.path.basename(path)))
    return icons


def attr(text, name, default=None):
    m = re.search(r'\b' + name + r'="([^"]*)"', text)
    return m.group(1) if m else default


def arc_points(x1, y1, rx, ry, phi, large, sweep, x2, y2):
    """Endpoint arc (SVG "A") to a list of points (SVG 1.1 implementation notes, F.6.5)."""
    if rx == 0 or ry == 0:
        return [(x2, y2)]
    phi = math.radians(phi)
    cp, sp = math.cos(phi), math.sin(phi)
    dx, dy = (x1 - x2) / 2, (y1 - y2) / 2
    x1p, y1p = cp * dx + sp * dy, -sp * dx + cp * dy
    rx, ry = abs(rx), abs(ry)
    lam = (x1p ** 2) / (rx ** 2) + (y1p ** 2) / (ry ** 2)
    if lam > 1:
        rx, ry = rx * math.sqrt(lam), ry * math.sqrt(lam)
    num = rx ** 2 * ry ** 2 - rx ** 2 * y1p ** 2 - ry ** 2 * x1p ** 2
    den = rx ** 2 * y1p ** 2 + ry ** 2 * x1p ** 2
    coef = math.sqrt(max(0.0, num / den)) if den else 0.0
    if large == sweep:
        coef = -coef
    cxp, cyp = coef * rx * y1p / ry, -coef * ry * x1p / rx
    cx = cp * cxp - sp * cyp + (x1 + x2) / 2
    cy = sp * cxp + cp * cyp + (y1 + y2) / 2

    def angle(ux, uy, vx, vy):
        a = math.atan2(ux * vy - uy * vx, ux * vx + uy * vy)
        return a

    t1 = angle(1, 0, (x1p - cxp) / rx, (y1p - cyp) / ry)
    dt = angle((x1p - cxp) / rx, (y1p - cyp) / ry, (-x1p - cxp) / rx, (-y1p - cyp) / ry)
    if not sweep and dt > 0:
        dt -= 2 * math.pi
    elif sweep and dt < 0:
        dt += 2 * math.pi
    steps = max(8, int(abs(dt) * 12))
    pts = []
    for i in range(1, steps + 1):
        t = t1 + dt * i / steps
        x, y = rx * math.cos(t), ry * math.sin(t)
        pts.append((cp * x - sp * y + cx, sp * x + cp * y + cy))
    return pts


def path_polylines(d):
    """Path data to a list of (points, closed) polylines."""
    tokens = re.findall(r'[MmLlHhVvCcSsAaZzQqTt]|-?(?:\d+\.?\d*|\.\d+)(?:e-?\d+)?', d)
    lines, cur, x, y, sx, sy = [], [], 0.0, 0.0, 0.0, 0.0
    cmd, i, last_ctrl = None, 0, None

    def num():
        nonlocal i
        v = float(tokens[i])
        i += 1
        return v

    def flag():
        # Arc flags may be written without separators ("a2 2 0 012 2").
        nonlocal i
        t = tokens[i]
        if len(t) > 1 and t[0] in '01' and not t.startswith('0.'):
            tokens[i] = t[1:]
            return int(t[0])
        i += 1
        return int(float(t))

    while i < len(tokens):
        if re.match(r'[A-Za-z]', tokens[i]):
            cmd = tokens[i]
            i += 1
            if cmd in 'Zz':
                if cur:
                    lines.append((cur, True))
                cur, x, y = [], sx, sy
                continue
        rel = cmd.islower()
        c = cmd.upper()
        if c == 'M':
            if cur:
                lines.append((cur, False))
            nx, ny = num(), num()
            x, y = (x + nx, y + ny) if rel else (nx, ny)
            sx, sy, cur = x, y, [(x, y)]
            cmd = 'l' if rel else 'L'
        elif c == 'L':
            nx, ny = num(), num()
            x, y = (x + nx, y + ny) if rel else (nx, ny)
            cur.append((x, y))
        elif c == 'H':
            nx = num()
            x = x + nx if rel else nx
            cur.append((x, y))
        elif c == 'V':
            ny = num()
            y = y + ny if rel else ny
            cur.append((x, y))
        elif c in 'CS':
            if c == 'C':
                x1, y1 = num(), num()
                if rel:
                    x1, y1 = x + x1, y + y1
            else:
                x1, y1 = (2 * x - last_ctrl[0], 2 * y - last_ctrl[1]) if last_ctrl else (x, y)
            x2, y2, ex, ey = num(), num(), num(), num()
            if rel:
                x2, y2, ex, ey = x + x2, y + y2, x + ex, y + ey
            for k in range(1, 17):
                t = k / 16
                a, b, cc, dd = (1 - t) ** 3, 3 * (1 - t) ** 2 * t, 3 * (1 - t) * t ** 2, t ** 3
                cur.append((a * x + b * x1 + cc * x2 + dd * ex, a * y + b * y1 + cc * y2 + dd * ey))
            last_ctrl = (x2, y2)
            x, y = ex, ey
            continue
        elif c == 'A':
            rx, ry, phi = num(), num(), num()
            large, sweep = flag(), flag()
            ex, ey = num(), num()
            if rel:
                ex, ey = x + ex, y + ey
            cur.extend(arc_points(x, y, rx, ry, phi, large, sweep, ex, ey))
            x, y = ex, ey
        else:
            raise ValueError('path command not supported: ' + cmd)
        last_ctrl = None
    if cur:
        lines.append((cur, False))
    return lines


def render(head, body, colour):
    big = SCALE * 24
    img = Image.new('RGBA', (big, big), (0, 0, 0, 0))
    draw = ImageDraw.Draw(img)
    base_stroke = float(attr(head, 'stroke-width', '2'))
    base_fill = attr(head, 'fill', 'none')
    for m in re.finditer(r'<(path|circle|rect)([^>]*)/?>', body):
        kind, a = m.group(1), m.group(2)
        fill = attr(a, 'fill', base_fill)
        stroke = attr(a, 'stroke', None if base_fill != 'none' else 'currentColor')
        width = float(attr(a, 'stroke-width', str(base_stroke))) * SCALE
        if kind == 'path':
            polys = path_polylines(attr(a, 'd', ''))
        elif kind == 'circle':
            cx, cy, r = (float(attr(a, k, '0')) for k in ('cx', 'cy', 'r'))
            polys = [([(cx + r * math.cos(t / 48 * 2 * math.pi), cy + r * math.sin(t / 48 * 2 * math.pi))
                       for t in range(48)], True)]
        else:
            rx, ry = float(attr(a, 'x', '0')), float(attr(a, 'y', '0'))
            w, h = float(attr(a, 'width', '0')), float(attr(a, 'height', '0'))
            polys = [([(rx, ry), (rx + w, ry), (rx + w, ry + h), (rx, ry + h)], True)]
        for pts, closed in polys:
            p = [(px * SCALE, py * SCALE) for px, py in pts]
            if fill not in (None, 'none') and len(p) > 2:
                draw.polygon(p, fill=(0, 0, 0, 0) if fill == 'hole' else colour + (255,))
            if stroke not in (None, 'none') and fill in (None, 'none'):
                seq = p + ([p[0]] if closed else [])
                for (ax, ay), (bx, by) in zip(seq, seq[1:]):
                    draw.line([(ax, ay), (bx, by)], fill=colour + (255,), width=int(width))
                rad = width / 2
                for (px, py) in seq:  # round caps and joins
                    draw.ellipse([px - rad, py - rad, px + rad, py + rad], fill=colour + (255,))
    return img.resize((SIZE, SIZE), Image.LANCZOS)


def save_tga(img, path):
    """Uncompressed 32-bit TGA, origin top-left (bit 5), what the DX11 backend reads."""
    w, h = img.size
    header = bytes([0, 0, 2]) + bytes(9) + w.to_bytes(2, 'little') + h.to_bytes(2, 'little') + bytes([32, 0x28])
    pixels = bytearray()
    for r, g, b, a in img.getdata():
        pixels += bytes([b, g, r, a])
    with open(path, 'wb') as f:
        f.write(header + pixels)


def main():
    icons = collect()
    if sys.argv[1] == 'sheet':
        cols, cell = 10, 96
        rows = (len(icons) + cols - 1) // cols
        sheet = Image.new('RGB', (cols * cell, rows * cell), (30, 30, 30))
        d = ImageDraw.Draw(sheet)
        for n, (head, body, _) in enumerate(icons):
            x, y = (n % cols) * cell, (n // cols) * cell
            sheet.paste(render(head, body, LIGHT), (x + 16, y + 8), render(head, body, LIGHT))
            d.text((x + 4, y + 78), str(n), fill=(255, 200, 0))
        sheet.save(sys.argv[2])
        print(len(icons), 'icons')
    elif sys.argv[1] == 'export':
        out = os.path.join(ROOT, 'assets', 'icons')
        wanted = []
        for line in open(sys.argv[2], encoding='utf-8'):
            if line.strip() and not line.startswith('#'):
                n, name = line.split()
                wanted.append((name, icons[int(n)][0], icons[int(n)][1]))
        wanted += [(name, head, body) for name, (head, body) in EXTRA.items()]
        for name, head, body in wanted:
            save_tga(render(head, body, LIGHT), os.path.join(out, name + '.tga'))
            save_tga(render(head, body, DARK), os.path.join(out, name + '-dark.tga'))
        print(len(wanted), 'icons exported (light and dark)')


if __name__ == '__main__':
    main()
