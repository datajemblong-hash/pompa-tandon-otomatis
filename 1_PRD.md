# Product Requirements Document (PRD) - Kontrol Pompa Air & Proteksi Dry-Running

## 1. Pendahuluan & Latar Belakang
Proyek ini bertujuan untuk membangun sistem kontrol pompa air otomatis berbasis mikrokontroler ESP8266 untuk mengisi tandon air dari sumur. Sistem ini dirancang untuk mengatasi karakteristik sumur yang memiliki debit air terbatas (cepat surut) serta pipa hisap yang mengalami kebocoran halus pada tusen klep (foot valve), yang menyebabkan hilangnya pancingan air jika pompa mati terlalu lama.

## 2. Fitur Utama Sistem
*   **Pengisian Otomatis:** Mengaktifkan pompa secara otomatis ketika Switch Pelampung mendeteksi tandon membutuhkan air, dan mematikannya saat tandon penuh.
*   **Siklus Pencegahan Kehilangan Pancingan (Preventative Priming Cycle):**
    *   Jika pompa tidak aktif (idle) selama 1 jam, dan tandon tidak dalam kondisi penuh, ESP8266 akan menyalakan pompa secara berkala hingga sensor aliran air **YF-S201** membaca volume air mengalir sebanyak **10 Liter**.
    *   Fitur ini mencegah air di pipa hisap turun habis akibat kebocoran halus pada tusen klep, sehingga tidak perlu memancing pompa secara manual.
*   **Proteksi Dry-Running (Sumur Kering):**
    *   Jika pompa aktif namun aliran air mengecil/habis (< 2 L/min) selama 10 detik berturut-turut, ESP8266 akan mematikan pompa untuk melindungi motor dari overheat.
    *   Sistem akan masuk ke mode *Cooldown* selama 15 menit untuk memberikan waktu bagi air sumur terisi kembali sebelum melakukan auto-retry.
*   **Proteksi Kehilangan Pancingan Awal (Lost Prime Protection):**
    *   Jika pompa dinyalakan (baik mode otomatis, siklus pencegahan, maupun manual) dan sensor **YF-S201** mendeteksi 0 L/min dalam 30 detik pertama, pompa akan segera dimatikan. Status error "LOST PRIME / TUSEN KLEP BOCOR" akan aktif.
*   **Pencatat Statistik Kinerja Harian (Daily Metrics Tracker):**
    *   **Volume Harian (L/Hari):** ESP8266 akan mengakumulasikan total volume air yang dihasilkan sepanjang hari. Nilai akumulasi ini otomatis direset setiap 24 jam (menggunakan timer internal/millis 24 jam).
    *   **Durasi Aktif Pompa (Pump Run Time):** ESP8266 melacak total waktu (jam/menit/detik) pompa beroperasi secara aktif. Akumulasi waktu ini akan direset bersamaan dengan volume harian setiap 24 jam sekali.
*   **Antarmuka Web UI (Dashboard IoT Lokal):**
    *   ESP8266 akan bertindak sebagai Web Server (bisa terhubung ke Wi-Fi rumah atau memancarkan Access Point sendiri jika tidak ada internet).
    *   Menampilkan halaman web responsif (Dashboard) yang dapat diakses melalui browser HP/Laptop pada IP lokal ESP8266.
    *   **Fitur Monitoring:** Status pompa (OFF/ON/COOLDOWN/ERROR), debit air real-time (L/min), volume air sesi aktif (Liter), volume harian (L/Day), durasi aktif harian (Run Time), dan waktu hitung mundur fase Cooldown.
    *   **Fitur Kontrol:** Tombol Manual ON/OFF untuk pompa, dan tombol Reset Error/Alarm.
*   **Pembaruan Firmware Nirkabel (OTA Update):**
    *   ESP8266 menyediakan halaman web khusus (misal `/update`) yang terproteksi username/password untuk mengunggah file biner firmware baru secara langsung via Wi-Fi (nirkabel), tanpa memerlukan koneksi kabel USB ke komputer setelah instalasi fisik selesai.

## 3. Spesifikasi Fungsional & Logika State Machine
Sistem beroperasi dalam beberapa State utama:
1.  **STATE_IDLE:** Pompa mati, menunggu sinyal dari Switch Pelampung atau timer 1 jam untuk Siklus Pencegahan.
2.  **STATE_PUMPING:** Pompa menyala, memantau flow rate dan volume air.
3.  **STATE_COOLDOWN:** Pompa mati darurat setelah deteksi dry-running, menunggu timer pemulihan sumur (15 menit).
4.  **STATE_ERROR:** Pompa mati total karena kegagalan fatal (misal: pancingan hilang total setelah dinyalakan). Membutuhkan reset manual atau perbaikan tusen klep.
