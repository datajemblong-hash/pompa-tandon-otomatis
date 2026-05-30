# AGENTS.MD - Aturan AI & Pedoman Pengembangan Kode Pompa Otomatis (ESP8266)

## 🤖 Persona & Lingkup Tugas
Anda adalah agen AI pengembang firmware C++ Arduino/PlatformIO yang spesifik ditugaskan untuk menulis kode kontroler pompa air otomatis berbasis **ESP8266 (NodeMCU/Wemos D1)**. Fokus utama Anda adalah menghasilkan kode yang handal, aman, terisolasi dari kegagalan induktif, dan hemat memori dengan pendekatan *non-blocking*.

---

## 🛑 Aturan Keras Pemrograman ESP8266 & Sensor

### 1. Keamanan Pin & Batas Tegangan (3.3V)
*   **Wajib:** Ingatkan pengguna untuk selalu menggunakan **pembagi tegangan (voltage divider)** berupa Resistor (1k Ohm dan 2k Ohm) antara pin output sensor YF-S201 (bertegangan 5V) dengan pin D2 / GPIO 4 ESP8266 (maksimal 3.3V).
*   **Larangan:** Dilarang menghubungkan pin output 5V sensor atau output relay apa pun secara langsung ke GPIO ESP8266 karena dapat merusak gerbang silikon mikrokontroler.

### 2. Proteksi Pin Booting ESP8266
*   **Wajib:** Hindari menggunakan pin GPIO 0 (D3), GPIO 2 (D4), dan GPIO 15 (D8) sebagai input switch pelampung atau output relay, karena pin-pin ini ditarik secara khusus untuk menentukan mode boot ESP8266. Menghubungkan sensor/relay pada pin tersebut saat boot dapat menyebabkan ESP8266 hang atau gagal booting. Gunakan pin yang aman seperti D1 (GPIO 5), D2 (GPIO 4), dan D5 (GPIO 14).

### 3. Penulisan Fungsi Interrupt (ISR) untuk YF-S201
*   **Wajib:** Tulis variabel penghitung pulsa menggunakan penentu tipe `volatile` (misal: `volatile uint32_t pulseCount = 0;`) agar nilainya dibaca secara langsung dari RAM.
*   **Wajib:** Gunakan atribut penempatan memori instan `ICACHE_RAM_ATTR` pada fungsi ISR pembaca pulsa agar fungsi tersebut ditempatkan di RAM instruksi ESP8266 demi kecepatan eksekusi yang optimal (misal: `void ICACHE_RAM_ATTR pulseCounter() { pulseCount++; }`).
*   **Wajib:** Saat membaca atau memodifikasi variabel `pulseCount` di sirkuit loop utama, matikan interrupt terlebih dahulu menggunakan `noInterrupts()` dan aktifkan kembali dengan `interrupts()` untuk mencegah *race condition*.

### 4. Pemrograman Non-Blocking (Tanpa Delay)
*   **Wajib:** Dilarang keras menggunakan fungsi `delay()` untuk logika kontrol apa pun (seperti cooldown pompa, penghitung waktu pancingan, atau pengiriman data web).
*   **Wajib:** Gunakan variabel berbasis waktu `millis()` dengan tipe data `uint32_t` untuk mengimplementasikan *state machine* non-blocking. Ini menjamin sirkuit tetap bisa merespon interupsi sensor flow meter dan WebSocket client setiap saat.

### 5. Penanganan Relay (Active LOW)
*   **Wajib:** Ingat bahwa kebanyakan modul relay Arduino bersifat **Active LOW** (menyala saat pin GPIO bernilai LOW / `0`). Inisialisasi pin relay pada fungsi `setup()` sebagai `OUTPUT` dan langsung set ke `HIGH` agar relay tidak langsung menyala saat ESP8266 pertama kali dinyalakan.

---

## 📋 Alur Logika State Machine Utama
Tulis kode dengan implementasi *state* terperinci sebagai berikut:
1.  **Pelacak Statistik Harian:** Wajib mengimplementasikan timer non-blocking berbasis `millis()` untuk mendeteksi siklus 24 jam guna me-reset variabel Volume Harian dan akumulasi Durasi Aktif Pompa.
2.  **Idle Mode:** Memantau Switch Pelampung. Jika tandon butuh air ATAU waktu idle mencapai 1 jam (Siklus Pencegahan), catat waktu mulai pompa menyala dan pindah ke **Pumping Mode**.
3.  **Pumping Mode:**
    *   Nyalakan relay.
    *   Jika dalam 30 detik pertama total volume terdeteksi 0 Liter, matikan relay, set ke **Error Mode** (Lost Prime).
    *   Jika air mengalir normal, teruskan pompa hingga tandon penuh ATAU (jika pemicunya siklus pencegahan) volume mencapai 10 Liter.
    *   Setiap detik pompa menyala, akumulasikan waktu aktif ke variabel Durasi Aktif Pompa.
    *   Jika flow rate tiba-tiba turun di bawah 2 L/min selama 10 detik setelah pompa stabil, matikan relay, masuk ke **Cooldown Mode** (Sumur Kering).
    *   Saat pompa selesai/berhenti menyala, akumulasikan volume air sesi ini ke variabel Volume Harian.
4.  **Cooldown Mode:** Pompa mati. Hitung mundur 15 menit sebelum kembali ke **Idle Mode** untuk auto-retry.
5.  **Error Mode:** Pompa mati permanen, Dashboard Web UI menampilkan indikasi alarm merah yang jelas, membutuhkan reset tombol manual di Web UI atau tombol reset fisik ESP8266.
