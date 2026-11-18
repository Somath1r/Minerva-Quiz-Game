#!/usr/bin/env python3
"""Impor soal dari .docx atau .txt/.md ke server Minerva lewat API admin (hanya library bawaan Python).

Format (satu file boleh berisi beberapa level):

  LEVEL EASY (1-35)
  1. Hewan yang dijuluki raja hutan adalah ...
  * A. Harimau
  * B. Singa
  * C. Gajah
  * D. Serigala
  ✅ Jawaban: B
  2. ...

- Baris "LEVEL EASY", "LEVEL MEDIUM", atau "LEVEL HARD" menentukan tingkat semua soal di bawahnya
  (boleh juga MUDAH, SEDANG, NORMAL, SULIT). Angka dalam kurung tidak dipakai.
- Satu soal = "N. teks soal", empat pilihan A sampai D (awalan "*", "-", atau "•" boleh ada), lalu "✅ Jawaban: X".
- Cara lama tetap jalan: tanda ✅ di belakang pilihan yang benar, tanpa baris Jawaban.
- Soal bergambar (hanya .docx): taruh gambar tepat sebelum baris "N. teks soal". Boleh dicampur dengan soal teks.

Contoh:
  python tools/impor_docx.py soal_hewan.docx --cek
  python tools/impor_docx.py soal_hewan.docx --judul "Hewan" --user admin
"""
import argparse, getpass, html, http.cookiejar, json, re, sys, urllib.error, urllib.request, zipfile

MARK = "✅"
LEVEL = {"easy": "easy", "mudah": "easy", "medium": "normal", "normal": "normal", "sedang": "normal", "hard": "hard", "sulit": "hard"}
RE_LEVEL = re.compile(r"^LEVEL\s+([A-Za-z]+)", re.I)
RE_JAWAB = re.compile(r"^(?:✅\s*)?(?:Jawaban|Kunci)(?:\s+benar)?\s*[:=]\s*([A-D])\b", re.I)
RE_SOAL = re.compile(r"^(\d+)\.\s*(.+)")
RE_OPSI = re.compile(r"^[*•\-–]?\s*([A-D])[.)]\s*(.+)", re.I)


def item_docx(z):
    """Urutan isi .docx: ("img", nama_berkas) dan ("txt", satu_baris)."""
    xml = z.read("word/document.xml").decode("utf-8")
    rels = z.read("word/_rels/document.xml.rels").decode("utf-8")
    peta = {}
    for tag in re.findall(r"<Relationship\b[^>]*>", rels):
        i, t = re.search(r'Id="([^"]+)"', tag), re.search(r'Target="([^"]+)"', tag)
        if i and t:
            peta[i.group(1)] = t.group(1)
    for p in re.findall(r"<w:p[ >].*?</w:p>", xml, flags=re.S):
        m = re.search(r'r:embed="([^"]+)"', p)
        if m:
            yield "img", peta[m.group(1)]
        p = re.sub(r"<w:br\b[^>]*/>", "<w:t>\n</w:t>", p)       # Shift+Enter = baris baru
        p = re.sub(r"<w:tab\b[^>]*/>", "<w:t> </w:t>", p)
        t = html.unescape("".join(re.findall(r"<w:t(?:\s[^>]*)?>(.*?)</w:t>", p, flags=re.S)))
        for baris in t.split("\n"):
            yield "txt", baris


def item_teks(path):
    with open(path, encoding="utf-8-sig") as f:
        for baris in f.read().splitlines():
            yield "txt", baris


def susun(items, tingkat_awal):
    soal, gambar, cur, level = [], None, None, tingkat_awal
    for jenis, v in items:
        if jenis == "img":
            gambar = v
            continue
        t = v.replace("️", "").strip()
        if not t:
            continue
        m = RE_LEVEL.match(t.lstrip("#*_ "))
        if m:
            if m.group(1).lower() not in LEVEL:
                sys.exit(f'Level "{m.group(1)}" tidak dikenal. Pakai EASY, MEDIUM, atau HARD.')
            level = LEVEL[m.group(1).lower()]
            continue
        m = RE_JAWAB.match(t)
        if m and cur is not None:
            cur["kunci"] = m.group(1).upper()
            continue
        m = RE_SOAL.match(t)
        if m:
            cur = {"no": m.group(1), "teks": m.group(2).strip(), "gambar": gambar, "opsi": [], "kunci": None, "tingkat": level}
            soal.append(cur)
            gambar = None
            continue
        m = RE_OPSI.match(t)
        if m and cur is not None:
            cur["opsi"].append({"huruf": m.group(1).upper(), "option_text": m.group(2).replace(MARK, "").strip(), "is_correct": MARK in m.group(2)})
    for s in soal:
        huruf = [o["huruf"] for o in s["opsi"]]
        if huruf != list("ABCD"):
            sys.exit(f'Soal {s["no"]}: pilihan harus A, B, C, D berurutan (terbaca: {"".join(huruf) or "tidak ada"}).')
        tanda = [o["huruf"] for o in s["opsi"] if o["is_correct"]]
        if s["kunci"]:
            if tanda and tanda != [s["kunci"]]:
                sys.exit(f'Soal {s["no"]}: tanda {MARK} ({tanda[0]}) tidak sama dengan baris Jawaban ({s["kunci"]}).')
            tanda = [s["kunci"]]
        if len(tanda) != 1:
            sys.exit(f'Soal {s["no"]}: harus ada tepat 1 jawaban benar (baris "{MARK} Jawaban: X" atau tanda {MARK} di pilihan).')
        for o in s["opsi"]:
            o["is_correct"] = o["huruf"] == tanda[0]
    return soal


def baca(path, tingkat_awal):
    if path.lower().endswith(".docx"):
        z = zipfile.ZipFile(path)
        soal = susun(item_docx(z), tingkat_awal)
        for s in soal:
            s["bytes"] = z.read("word/" + s["gambar"]) if s["gambar"] else None
    else:
        soal = susun(item_teks(path), tingkat_awal)
        for s in soal:
            s["bytes"] = None
    if not soal:
        sys.exit('Tidak ada soal terbaca. Pastikan baris soal diawali nomor, misalnya "1. Teks soal".')
    return soal


class Klien:
    def __init__(self, base):
        self.base = base.rstrip("/")
        self.op = urllib.request.build_opener(urllib.request.HTTPCookieProcessor(http.cookiejar.CookieJar()))

    def kirim(self, path, data, tipe="application/json"):
        body = data if isinstance(data, bytes) else json.dumps(data).encode()
        req = urllib.request.Request(self.base + path, body, {"Content-Type": tipe}, method="POST")
        try:
            with self.op.open(req, timeout=30) as r:
                return json.loads(r.read() or b"{}")
        except urllib.error.HTTPError as e:
            try:
                pesan = json.loads(e.read()).get("error", "")
            except Exception:
                pesan = ""
            sys.exit(f"Gagal {path}: HTTP {e.code} {pesan}")


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("berkas", help=".docx, .txt, atau .md")
    a.add_argument("--cek", action="store_true", help="hanya baca dan tampilkan ringkasan, tidak mengirim apa pun")
    a.add_argument("--judul", help="judul kuis baru yang dibuat")
    a.add_argument("--quiz-id", type=int, help="pakai kuis yang sudah ada")
    a.add_argument("--tingkat", default="easy", choices=["easy", "normal", "hard"], help="dipakai untuk soal sebelum baris LEVEL pertama (atau bila file tanpa baris LEVEL)")
    a.add_argument("--url", default="http://localhost:8080")
    a.add_argument("--user")
    a.add_argument("--password", help="sebaiknya dikosongkan agar ditanya (tidak tersimpan di riwayat terminal)")
    a = a.parse_args()

    soal = baca(a.berkas, a.tingkat)
    bergambar = sum(s["bytes"] is not None for s in soal)
    per = ", ".join(f'{t} {sum(s["tingkat"] == t for s in soal)}' for t in ("easy", "normal", "hard") if any(s["tingkat"] == t for s in soal))
    print(f"Terbaca {len(soal)} soal ({per}; {bergambar} bergambar), semuanya valid (4 pilihan, 1 jawaban benar).")
    print("Contoh:", soal[0]["teks"], "|", [o["option_text"] for o in soal[0]["opsi"]])
    if a.cek:
        return
    if bool(a.judul) == bool(a.quiz_id):
        sys.exit("Isi salah satu: --judul (kuis baru) atau --quiz-id (kuis yang sudah ada).")
    if not a.user:
        sys.exit("Isi --user dengan nama akun admin.")

    k = Klien(a.url)
    k.kirim("/api/auth/login", {"username": a.user, "password": a.password or getpass.getpass("Password admin: ")})
    qid = a.quiz_id or k.kirim("/api/quizzes", {"title": a.judul, "description": ""})["id"]
    print(f"Kuis id {qid}. Mengunggah...")
    for n, s in enumerate(soal, 1):
        opsi = [{"option_text": o["option_text"], "is_correct": o["is_correct"]} for o in s["opsi"]]
        isi = {"question_text": s["teks"], "difficulty": s["tingkat"], "options": opsi}
        if s["bytes"]:
            isi["image_url"] = k.kirim("/api/uploads/image", s["bytes"], "application/octet-stream")["image_url"]
        k.kirim(f"/api/quizzes/{qid}/questions", isi)
        print(f"  {n}/{len(soal)}", end="\r")
    print(f"\nSelesai: {len(soal)} soal masuk ke kuis id {qid}.")


if __name__ == "__main__":
    main()