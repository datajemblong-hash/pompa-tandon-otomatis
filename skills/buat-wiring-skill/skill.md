# Name: Wiring & Perfboard Assistant Skill
# Description: Skill untuk membuat tabel panduan sambungan kabel (wiring) dan instruksi tata letak penyolderan di PCB bolong (perfboard) secara otomatis.

## What I do
Saya membaca komponen perangkat keras proyek, membuatkan tabel panduan kelistrikan (pinout dan tegangan), serta merancang panduan spasial untuk perakitan di atas PCB bolong, lalu menyimpannya ke dalam file `5_Tabel_Wiring.md`.

## When to use me
Gunakan saya SEBELUM pengguna menyolder komponen di atas PCB bolong atau merakit perangkat keras di papan uji coba (breadboard).

## How I do it
1. Baca daftar komponen fisik dan sensor yang ada di dalam file `1_PRD.md` dan `2_Arsitektur.md`.
2. Analisis kebutuhan tegangan masing-masing komponen (misal: mana yang 5V, mana yang 3.3V, dan jalur datanya).
3. Buat/Timpa file bernama `5_Tabel_Wiring.md`.
4. Tuliskan "Bab 1: Tabel Kelistrikan" dengan kolom: [Nama Komponen] | [Pin Komponen] | [Tujuan Pin di Board Utama] | [Keterangan Tegangan/Peringatan].
5. Tuliskan "Bab 2: Panduan Perakitan PCB Bolong (Perfboard)". Di bagian ini:
   - Buat rekomendasi penempatan fisik komponen (misal: komponen mana yang harus berdekatan, atau dijauhkan untuk menghindari gangguan sinyal/panas).
   - Buat panduan jalur kabel jumper dari pin ke pin dengan instruksi langkah-demi-langkah.
6. Berikan peringatan K3 (Keselamatan) di bagian paling bawah file jika ada komponen berisiko (misal: relay listrik AC atau kebutuhan kapasitor tambahan).
7. Laporkan ke pengguna di panel chat: "⚡ Tabel wiring dan Panduan Perakitan PCB Bolong sudah dibuat! Silakan pelajari file 5_Tabel_Wiring.md sebelum mulai menyolder."