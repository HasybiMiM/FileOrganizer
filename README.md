<div align="center">

# 🗂️ File Organizer

**Rapikan folder berantakan dalam sekali jalan.**
Program C++ ringan yang mengelompokkan file berdasarkan ekstensi, tanggal, atau ukuran, lengkap dengan preview dan undo.

![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C?style=for-the-badge&logo=cplusplus&logoColor=white)
![Platform](https://img.shields.io/badge/platform-Windows%20%7C%20Linux%20%7C%20macOS-lightgrey?style=for-the-badge)
![Status](https://img.shields.io/badge/status-in%20development-orange?style=for-the-badge)
![Dependencies](https://img.shields.io/badge/dependencies-none-brightgreen?style=for-the-badge)

</div>

---

## ✨ Kenapa File Organizer?

Folder Downloads dan Desktop cepat penuh campur aduk. Merapikannya manual itu lama dan rawan salah pindah. File Organizer melakukannya otomatis, dan tetap aman karena kamu bisa **preview dulu** dan **undo** kapan saja.

## 🔄 Sebelum dan Sesudah

```
Sebelum                      Sesudah
Downloads/                   Downloads/
├── foto1.jpg                ├── Images/
├── laporan.pdf              │   └── foto1.jpg
├── lagu.mp3                 ├── Documents/
├── tugas.docx               │   ├── laporan.pdf
└── arsip.zip                │   └── tugas.docx
                             ├── Audio/
                             │   └── lagu.mp3
                             └── Archives/
                                 └── arsip.zip
```

## 🚀 Fitur

| Status | Fitur |
|:---:|---|
| ✅ | Menu utama berbasis CLI |
| 🛠️ | Scan folder (opsional hingga subfolder) |
| 🛠️ | Organisasi berdasarkan **ekstensi** |
| 📋 | Organisasi berdasarkan **tanggal** dan **ukuran** |
| 📋 | Penanganan nama file bentrok (rename, lewati, timpa) |
| 📋 | Mode **preview** (dry run) |
| 📋 | **Log** aktivitas dan **undo** |
| 📋 | Aturan kategori kustom lewat file konfigurasi |

✅ selesai · 🛠️ sedang dikerjakan · 📋 direncanakan

## 🖥️ Tampilan

```
=== FILE ORGANIZER ===
1. Organisasi folder
2. Preview (dry run)
3. Undo organisasi terakhir
4. Pengaturan aturan
5. Lihat log
0. Keluar
Pilih menu:
```

Contoh rencana pada mode preview:

```
Rencana pemindahan (3 file):
  foto1.jpg   -> Images/foto1.jpg
  laporan.pdf -> Documents/laporan.pdf
  lagu.mp3    -> Audio/lagu.mp3
Lanjutkan? (y/n):
```

## 🎯 Tujuan Folder Khusus

Aturan ekstensi dapat diarahkan ke folder pengguna di luar folder yang sedang dirapikan. Gunakan token agar konfigurasi tidak bergantung pada nama akun atau path komputer tertentu:

```ini
jpg = @Pictures
png = @Pictures/Hasil Uji
pdf = @Documents
zip = @Downloads/Arsip
mp3 = @Music
mp4 = @Videos
```

Token yang tersedia: `@Pictures`, `@Documents`, `@Downloads`, `@Music`, dan `@Videos`. Subfolder boleh memakai spasi. Windows memakai Known Folders, Linux/macOS mengikuti folder pengguna (termasuk XDG User Dirs di Linux), dan Termux memakai penyimpanan bersama Android.

Sebelum pemindahan, preview menampilkan path tujuan lengkap. Tujuan di luar folder sumber diberi peringatan. `FolderGuard` menolak root dan lokasi sistem serta memeriksa hasil resolusi path. Pemindahan lintas volume memakai salin-verifikasi-hapus bila `rename` tidak bisa digunakan. Undo tidak menghapus folder tujuan; folder pengguna tetap aman.

## ⚙️ Cara Build

Kebutuhan: compiler yang mendukung **C++17** (g++, Clang, atau MSVC). Tanpa library eksternal.

```bash
git clone <url-repo-kamu>
cd FileOrganizer
g++ -std=c++17 src/main.cpp -o organizer
./organizer          # Windows: organizer.exe
```

Build dan jalankan pengujian inti:

```bash
cmake -S . -B build -DBUILD_CORE_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

## 🧩 Arsitektur

| Modul | Tugas |
|---|---|
| `UI` | Menu dan input pengguna |
| `Scanner` | Menelusuri folder dan membaca info file |
| `Classifier` | Menentukan folder tujuan tiap file |
| `Mover` | Membuat folder, menangani konflik, memindahkan file |
| `Logger` | Mencatat perpindahan untuk log dan undo |
| `ConfigParser` | Membaca aturan kategori kustom |

## 📁 Struktur Proyek

```
FileOrganizer/
├── src/
│   └── main.cpp
├── config/
│   └── rules.txt
├── logs/
├── .gitignore
└── README.md
```

## 🗺️ Roadmap

- [x] Kerangka program dan menu utama
- [ ] Scanner dan validasi path
- [ ] Classifier berdasarkan ekstensi
- [ ] Mover dan penanganan konflik nama
- [ ] Logger dan undo
- [ ] Preview, mode tanggal dan ukuran
- [ ] Konfigurasi aturan kustom
- [ ] Pengujian dan perbaikan
- [ ] Ekstra: deteksi duplikat, statistik, GUI

## 🤝 Kontribusi

Saran dan masukan sangat diterima. Buka **Issue** untuk usul fitur atau laporan bug, atau kirim **Pull Request**.

## 📄 Lisensi

Belum ditentukan.
