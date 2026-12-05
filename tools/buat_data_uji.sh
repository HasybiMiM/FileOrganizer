#!/usr/bin/env bash
# Membuat folder contoh untuk menguji File Organizer.
# Pemakaian: ./tools/buat_data_uji.sh [folder_tujuan] [jumlah_file_massal]
#   folder_tujuan       bawaan: uji_organizer (dibuat ulang setiap kali dijalankan)
#   jumlah_file_massal  bawaan: 0 (isi 2000 untuk skenario T-08)
set -e

DIR="${1:-uji_organizer}"
MASSAL="${2:-0}"

rm -rf "$DIR"
mkdir -p "$DIR/sub" "$DIR/kosong" "$DIR/massal"

# T-01: campuran jenis file
: > "$DIR/foto1.jpg"
: > "$DIR/FOTO2.PNG"          # ekstensi huruf besar harus dinormalkan
: > "$DIR/laporan.pdf"
: > "$DIR/lagu.mp3"
: > "$DIR/film.mp4"
: > "$DIR/tugas.zip"
: > "$DIR/main.cpp"

# T-07: tanpa ekstensi dan ekstensi tak dikenal -> Others
: > "$DIR/catatan"
: > "$DIR/data.xyz"

# T-03: nama bentrok (jalankan dengan opsi subfolder ya)
: > "$DIR/sub/foto1.jpg"
: > "$DIR/sub/dokumen.docx"

# Mode ukuran: Kecil (<1 MB), Sedang (<100 MB), Besar (>=100 MB). Berkas sparse, cepat dibuat.
truncate -s 2M   "$DIR/sedang.bin"
truncate -s 101M "$DIR/besar.bin"

# Mode tanggal: file lama masuk folder bulan yang berbeda
echo "isi" > "$DIR/lama.txt"
touch -d "2025-03-15 10:00" "$DIR/lama.txt"

# Uji escaping database: tanda kutip tunggal pada nama file
: > "$DIR/o'brien.txt"

# T-08: ribuan file (opsional)
if [ "$MASSAL" -gt 0 ]; then
    for i in $(seq 1 "$MASSAL"); do : > "$DIR/massal/f$i.txt"; done
fi

echo "Folder uji siap: $DIR"
find "$DIR" -type f | wc -l | xargs echo "Jumlah file:"
