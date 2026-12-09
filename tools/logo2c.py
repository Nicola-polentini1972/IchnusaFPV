"""
Converte il logo (PNG/JPG) in immagini LVGL dentro il programma: src/ui/logo_img.c

  python tools/logo2c.py logo.png
  python tools/logo2c.py logo.png --size 140 --splash-size 360

Cosa fa:
  1. trova il cerchio rosso del logo e ritaglia l'immagine attorno ad esso
     (così spariscono lo sfondo bianco e la scritta "Made with AI" nell'angolo);
  2. rende trasparente tutto quello che sta fuori dal cerchio, con il bordo smussato;
  3. scrive due misure come array C (formato ARGB8888 di LVGL):
     ichnusa_logo     (piccolo, per il menu)
     ichnusa_logo_big (grande, per la schermata di avvio)

Dopo averlo lanciato, ricompilare con tools\\build-sim.cmd.
Serve Pillow:  python -m pip install pillow
"""
import argparse
import os
import sys

from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "src", "ui", "logo_img.c")
NL = "\n"


def find_circle_box(im):
    """Riquadro che contiene i pixel rossi del bordo del logo."""
    w, h = im.size
    px = im.load()
    xs, ys = [], []
    step = max(1, min(w, h) // 400)
    for y in range(0, h, step):
        for x in range(0, w, step):
            r, g, b = px[x, y][:3]
            if r > 170 and g < 90 and b < 90:
                xs.append(x)
                ys.append(y)
    if not xs:
        return None
    return min(xs), min(ys), max(xs) + 1, max(ys) + 1


def write_image(f, src, size, name):
    """Scrive un'immagine LVGL (ARGB8888) di lato size con il nome C dato."""
    im = src.resize((size, size), Image.LANCZOS)
    pixels = im.get_flattened_data() if hasattr(im, "get_flattened_data") else im.getdata()
    data = bytearray()
    for r, g, b, a in pixels:
        data += bytes((b, g, r, a))          # ARGB8888 in memoria: B, G, R, A
    f.write(NL + "static const uint8_t %s_data[] = {" % name + NL)
    for i in range(0, len(data), 16):
        f.write("    " + ", ".join("0x%02x" % v for v in data[i:i + 16]) + "," + NL)
    f.write("};" + NL + NL)
    f.write("const lv_image_dsc_t %s = {" % name + NL)
    f.write("    .header.magic = LV_IMAGE_HEADER_MAGIC," + NL)
    f.write("    .header.cf = LV_COLOR_FORMAT_ARGB8888," + NL)
    f.write("    .header.w = %d," % size + NL)
    f.write("    .header.h = %d," % size + NL)
    f.write("    .header.stride = %d," % (size * 4) + NL)
    f.write("    .data_size = sizeof(%s_data)," % name + NL)
    f.write("    .data = %s_data," % name + NL)
    f.write("};" + NL)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("image")
    ap.add_argument("--size", type=int, default=120, help="lato del logo nel menu")
    ap.add_argument("--splash-size", type=int, default=320, help="lato del logo all'avvio")
    args = ap.parse_args()

    im = Image.open(args.image).convert("RGBA")
    box = find_circle_box(im)
    if box is None:
        print("cerchio rosso non trovato: uso l'immagine intera")
        box = (0, 0) + im.size
    x0, y0, x1, y1 = box
    side = max(x1 - x0, y1 - y0)            # quadrato centrato sul cerchio
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    im = im.crop((int(cx - side / 2), int(cy - side / 2), int(cx + side / 2), int(cy + side / 2)))

    # maschera circolare disegnata 4 volte più grande e poi ridotta: bordo smussato
    big = side * 4
    mask = Image.new("L", (big, big), 0)
    ImageDraw.Draw(mask).ellipse((0, 0, big - 1, big - 1), fill=255)
    mask = mask.resize(im.size, Image.LANCZOS)
    im.putalpha(mask)

    with open(OUT, "w", encoding="utf-8", newline=NL) as f:
        f.write("/* Generato da tools/logo2c.py da '%s' - non modificare a mano */"
                % os.path.basename(args.image) + NL)
        f.write('#include "lvgl.h"' + NL)
        write_image(f, im, args.size, "ichnusa_logo")
        write_image(f, im, args.splash_size, "ichnusa_logo_big")
    print("logo %d px (menu) e %d px (avvio) scritto in %s"
          % (args.size, args.splash_size, os.path.normpath(OUT)))


if __name__ == "__main__":
    sys.exit(main())
