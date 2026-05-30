# Status Proyek & Sprint Timeline

## 📊 Ringkasan Progress
*   **Status Proyek:** Implementasi Firmware & Verifikasi Sukses (90% Selesai)
*   **Fase Saat Ini:** Hari 5 - Persiapan Instalasi Lapangan & Mitigasi Hardware

---

## 📅 Target Sprint Harian (5 Hari)

- `[x]` **Hari 1: Analisis Konsep & Penyusunan Dokumen Proyek**
    - `[x]` Wawancara kebutuhan pengguna dan penyesuaian masalah (leak tusen klep & sumur kering).
    - `[x]` Pembuatan dokumen PRD, Arsitektur, Daftar Belanja, dan Troubleshooting.
    - `[x]` Penyusunan aturan pengembangan AI (`agents.md`).

- `[x]` **Hari 2: Instalasi IDE & Pembuatan Boilerplate Kode**
    - `[x]` Setup proyek PlatformIO dengan konfigurasi `platformio.ini` yang sesuai untuk ESP8266.
    - `[x]` Penulisan kerangka program dasar (setup pin, deklarasi ISR untuk flow sensor YF-S201).
    - `[x]` Verifikasi kompilasi program kosong.

- `[x]` **Hari 3: Implementasi Logika State Machine Utama**
    - `[x]` Coding logika `STATE_IDLE` dan transisi otomatis berdasarkan Switch Pelampung.
    - `[x]` Coding fitur **Siklus Pencegahan Kehilangan Pancingan (1 Jam / 10 Liter)**.
    - `[x]` Coding proteksi **Lost Prime** (30 detik awal) dan **Dry-Running** (sumur kering / low flow rate).
    - `[x]` Coding mode **Cooldown** (15 menit pemulihan sumur) dan status tampilan serial/web.

- `[x]` **Hari 4: Pengujian di Atas Meja & Dashboard Web (STA+AP)**
    - `[x]` Integrasi Web Dashboard premium (Glassmorphic Dark Mode) dengan WebSocket untuk pembaruan real-time.
    - `[x]` Penggabungan mode Wi-Fi ganda (AP + STA) untuk jaminan akses berkelanjutan.
    - `[x]` Penyediaan pembaruan nirkabel terproteksi (Web OTA Update via `/update`).
    - `[x]` Verifikasi kompilasi sukses 100% tanpa eror atau warning.

- `[ ]` **Hari 5: Instalasi Lapangan & Mitigasi Hardware**
    - `[ ]` Penggantian Tusen Klep (Foot Valve) kuningan pada sumur jika diperlukan.
    - `[ ]` Pemasangan modul RC Snubber pada kontak relay pompa AC.
    - `[ ]` Pemasangan rangkaian pembagi tegangan (voltage divider) pada pin data YF-S201.
    - `[ ]` Integrasi penuh ke dalam box panel dan komisioning sistem di sumur/tandon sesungguhnya.
