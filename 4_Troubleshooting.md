# Panduan Troubleshooting & Penanganan Error

Berikut adalah 3 prediksi masalah paling umum yang sering terjadi pada sistem otomasi pompa air berbasis mikrokontroler beserta solusi praktisnya:

---

## 1. ERROR: Pompa Menyala tetapi Air Tidak Mengalir (Lost Prime / Dry-Run)
*   **Gejala:** Dashboard Web UI menampilkan status pompa "ON" tetapi debit air (flow rate) tetap 0 L/min. Setelah 30 detik, sistem otomatis mati dan masuk ke mode ERROR.
*   **Penyebab:**
    1.  Air di pipa hisap turun habis ke sumur karena tusen klep (foot valve) bocor halus (terutama jika pompa sudah lama mati).
    2.  Sumur kering total sehingga tidak ada air yang dapat dihisap.
*   **Solusi:**
    1.  **Langkah Cepat (Sementara):** Pancing pompa secara manual dengan membuka lubang pancingan di kepala pompa, isi dengan air hingga penuh, lalu tekan tombol Reset di Web UI atau tombol reset fisik ESP32 untuk mencoba kembali.
    2.  **Langkah Permanen:** Ganti tusen klep di dasar sumur dengan tipe kuningan yang baru.
    3.  **Langkah Logika:** Pastikan logika "Siklus Pencegahan" berjalan dengan benar setiap 1 jam untuk mengurangi risiko kehilangan pancingan sebelum klep diganti.

---

## 2. ERROR: Web UI Tidak Dapat Diakses (Timeout/Koneksi Putus) atau ESP32 Restart Sendiri saat Relay ON/OFF
*   **Gejala:** Halaman Dashboard di HP/Laptop tidak bisa di-load, koneksi WebSocket terputus, atau ESP32 mati kemudian menyala lagi tepat saat relay berpindah status (terdengar bunyi klik).
*   **Penyebab:**
    1.  Interferensi elektromagnetik (EMI) dari kontak relay AC pompa memicu noise frekuensi tinggi ke jalur chip antena Wi-Fi ESP32 atau jalur daya mikrokontroler.
    2.  Drop tegangan saat relay aktif karena arus coil relay menyedot daya langsung dari pin 5V ESP32 tanpa suplai arus yang memadai.
*   **Solusi:**
    1.  **Pasang RC Snubber:** Pasang modul RC Snubber paralel langsung pada pin terminal output relay yang terhubung ke kabel pompa air.
    2.  **Pemisahan Jalur Daya (Optocoupler):** Cabut pin jumper VCC-JDVCC pada modul relay. Hubungkan JD-VCC ke adaptor 5V eksternal secara terpisah, dan hubungkan VCC ke 5V ESP32.
    3.  **Gunakan Kapasitor Decoupling:** Tambahkan kapasitor elektrolit (Elco) sebesar 470uF - 1000uF secara paralel pada jalur 5V dan GND yang masuk ke ESP32 untuk menstabilkan tegangan suplai Wi-Fi.

---

## 3. ERROR: Pembacaan Flow Rate YF-S201 Tetap 0 L/min padahal Air Mengalir Deras
*   **Gejala:** Air mengalir keluar ke tandon dengan lancar, tetapi pembacaan di Dashboard tetap 0 L/min atau sangat kecil tidak realistis.
*   **Penyebab:**
    1.  Kabel sinyal kuning YF-S201 terhubung ke pin ESP32 yang tidak dikonfigurasi sebagai interrupt hardware, atau pin tersebut mengalami kerusakan fisik.
    2.  Rotor turbin di dalam YF-S201 macet terhalang oleh pasir/kotoran dari air sumur.
    3.  Tidak ada resistor pembagi tegangan (voltage divider) sehingga pin GPIO ESP32 terbakar karena kelebihan tegangan input (5V).
*   **Solusi:**
    1.  **Cek Kebersihan Turbin:** Lepas sensor YF-S201, tiup ujung lubangnya. Jika terdengar suara turbin berputar halus, berarti sensor secara mekanis normal. Bersihkan jika ada sumbatan pasir.
    2.  **Verifikasi Pin & Wiring:** Pastikan kabel kuning terhubung ke pin GPIO 14 (atau pin pendukung ISR lainnya) dan konfigurasi kode menggunakan perintah `attachInterrupt(digitalPinToInterrupt(PIN_FLOW_SENSOR), pulseCounter, RISING)`.
    3.  **Cek Voltase Sinyal:** Pastikan sirkuit pembagi tegangan terpasang dengan benar (menurunkan tegangan pulsa dari 5V ke aman 3.3V).
