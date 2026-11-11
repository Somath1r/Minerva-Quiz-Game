#!/usr/bin/env python3
"""Merapikan gambar hasil AI menjadi sprite piksel Minerva.

Contoh:
  python proses_asset.py chest_strip.png --frames 4 --size 192x144 --names chest_closed,chest_open1,chest_open2,chest_open3
  python proses_asset.py knight_hit_raw.png --size 180x192 --names knight_hit
  python proses_asset.py coin_strip.png --frames 4 --size 48x48 --names coin1,coin2,coin3,coin4 --colors 12

Langkah: hapus latar (warna sudut gambar), potong strip jadi N bingkai sama lebar, kecilkan ke grid seni
(ukuran / 3), kunci palet ke N warna, besarkan 3x tanpa kabur, taruh di kanvas akhir (tengah, rata bawah).
Butuh Pillow: pip install pillow
"""
import argparse, os, sys
from PIL import Image

SCALE = 3   # 1 piksel seni = 3 piksel layar, sama dengan sprite karakter yang ada


def remove_bg(im, tol):
    im = im.convert("RGBA")
    if im.getpixel((0, 0))[3] < 10:          # sudah transparan
        return im
    key = im.getpixel((0, 0))[:3]
    px = im.load()
    w, h = im.size
    for y in range(h):
        for x in range(w):
            r, g, b, a = px[x, y]
            if abs(r - key[0]) + abs(g - key[1]) + abs(b - key[2]) <= tol:
                px[x, y] = (0, 0, 0, 0)
    return im


def to_pixel_sprite(frame, art_w, art_h, colors, scale):
    # scale dipakai sama untuk semua bingkai satu strip, supaya ukuran benda tidak melompat antar bingkai
    nw, nh = max(1, round(frame.width * scale)), max(1, round(frame.height * scale))
    small = frame.resize((nw, nh), Image.BOX)
    alpha = small.getchannel("A").point(lambda v: 255 if v >= 128 else 0)
    rgb = small.convert("RGB").quantize(colors=colors, method=Image.MEDIANCUT, dither=Image.NONE).convert("RGB")
    out = rgb.convert("RGBA")
    out.putalpha(alpha)
    canvas = Image.new("RGBA", (art_w, art_h), (0, 0, 0, 0))
    canvas.paste(out, ((art_w - nw) // 2, art_h - nh - 1), out)   # tengah, rata bawah
    return canvas.resize((art_w * SCALE, art_h * SCALE), Image.NEAREST)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("input")
    ap.add_argument("--size", required=True, help="ukuran akhir tiap bingkai, contoh 192x144 (kelipatan 3)")
    ap.add_argument("--names", required=True, help="nama berkas tanpa .png, pisahkan dengan koma")
    ap.add_argument("--frames", type=int, default=1, help="jumlah bingkai dalam satu strip horizontal")
    ap.add_argument("--colors", type=int, default=24, help="jumlah warna maksimal per bingkai")
    ap.add_argument("--tol", type=int, default=90, help="toleransi penghapusan latar (jumlah selisih RGB)")
    ap.add_argument("--out", default="hasil")
    a = ap.parse_args()

    w, h = (int(v) for v in a.size.lower().split("x"))
    if w % SCALE or h % SCALE:
        sys.exit(f"Ukuran harus kelipatan {SCALE}.")
    names = a.names.split(",")
    if len(names) != a.frames:
        sys.exit(f"--names berisi {len(names)} nama tetapi --frames {a.frames}.")

    im = remove_bg(Image.open(a.input), a.tol)
    cell = im.width // a.frames
    parts = []
    for i in range(a.frames):
        part = im.crop((i * cell, 0, (i + 1) * cell, im.height))
        box = part.getbbox()
        if not box:
            sys.exit(f"Bingkai {i + 1} kosong. Cek warna latar dan --tol.")
        parts.append(part.crop(box))
    art_w, art_h = w // SCALE, h // SCALE
    scale = min((art_w - 2) / max(p.width for p in parts), (art_h - 2) / max(p.height for p in parts))
    os.makedirs(a.out, exist_ok=True)
    for name, part in zip(names, parts):
        sprite = to_pixel_sprite(part, art_w, art_h, a.colors, scale)
        path = os.path.join(a.out, name + ".png")
        sprite.save(path)
        print("tersimpan", path, sprite.size)


if __name__ == "__main__":
    main()