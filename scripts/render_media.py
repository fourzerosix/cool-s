#!/usr/bin/env python3
"""Render README and website images from the real program. Needs Pillow and a C compiler.

    python scripts/render_media.py            # everything, into assets/images
    python scripts/render_media.py --sheet    # one contact sheet of all effects, for a quick look

It builds src/cool-s.c as a shared library and draws the character grid itself, so
the pictures are exactly what a truecolor terminal shows, without a screen recorder.
"""
import argparse
import ctypes as C
import subprocess
import tempfile
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "assets" / "images"
CW, CH = 8, 16                       # pixels per character cell
BG = (11, 11, 16)
NOBG = 0xFF000000
FONTS = ("DejaVuSansMono.ttf", "/System/Library/Fonts/Menlo.ttc", "LiberationMono-Regular.ttf")


class Cell(C.Structure):
    _fields_ = [("ch", C.c_uint32), ("fg", C.c_uint32), ("bg", C.c_uint32)]


def load():
    lib = Path(tempfile.mkdtemp()) / "libcools.so"
    subprocess.run(["cc", "-O2", "-shared", "-fPIC", "-DCOOL_S_LIB", "-o", str(lib), str(ROOT / "src/cool-s.c"), "-lm"], check=True)
    so = C.CDLL(str(lib))
    so.cs_cells.restype = C.POINTER(Cell)
    so.cs_name.restype = so.cs_tag.restype = C.c_char_p
    so.cs_frame.argtypes = so.cs_scale.argtypes = [C.c_float]
    so.cs_pointer.argtypes = [C.c_float, C.c_float, C.c_int]
    return so


def font(size):
    for name in FONTS:
        try:
            return ImageFont.truetype(name, size)
        except OSError:
            pass
    raise SystemExit("No monospace font found; edit FONTS in this script")


class Screen:
    """Runs the program at one size and turns frames into images."""

    def __init__(self, so, w, h, seed=7):
        self.so, self.w, self.h = so, w, h
        so.cs_boot(w, h, seed)
        self.font = font(13)
        self.masks = {}

    def find(self, what, name):
        count = self.so.cs_get(3 + what)
        return [self.so.cs_name(what, i).decode() for i in range(count)].index(name)

    def play(self, fx, theme="classic", style="neon", intro=False):
        self.so.cs_theme(self.find(1, theme))
        self.so.cs_style(self.find(2, style))
        self.so.cs_play(self.find(0, fx), int(intro))

    def run(self, seconds, fps=30):
        for _ in range(int(seconds * fps)):
            self.so.cs_frame(1 / fps)

    def mask(self, ch):
        if ch not in self.masks:
            k = 4
            m = Image.new("L", (CW * k, CH * k))
            d = ImageDraw.Draw(m)
            if 0x2800 <= ch < 0x2900:
                for bit, (x, y) in enumerate([(0, 0), (0, 1), (0, 2), (1, 0), (1, 1), (1, 2), (0, 3), (1, 3)]):
                    if (ch - 0x2800) >> bit & 1:
                        cx, cy, r = (x * 4 + 2) * k, (y * 4 + 2) * k, 1.75 * k
                        d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=255)
                m = m.resize((CW, CH), Image.LANCZOS)
            elif ch in (0x2580, 0x2584):
                m = Image.new("L", (CW, CH))
                top = 0 if ch == 0x2580 else CH // 2
                m.paste(255, (0, top, CW, top + CH // 2))
            else:
                m = Image.new("L", (CW, CH))
                ImageDraw.Draw(m).text((0, 0), chr(ch), font=self.font, fill=255)
            self.masks[ch] = m
        return self.masks[ch]

    def image(self):
        cells = self.so.cs_cells()
        img = Image.new("RGB", (self.w * CW, self.h * CH), BG)
        for y in range(self.h):
            for x in range(self.w):
                c = cells[y * self.w + x]
                at = (x * CW, y * CH)
                if c.bg != NOBG:
                    img.paste((c.bg >> 16 & 255, c.bg >> 8 & 255, c.bg & 255), (*at, at[0] + CW, at[1] + CH))
                if c.ch != 32:
                    img.paste((c.fg >> 16 & 255, c.fg >> 8 & 255, c.fg & 255), at, self.mask(c.ch))
        return img


# name -> (effect, theme, style, seconds in)
SHOTS = {
    "flow": ("flow", "neon", "neon", 3), "rainbow": ("rainbow", "classic", "neon", 4),
    "fire": ("fire", "classic", "neon", 5), "matrix": ("matrix", "classic", "neon", 9),
    "spin": ("spin", "vapor", "neon", 6.0), "train": ("train", "santeria", "neon", 3.2),
    "melt": ("melt", "slime", "neon", 4.4), "vhs": ("vhs", "classic", "neon", 6),
    "graffiti": ("graffiti", "vapor", "neon", 9), "fractal": ("fractal", "ice", "neon", 2.6),
    "bounce": ("bounce", "bubblegum", "neon", 4), "warp": ("warp", "ice", "neon", 4),
    "notebook": ("notebook", "ballpoint", "neon", 24), "shatter": ("shatter", "classic", "neon", 3.4),
    "oppenheimer": ("oppenheimer", "classic", "neon", 5.0),
}


def shot(so, name, w=100, h=34):
    fx, theme, style, at = SHOTS[name]
    s = Screen(so, w, h)
    s.play(fx, theme, style)
    s.run(at + 1.1)
    return s.image()


def sheet(so, path):
    names = list(SHOTS)
    tw, th = 480, 326
    img = Image.new("RGB", (tw * 4, th * 4), (40, 40, 40))
    for i, n in enumerate(names):
        img.paste(shot(so, n).resize((tw - 8, th - 8)), (i % 4 * tw + 4, i // 4 * th + 4))
    img.save(path)


def demo_gif(so, path):
    """The README animation: draw it, then a taste of a few effects."""
    s = Screen(so, 76, 27)
    frames, fps = [], 14

    def grab(seconds):
        for _ in range(int(seconds * fps)):
            s.so.cs_frame(1 / fps)
            frames.append(s.image().quantize(96, dither=Image.Dither.NONE))

    s.play("flow", "classic", intro=True)
    grab(6.2)
    for fx, theme, secs in (("spin", "vapor", 3.2), ("fire", "classic", 2.8), ("notebook", "ballpoint", 3.6), ("oppenheimer", "classic", 6.2)):
        s.play(fx, theme)
        grab(secs)
    frames[0].save(path, save_all=True, append_images=frames[1:], duration=int(1000 / fps), loop=0)


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--sheet", action="store_true", help="only write contact-sheet.png in the current folder")
    a = ap.parse_args()
    so = load()
    if a.sheet:
        sheet(so, "contact-sheet.png")
        return
    OUT.mkdir(parents=True, exist_ok=True)
    for name in SHOTS:
        shot(so, name).save(OUT / f"{name}.png")
    demo_gif(so, OUT / "demo.gif")


if __name__ == "__main__":
    main()
