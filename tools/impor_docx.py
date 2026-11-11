#!/usr/bin/env python3
"""Impor soal bergambar dari .docx ke server Minerva lewat API admin (hanya library bawaan Python).

Format .docx: tiap soal = satu gambar, lalu baris "N. teks soal", lalu empat baris "A. ..." sampai "D. ...",
dengan jawaban benar ditandai "✅".

Contoh:
  python tools/impor_docx.py quiz_tebak_bendera.docx --cek
  python tools/impor_docx.py quiz_tebak_bendera.docx --judul "Tebak Bendera" --user admin
"""
import argparse, getpass, http.cookiejar, json, re, sys, urllib.error, urllib.request, zipfile

MARK = "✅"


def baca_docx(path):
    z = zipfile.ZipFile(path)
    xml = z.read("word/document.xml").decode("utf-8")
    rels = z.read("word/_rels/document.xml.rels").decode("utf-8")
    peta = {}
    for tag in re.findall(r"<Relationship\b[^>]*>", rels):
        i, t = re.search(r'Id="([^"]+)"', tag), re.search(r'Target="([^"]+)"', tag)
        if i and t:
            peta[i.group(1)] = t.group(1)
    soal, gambar, cur = [], None, None
    for p in re.findall(r"<w:p[ >].*?</w:p>", xml, flags=re.S):
        m = re.search(r'r:embed="([^"]+)"', p)
        if m:
            gambar = peta[m.group(1)]
            continue
        t = "".join(re.findall(r"<w:t[^>]*>(.*?)</w:t>", p)).strip()
        if re.match(r"\d+\.\s", t):
            cur = {"teks": re.sub(r"^\d+\.\s*", "", t), "gambar": gambar, "opsi": []}
            soal.append(cur)
            gambar = None
        elif cur is not None and re.match(r"[A-D]\.\s", t):
            cur["opsi"].append({"option_text": t[3:].replace(MARK, "").strip(), "is_correct": MARK in t})
    for n, s in enumerate(soal, 1):
        if s["gambar"] is None:
            sys.exit(f"Soal {n}: tidak ada gambar sebelum soal.")
        if len(s["opsi"]) != 4 or sum(o["is_correct"] for o in s["opsi"]) != 1:
            sys.exit(f"Soal {n}: harus 4 pilihan dengan tepat 1 tanda {MARK}.")
        s["bytes"] = z.read("word/" + s["gambar"])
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
    a.add_argument("docx")
    a.add_argument("--cek", action="store_true", help="hanya baca dan tampilkan ringkasan, tidak mengirim apa pun")
    a.add_argument("--judul", help="judul kuis baru yang dibuat")
    a.add_argument("--quiz-id", type=int, help="pakai kuis yang sudah ada")
    a.add_argument("--tingkat", default="easy", choices=["easy", "normal", "hard"])
    a.add_argument("--url", default="http://localhost:8080")
    a.add_argument("--user")
    a.add_argument("--password", help="sebaiknya dikosongkan agar ditanya (tidak tersimpan di riwayat terminal)")
    a = a.parse_args()

    soal = baca_docx(a.docx)
    print(f"Terbaca {len(soal)} soal, semuanya valid (4 pilihan, 1 jawaban benar, ada gambar).")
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
        url = k.kirim("/api/uploads/image", s["bytes"], "application/octet-stream")["image_url"]
        k.kirim(f"/api/quizzes/{qid}/questions",
                {"question_text": s["teks"], "difficulty": a.tingkat, "image_url": url, "options": s["opsi"]})
        print(f"  {n}/{len(soal)}", end="\r")
    print(f"\nSelesai: {len(soal)} soal masuk ke kuis id {qid}.")


if __name__ == "__main__":
    main()