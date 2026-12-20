# Hasil uji Taskmgr++ v1.0.0

Distribusi GPL-3.0-only · Windows 10 x64 build 19044 · Carbon · 122 × 30 sel

**665 pemeriksaan lulus, 0 gagal.** Build ini mencantumkan **hllstr** sebagai pengembang pada layar About dan properti EXE. Aplikasi menyertakan GPL v3 dan pemberitahuan runtime MinGW-w64 di dalam EXE, di samping pemberitahuan Goose dan LLVM. Ukuran EXE 374.272 byte atau 365,5 KiB. Versi Windows ini belum ditandatangani secara digital.

## Penggunaan memori

Tes stabilitas menjalankan 40 putaran selama 36,45 detik di jendela produksi yang disembunyikan. Sebanyak 520 penekanan Tab, 80 penekanan F8 dan 1.600 pesan roda mouse dikirim ke instance uji. Pengamat mencatat delapan sampel dan nol peringatan sumber daya.

| Pengukuran | Terendah | Tertinggi | Terakhir |
|---|---:|---:|---:|
| Working set privat | 2,699 MiB | 2,965 MiB | 2,879 MiB |
| Working set total | 12,38 MiB | 12,64 MiB | 12,56 MiB |
| Commit privat | 7,02 MiB | 7,34 MiB | 7,34 MiB |
| Objek GDI | 15 | 15 | 15 |
| Handle | 407 | 411 | 408 |

Working set total mencakup halaman yang bisa dibagikan. Puncak di antara sampel bisa lebih tinggi. Jumlah proses, ukuran jendela dan perangkat memengaruhi hasil.

## CPU dan scroll

Benchmark terpisah mengukur waktu CPU proses dibandingkan kapasitas empat prosesor logis. Sebagian fase idle bertepatan dengan tes stabilitas. Sebagian fase scroll bertepatan dengan pengujian ulang. Scroll memakai bitmap GDI di luar layar. Hasil tidak mencakup komposisi desktop atau latensi monitor.

| Skenario | Durasi | Rata-rata CPU | Puncak sampel CPU |
|---|---:|---:|---:|
| Idle | 60,00 detik | 0,033% | 0,391% |
| Scroll simulasi | 30,00 detik | 0,560% | 1,172% |

Pada 870 frame scroll, persentil ke-95 waktu pemrosesan input dan gambar adalah 3,416 ms. Maksimum terukur 63,305 ms.

## Cakupan

- Pemeriksaan sintaks, analisis statis Clang dan kompilasi Goose selesai tanpa temuan.
- Navigasi, 13 tab, delapan panel Performance, Mini Mode, bantuan, tema dan ukuran jendela minimum diuji. Nama pengembang dan atribusi hak cipta diperiksa pada dua ukuran jendela. Keempat dokumen di About → Licenses diuji sampai bagian akhir.
- Data simulasi mencakup urutan naik dan turun lintas kategori, anggota grup, pin, pencarian, nilai nol dan data yang belum tersedia. Pengujian memeriksa area klik **Memory** dan **Name**, pemulihan grup serta format RAM di jendela sempit dan Mini Mode.
- Statistik memori diperiksa bersama tampilan Other private dan Memory map. Pengujian jadwal tiga jam memakai waktu simulasi.
- Aksi proses memakai aplikasi uji Win32 yang diluncurkan oleh rangkaian tes. Permintaan tutup, sinyal keluar, penangguhan, pelanjutan, penghentian paksa dan Reduce memory terjadi pada proses uji tersebut. Skenario penyimpanan dokumen memakai dialog uji.
- Kondisi tidak merespons, relasi keluarga proses, penolakan akses dan status elevasi dimodelkan. Prompt UAC asli, perubahan Startup, kendali layanan dan pelacakan ETW berizin khusus tidak dicoba pada sesi ini.
- Suhu ACPI merupakan estimasi. Ketersediaan pembacaan bergantung pada firmware dan driver. [Panduan penggunaan](PANDUAN.md) menjelaskan cara menafsirkan data.

Angka di atas berasal dari satu perangkat uji. Gambar README memakai data demo dan tidak digunakan untuk pengukuran.
