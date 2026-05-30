# Arsitektur Teknis - Kontrol Pompa Air & Proteksi Dry-Running (ESP8266)

## 1. Topologi Sistem & Skema Koneksi Pin (ESP8266 / NodeMCU / Wemos D1)

Untuk menjamin kestabilan pembacaan sensor dan keamanan sistem, berikut adalah skema koneksi pin yang dirancang:

| Komponen | Pin Fisik Komponen | Pin NodeMCU / Wemos | Pin GPIO ESP8266 | Tipe Pin | Keterangan |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **YF-S201 (Flow Sensor)** | VCC (Red) | 5V / VIN | - | Power | Memerlukan supply 5V untuk akurasi sensor |
| | GND (Black) | G / GND | - | Ground | |
| | OUT (Yellow) | D2 | GPIO 4 | Input (Interrupt) | Membutuhkan ISR (Interrupt Service Routine) |
| **Switch Pelampung** | Pin 1 | G / GND | - | Ground | Menggunakan internal pull-up resistor |
| | Pin 2 | D5 | GPIO 14 | Input | Active LOW |
| **Relay Module (Active LOW)** | VCC | 5V / VIN | - | Power | Gunakan supply 5V terpisah jika memungkinkan |
| | GND | G / GND | - | Ground | |
| | IN | D1 | GPIO 5 | Output | Mengontrol coil relay |

---

## 2. Potensi Masalah (Risk Mitigation)

> [!WARNING]
> **Interferensi Elektromagnetik (EMI) dari Relay dan Pompa:**
> Pompa air merupakan beban induktif AC yang besar. Saat relay memutus atau menyambung arus pompa, akan terjadi percikan api mikro (arc) pada kontak relay yang memancarkan EMI frekuensi tinggi. Hal ini dapat menyebabkan koneksi Wi-Fi ESP8266 terputus, halaman Web UI tidak bisa diakses (request timeout), atau bahkan ESP8266 mengalami crash/reset spontan.
>
> **Mitigasi:**
> 1.  **RC Snubber Circuit:** Pasang rangkaian RC Snubber (resistor dan kapasitor seri, misal 100 Ohm + 0.1uF 400V) secara paralel langsung pada kontak terminal *Normally Open (NO)* dan *Common (COM)* di relay yang memutus arus AC pompa. Ini akan meredam lonjakan tegangan (spike) secara signifikan.
> 2.  **Optocoupler Isolation:** Gunakan modul relay yang memiliki isolasi optocoupler (memiliki jumper VCC-JDVCC). Lepas jumper tersebut, hubungkan VCC ke 5V ESP8266, GND ke GND ESP8266, dan JD-VCC ke catu daya 5V eksternal yang terpisah. Ini memisahkan sirkuit digital ESP8266 dengan sirkuit coil relay secara elektrik.
> 3.  **Kabel Terlindung (Shielded Cable):** Kabel data dari sensor YF-S201 dan switch pelampung jangan diletakkan berhimpitan secara paralel dengan kabel listrik AC pompa untuk menghindari induksi elektromagnetik pada pin input ESP8266.

> [!IMPORTANT]
> **Tegangan Pin GPIO ESP8266 (3.3V Max toleransi):**
> ESP8266 bekerja pada tegangan logika 3.3V. Jangan pernah menghubungkan output sensor yang mengeluarkan tegangan 5V langsung ke pin GPIO ESP8266 tanpa pembagi tegangan (voltage divider).
>
> **Mitigasi:**
> Sensor YF-S201 yang diberi daya 5V akan mengeluarkan sinyal pulsa 5V pada kabel kuningnya. Gunakan dua resistor (misal 1k Ohm dan 2k Ohm) sebagai pembagi tegangan untuk menurunkan sinyal pulsa dari 5V ke aman ~3.3V sebelum masuk ke pin D2 (GPIO 4).

> [!IMPORTANT]
> **Pin Booting Kritis ESP8266:**
> ESP8266 memiliki pin-pin khusus yang menentukan mode booting saat dinyalakan (GPIO0/D3, GPIO2/D4, GPIO15/D8). Hubungan ke beban eksternal saat booting pada pin-pin ini dapat menyebabkan ESP8266 gagal menyala.
>
> **Mitigasi:**
> Gunakan GPIO 4 (D2), GPIO 5 (D1), dan GPIO 14 (D5) yang berstatus "aman" untuk booting dan tidak mengganggu proses startup mikrokontroler.

---

## 3. Desain Software & Aliran Data
*   **Web Server & WebSocket:** ESP8266 menjalankan server HTTP (`ESPAsyncWebServer` atau `ESP8266WebServer`) untuk melayani file HTML/CSS/JS statis, dan protokol WebSocket untuk memperbarui data sensor ke browser pengguna secara real-time.
*   **ISR (Interrupt Service Routine):** Digunakan untuk menghitung pulsa dari YF-S201 secara asinkron (menggunakan atribut `ICACHE_RAM_ATTR` pada fungsi counter) guna menghitung laju aliran air.
*   **Non-blocking Delay (millis):** Semua kontrol waktu pompa, durasi pancingan (lost prime check), dan cooldown sumur menggunakan fungsi `millis()`, bukan `delay()`. Ini memastikan pembacaan sensor dan komunikasi web tetap responsif tanpa interupsi jeda program.
