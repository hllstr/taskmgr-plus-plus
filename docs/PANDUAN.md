# Panduan Taskmgr++ v1.0.0

[English overview](../README.md) · [Lisensi GPL v3](../LICENSE) · [Komponen pihak ketiga](../THIRD_PARTY.md)

**Windows x64 · Goose + Win32 · Carbon**

Didesain dan dikembangkan oleh **hllstr**.

Jalankan `Taskmgr++.exe` dari folder hasil ekstrak. Aplikasi membuka jendela sendiri dan tetap dapat berjalan hanya dengan file EXE. Tema dan konfigurasi tambahan memakai file di sebelahnya. Windows Task Manager tetap bisa dibuka dengan Ctrl+Shift+Esc.

## Mulai cepat

- Di bar atas, **Memory** menampilkan RAM sistem terpakai beserta persentasenya, misalnya `789 MB (10%)` atau `1.1 GB (15%)`. Warna mengikuti persentase. Di jendela sempit atau Mini Mode, tanda kurung bisa hilang untuk menghemat ruang.
- Buka **Processes** untuk melihat aplikasi menurut nama. Gunakan **F3** untuk mencari, **F6** untuk menahan urutan baris dan klik ganda pada proses untuk membuka **Properties**.
- Buka **Performance** untuk memilih salah satu dari delapan panel. Tekan **F5**, klik **Refresh** atau cari *Refresh* lewat **Ctrl+K** untuk memperbarui detail panel aktif.
- Tekan **F8** untuk masuk ke Mini Mode. Tekan **F8** lagi atau klik **Expand** untuk kembali.
- Lihat **Statistics** untuk memeriksa RAM Taskmgr++ sendiri. Tekan **M** untuk peta memori atau **O** untuk rincian Other private.
- Di **About**, klik **Licenses** atau tekan **L** untuk membuka GPL v3 dan pemberitahuan pihak ketiga di dalam EXE.
- Tekan **F1** untuk bantuan. Bila teks terpotong di jendela pendek, gunakan roda mouse, **PgUp** atau **PgDn**. **Home** dan **End** menuju awal dan akhir teks. Di Properties, panah atas dan bawah tetap memilih tindakan.

Versi 1.0.0 memakai folder dan `config.ini` sendiri. Pengaturan dan shortcut versi lama tetap terpisah. Lihat [hasil uji v1.0.0](HASIL-UJI.md) atau [daftar pintasan](#cara-pakai).

## End task

Pilih satu proses di **Processes** atau **Details**, lalu tekan **F9**. Untuk satu grup, pilih baris nama grup di **Processes**. Bisa juga klik kanan dan pilih **End task**.

- Taskmgr++ meminta aplikasi menutup secara normal. Selama aplikasi masih merespons, status permintaan ada di bar bawah. **Esc** menghentikan pemantauan. Permintaan yang sudah dikirim tetap berlaku.
- Jika muncul dialog simpan, jawab langsung di aplikasi. Selama jendela utama dinonaktifkan oleh dialog, Taskmgr++ menunggu jawaban tanpa hitung mundur. Setelah proses keluar, indikator dan pilihan lanjutan otomatis hilang. Jika dialog dibatalkan dan jendela utama aktif kembali, pemantauan berakhir tanpa memaksa aplikasi keluar.
- Jika Windows mendeteksi aplikasi tidak merespons atau proses tidak memiliki jendela yang bisa ditutup, Taskmgr++ dapat menawarkan **Wait**, **Cancel** dan **Force kill**. **Wait** melanjutkan pemantauan di bar bawah. **Cancel** adalah pilihan awal dan menghentikan pemantauan. Dialog tetap memeriksa kondisi target selama terbuka.
- Aplikasi bisa menutup jendelanya tetapi tetap bekerja di latar belakang. **Window closed** berarti jendela awal telah hilang atau disembunyikan. Gunakan tab **Details** untuk memeriksa proses yang tersisa.
- **Shift+F9** langsung membuka konfirmasi penghentian paksa. Periksa nama serta PID sebelum menyetujui. Perubahan yang belum disimpan bisa hilang.

### Tindakan grup

| Klik kanan nama grup | Cakupan |
|---|---|
| End task | Minta aplikasi menutup secara normal. Jika ada proses tanpa jendela yang masih hidup setelah jendela aplikasi tutup, cek jumlahnya di bar bawah. |
| Force kill group | Tinjau dan hentikan paksa anggota grup yang dipilih. |
| End process tree | Tinjau dan hentikan paksa proses induk beserta turunannya, termasuk yang berbeda nama. |
| Reduce memory for group | Buka daftar anggota yang memenuhi syarat pengurangan memori. |
| Mark all processes | Tambahkan anggota grup ke daftar yang ditandai. Tanda sebelumnya tetap ada. |

Untuk tindakan grup, Taskmgr++ mencatat anggota ketika menu dibuka atau pintasan ditekan. Anggota yang tersembunyi karena grup tertutup tetap terhitung. Proses senama di luar grup dan anggota yang baru muncul sesudahnya tidak otomatis ikut. **End process tree** memakai hubungan induk dan turunan saat daftar konfirmasi dibuat.

**F9** dan **Shift+F9** pada baris grup selalu berlaku untuk grup tersebut. Pada baris individu, jika ada proses bertanda, kedua pintasan membuka konfirmasi untuk daftar bertanda. Gunakan **Space** pada baris individu untuk menambah atau menghapus tanda. Klik kanan baris individu dan pilih **End task** untuk menargetkan proses itu saja.

### Akses dan hasil

Saat semuanya keluar, status bawah menampilkan jumlahnya. Jika ada kendala seperti akses ditolak atau proses terlindungi, dialog memerinci nama, PID, dan status. **Exited** berarti proses sudah keluar, **Pending** masih menunggu konfirmasi Windows, **Unavailable** berarti target tidak lagi bisa dicocokkan, dan **Failed** menandakan kesalahan operasi.

Jika Windows menolak akses (**Access denied**) dan Taskmgr++ belum berjalan sebagai admin, pilih **Run as administrator…**. Setelah UAC disetujui, jendela baru mencocokkan PID dan waktu pembuatan proses sebelum menawarkan konfirmasi baru. Jika waktu pembuatan awal tidak tersedia, pilih sendiri prosesnya di jendela baru. Proses kritis, proses terlindungi dan instance Taskmgr++ yang sedang melakukan tindakan tetap diblokir (**Protected**). Izin admin tidak menjamin semua proses dapat dihentikan.

## Reduce memory

Tekan **Ctrl+R** di jendela utama atau buka **Performance → Memory → Reduce memory**. Bisa juga lewat **Ctrl+K** lalu cari *Reduce memory*. Perintah ini membuka daftar untuk ditinjau. Tidak ada proses yang langsung diubah.

1. Untuk satu proses, klik kanan baris proses di **Processes** atau **Details** lalu pilih **Reduce memory for this process**. Untuk satu grup, klik kanan nama grup di **Processes** lalu pilih **Reduce memory for group**. Untuk beberapa proses, tandai dulu dengan **Space**, klik kanan satu baris proses, lalu pilih **Reduce memory for marked**. **Ctrl+R** selalu membuka cakupan seluruh aplikasi yang memenuhi syarat, terlepas dari tanda atau filter tabel.
2. Daftar menampilkan nama, PID dan working set total saat daftar dibuka, diurutkan dari yang terbesar. Semua target dalam cakupan dipilih pada awalnya. Gunakan **Clear selection** untuk mengosongkan pilihan, lalu klik baris atau tekan **Space** untuk memilih. **Home** kembali ke atas.
3. Pilihan awal adalah **Cancel**. Klik **Reduce memory** atau pilih baris tindakan itu dengan panah dan tekan **Enter** untuk menjalankan sekali. **Esc** membatalkan sebelum mulai. Saat berjalan, **Stop** atau **Esc** membatalkan sisa antrean. Proses yang sudah ditangani tetap berjalan.
4. Di hasil, **Trimmed** berarti Windows menerima permintaan. **Skipped** mencakup proses yang keluar, berubah identitas, tidak memiliki izin yang dibutuhkan atau masuk pengecualian. **Failed** berarti API pengurangan memori mengembalikan kegagalan. **Remaining** menunjukkan permintaan yang belum dicoba. Di bagian bawah panel Memory, ringkasan terakhir menampilkan nilai sebelum, sesudah dan perubahan dalam MiB.

### Membaca hasil

- **Available RAM** mengukur RAM seluruh sistem yang bisa digunakan kembali. Angkanya dipengaruhi aktivitas lain. Windows sudah memperhitungkan halaman standby dalam [jumlah RAM tersedia](https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/ns-sysinfoapi-memorystatusex).
- **Working sets** menjumlahkan working set proses dengan pasangan sampel yang valid. Halaman bersama bisa terhitung lebih dari sekali. Karena itu penurunan working set tidak selalu sama dengan kenaikan RAM yang tersedia. Angka di kolom Memory pada Processes juga bisa berbeda karena kolom tersebut mengutamakan working set privat.
- Aplikasi meminta Windows melepaskan halaman yang memungkinkan melalui [EmptyWorkingSet](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-emptyworkingset). Memori virtual aplikasi tetap dialokasikan. Aplikasi dapat [memuat kembali halaman yang dibutuhkan](https://learn.microsoft.com/en-us/windows/win32/memory/working-set), jadi efeknya dapat sementara dan akses berikutnya bisa lebih lambat.
- Gunakan saat memang perlu, misalnya untuk aplikasi yang lama tidak dipakai. Tidak ada pembersihan terjadwal, pemangkasan cache sistem, pengosongan daftar standby, permintaan admin otomatis, atau instalasi tambahan.

**Cakupan** — Hanya proses pada akun dan sesi yang sama. Taskmgr++ mengecualikan dirinya, proses kritis, proses terlindungi, executable di direktori Windows, pemilik jendela foreground saat pemeriksaan dan proses yang tidak dapat diverifikasi. Saat Taskmgr++ berada di depan, aplikasi yang sebelumnya dipakai bisa masuk daftar. Hapus centangnya jika ingin menjaga aplikasi tersebut tetap responsif. Daftar target tidak bertambah saat berjalan. PID dan waktu pembuatan diperiksa lagi tepat sebelum tindakan.

## Warna suhu CPU

Pada tema Carbon, baca angka di samping persentase CPU, termasuk di Mini Mode. Warna persentase mengikuti beban, sementara warna angka **ACPI ~** mengikuti estimasi suhu CPU. Aplikasi memakai derajat Celsius bulat sesuai angka yang terlihat.

| Estimasi suhu | Warna | Status |
|---|---|---|
| Di bawah 70 °C | Hijau | Good |
| 70–89 °C | Kuning | Warning |
| Mulai 90 °C | Merah | Critical |

Setiap batang grafik Thermal mengikuti suhu pada waktu sampel itu diambil. Angka minimum dan maksimum juga memiliki warna masing-masing. Pada jendela lebar, legenda muncul di atas grafik. Aturan ini tetap berlaku pada grafik Block, Braille dan ASCII. Angka N/A dan zona ACPI yang tidak dikenali sebagai sumber estimasi CPU tetap netral. Carbon Classic mempertahankan tampilan monokrom.

Batas ini dipilih untuk membantu membaca grafik. Batas termal perangkat ditentukan oleh produsen. Taskmgr++ tidak mengubah pengaturan daya atau pendinginan.

## Estimasi suhu CPU

Di ThinkPad X270, **ACPI ~52°C** berarti Windows melaporkan sekitar 52 °C pada zona termal THM0. Angka ini dipakai sebagai petunjuk suhu di area CPU. Pengukuran langsung CPU Package dan suhu masing-masing inti belum tersedia. Nilai berasal dari firmware, tanpa perhitungan berdasarkan utilisasi CPU. Tanda **~** menandai estimasi.

- **Bar atas** menampilkan estimasi di sebelah pemakaian CPU, termasuk di Mini Mode. Pada jendela sempit, label ACPI disingkat menjadi tanda ~.
- **Performance → CPU** menampilkan suhu di sebelah frekuensi. Uptime dan nama sumber suhu ada di bagian System activity.
- **Performance → Thermal** menampilkan grafik suhu, nama zona dan rentang minimum–maksimum selama aplikasi berjalan.
- **System info** mencantumkan estimasi bersama nama zona lengkap.

Aplikasi memakai sampel suhu yang sama dengan grafik ACPI. Jika sampel hilang, angka kembali ke N/A hingga zona itu terbaca lagi. Pada keluarga perangkat lain, nama THM0 saja tidak cukup untuk mengaitkan zona ke CPU. Aplikasi bisa memakai zona dengan nama yang secara eksplisit menyebut CPU.

Suhu GPU dicoba lewat driver grafis Windows yang sudah ada. Perangkat yang tidak melaporkan data, termasuk Intel HD 520 dengan driver WDDM 2.1 pada laptop uji, tetap menampilkan N/A. Tidak perlu memasang driver atau aplikasi tambahan untuk menjalankan versi ini.

## Detail Performance

Buka **Performance** lalu klik salah satu dari delapan panel. Dengan keyboard, pilih panel memakai tombol panah lalu tekan **Enter**. Di dalam detail, klik nama panel di atas grafik atau tekan **← / →** untuk berpindah. **Esc** atau **Overview** kembali ke ringkasan.

Pada jendela sempit, pasangan data turun ke satu kolom. Jika ada baris yang belum terlihat, gunakan roda mouse, bilah gulir, **↑ / ↓**, **PgUp / PgDn**, atau **Home / End**. Tombol **F5** meminta pembacaan ulang informasi perangkat di panel terbuka. Grafik dan sensor langsung mengikuti jadwal pembaruan aplikasi.

| Panel | Yang bisa dilihat |
|---|---|
| CPU | Beban tiap prosesor logis, rata-rata per inti fisik, frekuensi, cache L1–L3, virtualisasi, jumlah proses, thread dan handle. |
| Memory | RAM terpasang, terpakai dan tersedia, cache, commit saat ini, batas dan puncaknya, paged pool dan non-paged pool, slot, kecepatan dan jenis modul. |
| GPU | Beban tiap engine, penggunaan memori dedicated dan shared, batas memori adapter utama, versi dan tanggal driver, resolusi dan refresh rate. |
| Disk | Aktivitas dan kecepatan baca/tulis tiap disk, antrean, waktu respons dan operasi per detik saat tersedia, model, bus, TRIM, kapasitas dan ruang kosong. |
| Network | Laju kirim dan terima, kecepatan link, total byte dan paket, error, paket yang dibuang, MTU serta alamat IP lokal per adapter aktif. |
| Battery | Status tiap baterai, sisa daya, kapasitas penuh dan desain, rasio keduanya, tegangan, daya, kimia dan jumlah siklus. |
| Thermal | Suhu tiap zona ACPI dan rentang hasil pengamatan sejak aplikasi dibuka. Suhu GPU tampil jika dilaporkan driver. |
| System | Versi dan build Windows, uptime, proses, thread, handle, model perangkat, BIOS dan sumber pembacaan sensor. |

**Privasi** — Panel Network bisa menampilkan alamat IPv4 dan IPv6 lokal. Periksa sebelum membagikan tangkapan layar. Informasi perangkat dibaca di komputer ini. Tidak ada driver tambahan yang dipasang.

**Arti N/A** — Sebagian angka membutuhkan dua sampel. Nilai yang belum tersedia atau tidak dilaporkan perangkat tetap N/A. Waktu respons disk juga N/A saat tidak ada transfer. Rincian sumber dan batas pengukuran ada di [laporan uji](HASIL-UJI.md).

## Pembaca sensor yang lebih ringan

Saat mulai, Taskmgr++ mencoba mengenali penghitung sensor lewat data registrasi lokal pada Windows 10 x64 build 19044. Cara ini menghindari permintaan daftar nama lengkap ke Windows. Pemeriksaan hanya membaca data. Tidak ada pengubahan registry atau penyimpanan ID ke disk.

Buka **About** untuk melihat pembaca yang sedang aktif.

| Sumber | Arti |
|---|---|
| **PerfLib V2 + PerfDisk** | Jalur baru. CPU per inti, frekuensi, GPU dan VRAM dibaca langsung lewat PerfLib V2. Suhu zona ACPI punya kueri sendiri. Disk tetap dibaca lewat PerfDisk. |
| **Direct / local IDs** | Jalur 0.3.2 memakai ID lokal dan pembaca registry untuk semua sensor. |
| **Direct / dictionary** | Aplikasi mencari ID lewat daftar lengkap, misalnya pada build Windows lain. |
| **PDH fallback** | Pembaca cadangan saat kueri langsung tidak cocok atau tidak tersedia. |

Semua jalur memakai jadwal tampilan yang sama. Jika pembaca baru gagal saat berjalan, aplikasi menahan nilai terakhir selama pembaca lama mengambil sampel awal. Penghitungan laju dilanjutkan sesudah ada sepasang sampel yang cocok.

Buka **Statistics** lalu tekan **O** untuk memeriksa pemakaian heap di EXE biasa. Pelacakan tahap alokasi hanya ada di program pengujian terpisah.

## Statistics dan About

Lewat sidebar atau **Ctrl+K**, pilih **Statistics** untuk mengukur instance Taskmgr++ yang sedang dibuka. Angka di panel utama berlaku untuk PID yang tertera. Ringkasan di paling atas tetap menunjukkan pemakaian seluruh komputer.

| Tampilan | Arti |
|---|---|
| Private RAM | Halaman RAM privat milik Taskmgr++. Persentase menunjukkan porsinya dari Total RAM. Warna berubah dari hijau ke kuning pada 5 MB dan ke merah pada 6 MB. |
| Shareable RAM | Halaman RAM yang dapat dibagikan, termasuk kode pustaka. Persentase memakai Total RAM sebagai pembagi. Sebagian mungkin hanya dipakai oleh satu proses saat itu. |
| Total RAM | Private RAM ditambah Shareable RAM dari satu snapshot. Pembulatan per angka dapat menghasilkan selisih 0,01 MiB. |
| Private commit | Memori virtual privat yang telah dijamin Windows. Nilainya bisa mencakup data di luar RAM. Jangan tambahkan ke Total RAM. |
| Private RAM 60 s | Rata-rata dan puncak dari sampel yang tersedia selama 60 detik terakhir. Skala awal 5 MB (sekitar 4,8 MiB) dan bertambah saat diperlukan. Waktu tanpa sampel dibiarkan kosong. |
| Process activity | CPU, waktu CPU, GPU, thread, handle, objek GDI dan USER, laju baca/tulis I/O serta jumlah page fault sejak proses dimulai. I/O bisa mencakup perangkat. GPU yang belum dilaporkan Windows muncul sebagai N/A. |

**1 MiB = 1.048.576 byte.** Satu MB desimal adalah 1.000.000 byte. Puncak di kartu Total RAM dihitung Windows sejak proses dibuka. Setiap sampel baru muncul sekitar satu detik saat tab aktif. Interval dapat lebih panjang di latar belakang. Pengecekan halaman RAM berhenti saat beralih tab, masuk Mini Mode atau meminimalkan aplikasi.

**Private RAM by use** memisahkan data proses, tabel dan teks, riwayat aplikasi, dua grid tampilan, buffer sensor, bagian privat EXE dan pustaka, stack thread UI, serta kategori **Other private**. Hanya halaman utuh dalam alokasi yang diketahui yang diberi nama buffer. Beberapa objek kecil dapat berada dalam halaman yang sama. Bagian yang belum diketahui pemiliknya termasuk heap, alokasi campuran, dan sebagian alokasi Windows. Angka kategori mengukur RAM yang sedang ditempati, sehingga kapasitas buffer yang belum disentuh tidak ikut dihitung.

### Bedah Other private

Klik **Other private ›** di **Statistics** atau tekan huruf **O**. Aplikasi mengambil snapshot baru dan menahannya sampai F5. Angka bisa berbeda dari tampilan live sebelumnya. **Of Other** menunjukkan porsi dari Other private. **Of private** menunjukkan porsi dari seluruh RAM privat proses Taskmgr++. Tekan **Esc** atau **O** untuk kembali. **Ctrl+C** menyalin ringkasan dalam format teks.

Empat baris teratas memerinci bagian dari heap bawaan yang masuk Other private. Heap adalah area alokasi dinamis yang juga dapat dipakai pustaka. Tabel menghitung ukuran **halaman RAM**. Setiap halaman hanya dihitung sekali.

| Kelompok | Cara membaca |
|---|---|
| Busy blocks | Windows melaporkan blok yang sedang dipakai, tanpa blok bebas pada halaman itu. |
| Mixed blocks | Sebagian halaman berisi blok terpakai dan sebagian berisi blok bebas. |
| Free blocks | Ada blok bebas tanpa blok terpakai yang dilaporkan. Ruang ini bisa dipakai kembali dan masih ada di RAM saat diukur. |
| Heap structure | Halaman dalam wilayah heap tanpa rincian blok yang berhasil dicocokkan. |
| Buffer edges | Bagian awal atau akhir buffer aplikasi yang berbagi halaman dengan alokasi lain atau sisa ruang. |
| Other heaps * | Perkiraan berdasarkan kecocokan alamat dasar dengan handle heap lain. |
| Worker stacks * | Perkiraan berdasarkan rentang baca/tulis di atas guard page. |
| Mapped pages | Halaman privat dalam pemetaan memori. |
| Sampler | Buffer QueryWorkingSet yang ikut terlihat ketika pengukuran dilakukan. |
| Unclassified | Halaman yang belum bisa dikenali dengan cukup andal. |

Di bawah tabel, **Default heap** merinci **byte** dalam empat kelompok teratas. Angka ini sudah termasuk di dalam tabel. Busy dan Free menjumlahkan bagian data blok yang beririsan dengan halaman tersebut. Remainder mencakup ruang pengelolaan heap, alignment dan bagian lain yang tidak masuk data blok. Ukuran blok Busy dibagi menjadi kurang dari 1 KiB, 1 hingga kurang dari 16 KiB, dan setidaknya 16 KiB. Kolom ini tidak bisa menentukan fitur atau fungsi pemilik setiap alokasi. Total yang ditampilkan bisa berbeda 0,1 KiB akibat pembulatan.

Aplikasi hanya memeriksa metadata blok pada heap bawaan prosesnya sendiri lewat [HeapWalk](https://learn.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-heapwalk) dan [PROCESS_HEAP_ENTRY](https://learn.microsoft.com/en-us/windows/win32/api/minwinbase/ns-minwinbase-process_heap_entry). Windows mengunci heap sebentar selama pemeriksaan. Jika pemeriksaan tidak selesai, baris terkait menampilkan N/A dan halaman tanpa kecocokan tetap masuk Unclassified. Jika rentang blok tumpang tindih, rincian byte tidak ditampilkan. [Handle heap tambahan](https://learn.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-getprocessheaps) hanya dipakai sebagai petunjuk numerik. Fitur ini tidak mengosongkan RAM atau membaca isi data alokasi.

### Kontrol Statistics dan About

| Tombol | Fungsi |
|---|---|
| O di Statistics | Periksa Other private atau kembali ke ringkasan live. |
| M di Statistics | Buka **Memory map** atau kembali ke ringkasan live. Tampilan ini menahan satu snapshot agar baris tidak berpindah saat dibaca. |
| S di Memory map | Urutkan berdasarkan RAM privat atau total dari terbesar ke terkecil. |
| F5 | Ambil snapshot baru. Di Memory map posisi baca tetap dipertahankan sejauh tersedia. |
| Ctrl+C | Salin ringkasan yang sedang terlihat. Di Memory map seluruh tabel disalin sebagai teks dengan pemisah tab, termasuk nama DLL tanpa path. |
| Enter | Beralih antara Statistics dan About. |
| L di About | Buka **Licenses**. Pilih Taskmgr++, Goose, LLVM atau MinGW-w64 lalu tekan Enter. Gulir dengan roda mouse atau PgUp dan PgDn. Esc menutup pembaca. |
| Esc di Memory map atau Other private | Kembali ke Statistics. |
| Roda mouse, ↑ ↓, PgUp, PgDn, Home, End | Gulir daftar atau baca bagian bawah pada jendela kecil. |

**About** menampilkan nama pengembang **hllstr**, versi, build Windows, tema dan font, PID, sumber data proses dan sensor, status tracing opsional serta interval refresh. Lisensi Taskmgr++ dan ketiga pemberitahuan pihak ketiga bisa dibaca langsung dari EXE. Paket portable juga menyertakan `LICENSE` dan folder `licenses`.

### Cara kerja pembacaan RAM

Taskmgr++ menggunakan [QueryWorkingSet](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-queryworkingset) dan [bit Shared](https://learn.microsoft.com/en-us/windows/win32/api/psapi/ns-psapi-psapi_working_set_block) untuk memisahkan halaman privat dari yang bisa dibagikan. [VirtualQuery](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualquery) membantu mengenali halaman EXE dan DLL. [PROCESS_MEMORY_COUNTERS_EX](https://learn.microsoft.com/en-us/windows/win32/api/psapi/ns-psapi-process_memory_counters_ex) menyediakan commit privat, puncak total, dan page fault. Pengelompokan modul dibatasi hingga 183 entri individual. Sisanya digabung agar total tetap utuh.

## Monitoring hardware

Di Windows yang sesuai, aplikasi meminta penghitung yang diperlukan lewat [PerfLib V2](https://learn.microsoft.com/en-us/windows/win32/perfctrs/using-the-perflib-functions-to-consume-counter-data). PhysicalDisk tetap memakai [HKEY_PERFORMANCE_DATA](https://learn.microsoft.com/en-us/windows/win32/perfctrs/using-the-registry-functions-to-consume-counter-data). Jika aplikasi beralih ke pembaca cadangan, pemakaian RAM bisa naik.

## Pengaturan dan pemantauan

Tampilan awal memakai Carbon, font Auto 14 px, heatmap aktif dan grafik Block 60 detik. Opsi di bawah bisa diubah secara terpisah di **Settings**. Pilih **Save settings** untuk menyimpannya di folder versi ini.

### Urutan tabel dan umur proses

- Di **Processes**, klik **CPU**, **Memory**, **Disk**, **Network** atau **GPU** untuk mengurutkan semua proses dari nilai terbesar. Tiap proses mendapat satu baris, termasuk anggota grup tertutup. Klik lagi untuk membalik urutan. Angka yang belum tersedia tetap di bawah. Tanda pin tetap terlihat tanpa mengubah peringkat.
- Klik **Name** untuk kembali ke **Apps**, **Background processes** dan **Windows processes**. Grup yang sebelumnya dibuka atau ditutup kembali seperti semula. Proses yang disematkan kembali berada di atas kategori masing-masing. Klik **Name** lagi untuk membalik urutan nama.
- **Auto freeze** menahan urutan di Processes dan Details saat memilih baris, menavigasi dengan keyboard, atau menggulir. Label HOLD muncul di bawah tabel. Angka tetap berubah. Urutan kembali live setelah sekitar 1,5 detik tanpa interaksi yang relevan. Saat tombol mouse masih ditahan atau menu terbuka, urutan tetap terkunci. Esc melepas HOLD setelah menu ditutup. Klik header untuk mengurutkan langsung.
- **F6** menahan urutan secara manual sampai dilepas. Saat urutan ditahan, proses baru menunggu sampai tabel kembali live. Baris yang sudah berakhir kehilangan target aksinya. Sesudah penanda singkat menghilang, baris itu dapat tetap bertuliskan Exited selama urutan terkunci.
- **Uptime** di Details menunjukkan waktu berlalu sejak proses dibuat. Klik header untuk mengurutkan. Klik ganda proses untuk melihat waktu mulai, Uptime dan CPU time di Properties. Proses yang belum diketahui waktu pembuatannya menampilkan N/A.

### Penanda singkat

**Process highlights** memberi tanda saat perubahan teramati. Daftar pertama tidak dianggap sebagai sekumpulan proses baru. Carbon Classic mempertahankan warna monokrom.

| Tanda | Warna Carbon | Arti |
|---|---|---|
| + | Hijau | Proses baru, sekitar 3 detik |
| − | Merah | Proses yang baru keluar dari daftar yang sedang ditampilkan, sekitar 3 detik |
| ! | Kuning | CPU atau GPU naik setidaknya 20 poin persentase, atau RAM privat naik setidaknya 64 MiB dalam dua sampel berurutan. Tampil sekitar 2 detik. |

Waktu tampilan mengikuti siklus refresh. Proses yang lahir dan berakhir di antara dua sampel dapat terlewat. Sampai 64 baris keluar disimpan sementara dalam RAM untuk tampilan saat ini. Pindah halaman, mencari atau mengurutkan ulang akan menghapusnya. Penanda tidak membuat log, daftar lonjakan, atau notifikasi. Tanda pilihan beberapa proses mendapat prioritas.

### Interval otomatis

| Kondisi saat Adaptive refresh aktif | Interval metrik utama |
|---|---|
| Berinteraksi dengan aplikasi | 250 ms |
| Tetap di depan tanpa input selama 5 detik | 1 detik |
| Jendela lain di depan | 2 detik |
| Diminimalkan | 5 detik |

Saat Adaptive refresh dimatikan, interval utama kembali ke 250 ms dan 2 detik saat diminimalkan. Pembacaan yang lebih lambat seperti baterai tidak dipercepat. Suhu ACPI diperiksa sekitar 5 detik sekali di luar Performance dan System info saat mode adaptif aktif. Grafik dapat menunjukkan celah pada periode sampel yang lebih jarang.

## Tampilan Carbon

Judul dan nilai utama memakai huruf tebal. Teks biasa, keterangan dan angka yang tidak tersedia memakai tingkat kecerahan berbeda. Baris pilihan memiliki garis terang di kiri. Pada halaman Performance, label **Good**, **Warning**, dan **Critical** melengkapi warna. Batas ini dipilih untuk membantu membaca beban dengan cepat. Beban yang tinggi dapat muncul saat program bekerja normal.

| Metrik | Hijau | Kuning | Merah |
|---|---|---|---|
| CPU, RAM, GPU, aktivitas disk sistem | <70% | 70–89% | ≥90% |
| Sisa baterai | >25% | 11–25% | ≤10% |
| CPU dan GPU tiap proses | 0,5–<25% | 25–<50% | ≥50% |
| RAM tiap proses dari RAM fisik | 1–<10% | 10–<25% | ≥25% |

- Grafik menyimpan jejak kuning dan merah pada riwayat sampel. Laju jaringan, zona ACPI tanpa identifikasi CPU dan nilai yang tidak tersedia tetap netral. Kolom proses memakai heatmap yang dapat dimatikan. Nilai kecil di bawah ambang pertama tetap netral.
- **Not responding** serta event **Error** atau **Critical** tampil merah. Event **Warning** tampil kuning. Status aktif seperti **Running** tampil hijau. Layanan yang berhenti tetap abu-abu karena bisa memang sedang tidak diperlukan.
- Tekan **Ctrl+T** untuk mencoba Carbon, Carbon Classic (palet lama), Slate atau tema dari folder themes. Semua palet bawaan tersedia saat hanya file EXE yang dijalankan.
- Tekan **Ctrl +** atau **Ctrl −** di tampilan penuh untuk mengatur ukuran 12–22 px. **Ctrl 0** mengembalikan ukuran ke 14 px. Pengaturan otomatis memakai JetBrainsMono NFM jika tersedia, kemudian mencoba JetBrains Mono, Cascadia Mono, Consolas dan Lucida Console. Font tambahan tidak dipasang oleh aplikasi.
- Klik **Settings → Typeface** untuk mengganti font. Klik **Save settings** di halaman yang sama agar pilihan bertahan setelah aplikasi ditutup. Ukuran mengikuti skala DPI Windows.

## Cara pakai

1. Buka **Processes**. Nama diurutkan A–Z per kategori. Klik nama grup untuk membuka anggota. Klik kolom lain untuk mengurutkan proses secara individual. Klik **Name** untuk kembali ke kategori. Panah kiri/kanan menggeser kolom saat layar sempit.
2. Tekan **F3** atau **/**, ketik nama atau PID, lalu Enter. Esc menghapus filter. Klik kanan satu proses untuk melihat perintah. Klik ganda membuka Properties.
3. Tekan **F6** untuk menahan posisi baris sambil tetap melihat perubahan angka. Tekan lagi untuk kembali ke pengurutan live.
4. Buka **Performance**. Pilih panel untuk detail dan tekan Esc untuk kembali. Panel atas juga bisa diklik. Tekan **F8** untuk masuk atau keluar dari Mini Mode.
5. Untuk mengganti tema, buka **Settings**, pilih Theme, lalu Save settings. File INI memakai warna RGB enam digit. Tambahkan file tema dengan menyalin salah satu contoh ke folder `themes`. Konfigurasi disimpan hanya saat diminta.

| Tombol | Fungsi |
|---|---|
| F1 | Lihat bantuan |
| F8 | Masuk atau keluar Mini Mode |
| Ctrl+R | Tinjau daftar Reduce memory |
| Ctrl+T | Coba tema berikutnya |
| Ctrl + / Ctrl − / Ctrl 0 | Perbesar, perkecil, reset ukuran huruf |
| Ctrl+K | Cari halaman dan tindakan |
| Tab / Shift+Tab | Pindah halaman |
| Ctrl+B | Lipat atau buka sidebar |
| Ctrl+N | Buka program atau path |
| F5 | Perbarui tampilan |
| Space, Ctrl+klik, Shift+klik | Tandai, pilih beberapa proses, pilih rentang |
| Shift+F10 | Menu konteks |
| F9 atau Delete | End task untuk grup, daftar bertanda, atau satu proses. |
| Shift+F9 atau Shift+Delete | Buka konfirmasi Force kill. |
| [ dan ] | Halaman sebelumnya dan berikutnya di Event log |
| Alt+F4 atau F10 | Keluar dari Taskmgr++ |

Seret area kosong di title bar untuk memindahkan jendela. Klik ganda di sana untuk memaksimalkan atau mengembalikan ukuran. Seret tepi dan sudut untuk resize. Interval aktual metrik utama terlihat di bawah tabel Processes dan Details. Sampel yang memerlukan beberapa pengukuran butuh waktu untuk terisi.

## Baca angka dengan benar

- Kolom **Memory** di Processes memakai Working Set - Private saat tersedia. Sebelum counter siap atau bila gagal, angka dapat memakai working set total. **Details** menunjukkan working set total dan I/O umum. CPU menggunakan selisih waktu kerja dari semua prosesor. Hasil dapat berbeda dari Windows Task Manager.
- **App history** menggabungkan data berdasarkan nama executable sejak Taskmgr++ dibuka. Peak RAM menunjukkan puncak sampel per proses. Riwayat tetap di RAM dan hilang saat keluar.
- **Disk / Network per proses** bersifat opsional. Buka Settings → Process disk / net untuk menjalankan sesi ETW sementara. Jika akses ditolak, aplikasi menawarkan jendela admin terpisah. Aktifkan ulang secara manual di sana. Counter bisa melewatkan thread singkat dan event yang hilang. Tutup aplikasi secara normal untuk menghentikan sesi. Data ini hanya perkiraan throughput. Grafik sistem memakai sumber berbeda.
- **GPU** memakai counter Windows, ditujukan terutama untuk satu adapter. **Thermal** menampilkan pembacaan zona ACPI jika ada. Estimasi CPU memakai zona ACPI yang dikenali. Suhu GPU dan indikator Power usage per proses yang belum didukung tampil sebagai N/A. Status baterai dan kapasitas per pack bergantung pada laporan Windows.
- **Network** mencantumkan endpoint TCP dan UDP beserta PID. **Event log** menampilkan ringkasan entri System dan Application, 50 per halaman. Gunakan menu klik kanan untuk filter dan membuka Event Viewer.

## Kontrol proses dan Windows

- Lihat [End task](#end-task) untuk cakupan grup, permintaan akses admin, dan pemantauan status jendela. Semua penghentian paksa membutuhkan konfirmasi.
- **Suspend** menahan thread yang ada saat tindakan dilakukan. Gunakan Resume di instance yang sama. Menangguhkan aplikasi yang memegang resource bersama bisa menghambat aplikasi lain. Jangan paksa tutup Taskmgr++ ketika ada proses yang sedang ditangguhkan.
- **Restart** meminta aplikasi menutup jendela. Jika berhasil keluar dalam 15 detik, executable dibuka kembali tanpa argumen asli. **Properties** dapat menampilkan argumen sensitif. Periksa sebelum menyalin.
- **Startup** membaca Run dan folder Startup umum. Untuk entri Windows 10 dengan status yang dikenali, Enter membuka konfirmasi untuk mengganti status. Enter lagi dapat membalikkan perubahan. Entri tanpa format yang dikenali diteruskan ke Windows Startup Apps. Startup terpaket tertentu mungkin hanya terlihat di Settings Windows. Nilai status mengikuti format internal Windows yang dapat berubah.
- **Services** menyediakan Start, Stop dan Restart lewat menu. Perubahan dapat berdampak ke aplikasi dan layanan terkait. Gunakan hanya pada layanan yang dipahami. Program tidak menghentikan dependensi otomatis.
- Aplikasi dimulai dengan izin akun saat ini. Perintah **Open as administrator** membuka jendela baru melalui UAC. Tidak ada tindakan tertunda yang dijalankan otomatis di sana. Aplikasi tidak memasang driver, service atau plugin.
- Versi ini belum ditandatangani secara digital. File dan laporan pengujian disertakan untuk pemeriksaan.

### Referensi teknis

Implementasi x64 mencoba membaca satu snapshot proses menggunakan [NtQuerySystemInformation](https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-ntquerysysteminformation). Struktur internal [SYSTEM_PROCESS_INFORMATION](https://ntdoc.m417z.com/system_process_information) dapat berubah antarversi Windows. Taskmgr++ memeriksa ukuran data dan identitas prosesnya sendiri, lalu kembali ke Toolhelp jika pemeriksaan gagal. Tindakan tetap memverifikasi target melalui handle proses.

Pencatatan throughput opsional mengacu pada [event disk](https://learn.microsoft.com/en-us/windows/win32/etw/diskio-typegroup1), [TCP](https://learn.microsoft.com/en-us/windows/win32/etw/tcpip-typegroup1) dan [UDP](https://learn.microsoft.com/en-us/windows/win32/etw/udpip-typegroup1) di Windows. Lihat juga [Run keys](https://learn.microsoft.com/en-us/windows/win32/setupapi/run-and-runonce-registry-keys) dan [pengaturan startup Windows](https://support.microsoft.com/en-us/windows/configure-startup-applications-in-windows-115a420a-0bff-4a6f-90e0-1934c844e473).
