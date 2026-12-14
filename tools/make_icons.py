#!/usr/bin/env python3
"""
/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    make_icons.py
 * Purpose: Builds the application icons from the SVG files in
 *          resources/icons/svg: amber-render (the game), amber-explorer and
 *          amber-editor (the later level editor). With --png it writes one
 *          picture of an SVG instead, such as the symbols of the explorer.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

Output per SVG, named after it (default folder resources/icons), for example
for amber-explorer.svg:

  amber-explorer.ico          Windows: 16, 24, 32, 48, 64 (BMP) + 256 (PNG)
  png/amber-explorer_<N>.png  Linux and window icon: 16, 24, 32, 48, 64, 128,
                              256, 512
  amber-explorer_icon_256.h   optional (--header): the 256 image as raw RGBA
                              for C/C++

Usage (from the repository root):
  pip install skia-python pillow
  python tools/make_icons.py                       all SVGs in resources/icons/svg
  python tools/make_icons.py --svg amber-explorer      one SVG, by name or path
  python tools/make_icons.py --svg other.svg --out build/icons --name test --header
  python tools/make_icons.py --svg resources/explorer/svg/sound.svg --out resources/explorer --png 64
                                                   only <out>/sound.png, 64 x 64

The SVG is rendered once at high resolution and scaled down with Lanczos,
which keeps the small sizes clean. Rasterizer: skia-python (wheels for
Windows and Linux). Falls back to cairosvg, rsvg-convert or Inkscape.
"""
import argparse
import io
import os
import shutil
import struct
import subprocess
import sys
import tempfile

try:
    from PIL import Image
except ImportError:
    sys.exit("Pillow is missing: pip install pillow")

MASTER = 2048  # render size before scaling down

WINDOWS_SIZES = [16, 24, 32, 48, 64, 256]
LINUX_SIZES = [16, 24, 32, 48, 64, 128, 256, 512]
RUNTIME_SIZE = 256


# ---------------------------------------------------------------- rendering

def render_svg(svg_path, size):
    """Return a square RGBA PIL image of the SVG at size x size."""
    errors = []
    for fn in (_render_skia, _render_cairosvg, _render_cli):
        try:
            img = fn(svg_path, size)
            if img is not None:
                return img.convert("RGBA")
        except Exception as e:  # try the next render
            errors.append("%s: %s" % (fn.__name__, e))
    sys.exit("Could not render the SVG. Install skia-python (pip install skia-python).\n"
             + "\n".join(errors))


def _render_skia(svg_path, size):
    import skia
    stream = skia.FILEStream.Make(svg_path)
    dom = skia.SVGDOM.MakeFromStream(stream)
    if dom is None:
        raise RuntimeError("skia could not parse the SVG")
    # skia renders at the SVG's own width/height, so scale the canvas to fit
    cs = dom.containerSize()
    if cs.width() <= 0 or cs.height() <= 0:
        dom.setContainerSize(skia.Size(size, size))
        cs = dom.containerSize()
    surface = skia.Surface(size, size)
    canvas = surface.getCanvas()
    canvas.clear(skia.ColorTRANSPARENT)
    canvas.scale(size / cs.width(), size / cs.height())
    dom.render(canvas)
    arr = surface.makeImageSnapshot().toarray(colorType=skia.kRGBA_8888_ColorType,
                                              alphaType=skia.kUnpremul_AlphaType)
    return Image.fromarray(arr, "RGBA")


def _render_cairosvg(svg_path, size):
    import cairosvg
    png = cairosvg.svg2png(url=svg_path, output_width=size, output_height=size)
    return Image.open(io.BytesIO(png))


def _render_cli(svg_path, size):
    out = os.path.join(tempfile.mkdtemp(), "master.png")
    if shutil.which("rsvg-convert"):
        cmd = ["rsvg-convert", "-w", str(size), "-h", str(size), "-o", out, svg_path]
    elif shutil.which("inkscape"):
        cmd = ["inkscape", svg_path, "--export-type=png", "--export-filename=" + out,
               "-w", str(size), "-h", str(size)]
    else:
        raise RuntimeError("no rsvg-convert or inkscape on PATH")
    subprocess.run(cmd, check=True, capture_output=True)
    return Image.open(out)


def resized(master, size):
    return master.resize((size, size), Image.LANCZOS)


def png_bytes(img):
    buf = io.BytesIO()
    img.save(buf, "PNG", optimize=True)
    return buf.getvalue()


# ---------------------------------------------------------------- Windows ICO

def _ico_bmp(img):
    """32-bit BGRA DIB with AND mask, as stored inside an ICO."""
    w, h = img.size
    header = struct.pack("<IiiHHIIiiII", 40, w, h * 2, 1, 32, 0, 0, 0, 0, 0, 0)
    px = img.tobytes("raw", "BGRA")
    stride = w * 4
    rows = b"".join(px[y * stride:(y + 1) * stride] for y in range(h - 1, -1, -1))
    mask_stride = ((w + 31) // 32) * 4
    alpha = img.getchannel("A").tobytes()
    mask = bytearray()
    for y in range(h - 1, -1, -1):
        row = bytearray(mask_stride)
        for x in range(w):
            if alpha[y * w + x] == 0:
                row[x >> 3] |= 0x80 >> (x & 7)
        mask += row
    return header + rows + bytes(mask)


def write_ico(path, images):
    """images: list of PIL images. 256 and up are stored as PNG, the rest as BMP."""
    blobs = [png_bytes(im) if im.width >= 256 else _ico_bmp(im) for im in images]
    out = struct.pack("<HHH", 0, 1, len(images))
    offset = 6 + 16 * len(images)
    for im, blob in zip(images, blobs):
        dim = 0 if im.width >= 256 else im.width
        out += struct.pack("<BBBBHHII", dim, dim, 0, 0, 1, 32, len(blob), offset)
        offset += len(blob)
    with open(path, "wb") as f:
        f.write(out + b"".join(blobs))



# ---------------------------------------------------------------- runtime header

def write_c_header(path, img, name):
    ident = name.replace("-", "_")
    data = img.tobytes("raw", "RGBA")
    lines = []
    for i in range(0, len(data), 24):
        lines.append("  " + ",".join("0x%02x" % b for b in data[i:i + 24]) + ",")
    w, h = img.size
    text = (
        "/* Generated by make_icons.py - do not edit. */\n"
        "/* %dx%d RGBA, straight alpha. SDL3 usage:\n"
        "     SDL_Surface *s = SDL_CreateSurfaceFrom(%s_icon_width, %s_icon_height,\n"
        "         SDL_PIXELFORMAT_RGBA32, (void *)%s_icon_rgba, %s_icon_width * 4);\n"
        "     SDL_SetWindowIcon(window, s);\n"
        "     SDL_DestroySurface(s);\n"
        "*/\n"
        "#pragma once\n\n"
        "static const int %s_icon_width = %d;\n"
        "static const int %s_icon_height = %d;\n"
        "static const unsigned char %s_icon_rgba[%d] = {\n%s\n};\n"
    ) % (w, h, ident, ident, ident, ident, ident, w, ident, h, ident, len(data), "\n".join(lines))
    with open(path, "w", encoding="ascii", newline="\n") as f:
        f.write(text)


# ---------------------------------------------------------------- main

def build_icons(svg, out, name, header):
    """Writes the ICO, the PNG sizes and optionally the C header of one SVG."""
    print("Rendering %s at %dpx" % (svg, MASTER))
    master = render_svg(svg, MASTER)
    if master.getchannel("A").getbbox() is None:
        sys.exit("%s rendered as fully transparent. Check the file." % svg)

    os.makedirs(out, exist_ok=True)

    # Windows
    ico = os.path.join(out, name + ".ico")
    write_ico(ico, [resized(master, s) for s in WINDOWS_SIZES])
    print("  " + ico)

    # PNG sizes (Linux icons, window icon at runtime)
    png_dir = os.path.join(out, "png")
    os.makedirs(png_dir, exist_ok=True)
    for s in LINUX_SIZES:
        resized(master, s).save(os.path.join(png_dir, "%s_%d.png" % (name, s)), optimize=True)
    print("  " + os.path.join(png_dir, "%s_<N>.png" % name) + "  (%d PNG)" % len(LINUX_SIZES))

    # Optional C header with the runtime window icon
    if header:
        header_path = os.path.join(out, "%s_icon_%d.h" % (name, RUNTIME_SIZE))
        write_c_header(header_path, resized(master, RUNTIME_SIZE), name)
        print("  " + header_path)


def build_png(svg, out, name, size):
    """Writes one PNG of the SVG at size x size."""
    print("Rendering %s at %dpx" % (svg, MASTER))
    master = render_svg(svg, MASTER)
    if master.getchannel("A").getbbox() is None:
        sys.exit("%s rendered as fully transparent. Check the file." % svg)
    os.makedirs(out, exist_ok=True)
    path = os.path.join(out, name + ".png")
    resized(master, size).save(path, optimize=True)
    print("  " + path)


def find_svg(given, root, svg_dir):
    """The SVG for --svg: a path from the working directory or from the
    repository root, or just a name from resources/icons/svg; ".svg" may be
    left out."""
    for base in ("", root, svg_dir):
        for candidate in (given, given + ".svg"):
            path = os.path.join(base, candidate) if base else candidate
            if os.path.isfile(path):
                return path
    names = sorted(os.path.splitext(f)[0] for f in os.listdir(svg_dir) if f.lower().endswith(".svg"))
    sys.exit("SVG not found: %s\nAvailable in resources/icons/svg: %s" % (given, ", ".join(names)))


def main():
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    svg_dir = os.path.join(root, "resources", "icons", "svg")
    ap = argparse.ArgumentParser(description="Build Windows and PNG icons from SVG files.")
    ap.add_argument("--svg", help="one source SVG (default: every SVG in resources/icons/svg)")
    ap.add_argument("--out", default=os.path.join(root, "resources", "icons"), help="output folder")
    ap.add_argument("--name", help="base file name of the icons (default: the name of the SVG); only with --svg")
    ap.add_argument("--header", action="store_true", help="also write a C header with the 256 icon for SDL")
    ap.add_argument("--png", type=int, metavar="SIZE", help="only <out>/<name>.png at SIZE x SIZE; only with --svg")
    a = ap.parse_args()
    if a.png and not a.svg:
        sys.exit("--png needs --svg")

    if a.svg:
        svgs = [find_svg(a.svg, root, svg_dir)]
    else:
        if a.name:
            sys.exit("--name needs --svg: every SVG is named after its file")
        svgs = sorted(os.path.join(svg_dir, f) for f in os.listdir(svg_dir) if f.lower().endswith(".svg"))
        if not svgs:
            sys.exit("No SVG found in " + svg_dir)

    for svg in svgs:
        name = a.name or os.path.splitext(os.path.basename(svg))[0]
        if a.png:
            build_png(svg, a.out, name, a.png)
        else:
            build_icons(svg, a.out, name, a.header)
    print("Done: %d icon set(s)." % len(svgs))


if __name__ == "__main__":
    main()
