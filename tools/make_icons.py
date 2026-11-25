#!/usr/bin/env python3
"""
/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    make_icons.py
 * Purpose: Builds the application icons of the game binary from images/logo.svg.
 *          Not used for developer or analysis tools.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

Output (default folder resources/icons, base name "amber"):

  amber.ico          Windows: 16, 24, 32, 48, 64 (BMP) + 256 (PNG) in one file
  amber.icns         macOS: 16-512 plus @2x up to 1024
  png/amber_<N>.png  Linux and window icon: 16, 24, 32, 48, 64, 128, 256, 512
  amber_icon_256.h   optional (--header): the 256 image as raw RGBA for C/C++

Usage (from the repository root):
  pip install skia-python pillow
  python tools/make_icons.py
  python tools/make_icons.py --svg other.svg --out build/icons --name test --header

The SVG is rendered once at high resolution and scaled down with Lanczos,
which keeps the small sizes clean. Rasterizer: skia-python (wheels for
Windows, Linux, macOS). Falls back to cairosvg, rsvg-convert or Inkscape.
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

# ICNS chunk types, all PNG encoded: (OSType, pixel size, iconset filename)
ICNS_TYPES = [
    (b"icp4", 16,   "icon_16x16.png"),
    (b"ic11", 32,   "icon_16x16@2x.png"),
    (b"icp5", 32,   "icon_32x32.png"),
    (b"ic12", 64,   "icon_32x32@2x.png"),
    (b"icp6", 64,   None),  # 64x64 has no iconset name; 64@2x has no ICNS type
    (b"ic07", 128,  "icon_128x128.png"),
    (b"ic13", 256,  "icon_128x128@2x.png"),
    (b"ic08", 256,  "icon_256x256.png"),
    (b"ic14", 512,  "icon_256x256@2x.png"),
    (b"ic09", 512,  "icon_512x512.png"),
    (b"ic10", 1024, "icon_512x512@2x.png"),
]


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


# ---------------------------------------------------------------- macOS ICNS

def write_icns(path, master):
    chunks = b""
    for ostype, size, _ in ICNS_TYPES:
        data = png_bytes(resized(master, size))
        chunks += ostype + struct.pack(">I", len(data) + 8) + data
    with open(path, "wb") as f:
        f.write(b"icns" + struct.pack(">I", len(chunks) + 8) + chunks)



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

def main():
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    ap = argparse.ArgumentParser(description="Build Windows, macOS and PNG icons from an SVG.")
    ap.add_argument("--svg", default=os.path.join(root, "images", "logo.svg"), help="source SVG")
    ap.add_argument("--out", default=os.path.join(root, "resources", "icons"), help="output folder")
    ap.add_argument("--name", default="amber", help="base file name of the icons")
    ap.add_argument("--header", action="store_true", help="also write a C header with the 256 icon for SDL")
    a = ap.parse_args()

    if not os.path.isfile(a.svg):
        sys.exit("SVG not found: " + a.svg)

    print("Rendering %s at %dpx" % (a.svg, MASTER))
    master = render_svg(a.svg, MASTER)
    if master.getchannel("A").getbbox() is None:
        sys.exit("The SVG rendered as fully transparent. Check the file.")

    os.makedirs(a.out, exist_ok=True)

    # Windows
    ico = os.path.join(a.out, a.name + ".ico")
    write_ico(ico, [resized(master, s) for s in WINDOWS_SIZES])
    print("  " + ico)

    # macOS
    icns = os.path.join(a.out, a.name + ".icns")
    write_icns(icns, master)
    print("  " + icns)

    # PNG sizes (Linux icons, window icon at runtime)
    png_dir = os.path.join(a.out, "png")
    os.makedirs(png_dir, exist_ok=True)
    for s in LINUX_SIZES:
        resized(master, s).save(os.path.join(png_dir, "%s_%d.png" % (a.name, s)), optimize=True)
    print("  " + png_dir + os.sep + "  (%d PNG)" % len(LINUX_SIZES))

    # Optional C header with the runtime window icon
    if a.header:
        header = os.path.join(a.out, "%s_icon_%d.h" % (a.name, RUNTIME_SIZE))
        write_c_header(header, resized(master, RUNTIME_SIZE), a.name)
        print("  " + header)
    print("Done.")


if __name__ == "__main__":
    main()
