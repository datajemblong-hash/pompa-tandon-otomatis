# Tabel Wiring & Panduan Perakitan PCB Bolong
# Proyek: Kontrol Pompa Air Otomatis & Proteksi Dry-Running (ESP8266)

---

## Bab 1: Tabel Kelistrikan (Pinout & Tegangan)

### 1.1 Sensor Aliran Air YF-S201

| Pin Komponen | Warna Kabel | Tujuan di Board | Keterangan Tegangan / Peringatan |
| :--- | :--- | :--- | :--- |
| VCC | Merah | Rel 5V (dari adaptor) | ⚠️ **5V** — Jangan hubungkan ke pin 3.3V ESP8266 |
| GND | Hitam | Rel GND (Ground bersama) | Ground umum |
| OUT (Signal) | Kuning | **Voltage Divider dulu**, baru ke D2 (GPIO 4) | ⚠️ **WAJIB** melewati voltage divider. Output asli sensor = 5V, harus diturunkan ke ~3.3V |

**Skema Rangkaian Voltage Divider (Wajib!):**
```
OUT sensor (5V) ──── R1 (1k Ohm) ──── Titik Tengah ──── D2/GPIO4 (ESP8266)
                                           │
                                        R2 (2k Ohm)
                                           │
                                          GND
```
> Tegangan di Titik Tengah = 5V × (2k / (1k + 2k)) = **~3.33V** ✅ Aman untuk ESP8266.

---

### 1.2 Switch Pelampung (Float Switch)

| Pin Komponen | Warna Kabel | Tujuan di Board | Keterangan Tegangan / Peringatan |
| :--- | :--- | :--- | :--- |
| Pin 1 | Bebas | GND (Ground bersama) | Switch menggunakan internal pull-up, dihubungkan ke GND saat aktif |
| Pin 2 | Bebas | D5 (GPIO 14) ESP8266 | Logika Active LOW — tandon KOSONG = pin LOW (terhubung ke GND) |

> **Catatan:** Kode firmware telah mengaktifkan `INPUT_PULLUP` pada pin D5. Tidak perlu resistor pull-up eksternal.

---

### 1.3 Modul Relay (1-Channel, Active LOW)

| Pin Komponen | Tujuan di Board | Keterangan Tegangan / Peringatan |
| :--- | :--- | :--- |
| VCC | Rel 5V | Tegangan logika relay |
| GND | Rel GND | Ground umum |
| IN | D1 (GPIO 5) ESP8266 | Sinyal kontrol dari ESP8266. Active LOW: `LOW` = Relay ON, `HIGH` = Relay OFF |
| **JD-VCC** | Adaptor 5V Eksternal (TERPISAH) | ⚠️ **Lepas jumper VCC-JDVCC**. Hubungkan JD-VCC ke catu daya 5V terpisah untuk isolasi optocoupler |
| NO (Normally Open) | Kabel Listrik AC Pompa (Fase) | ⚠️ **TEGANGAN TINGGI AC 220V** — Pasang RC Snubber paralel antara NO dan COM |
| COM (Common) | Sumber Listrik AC 220V (Fase) | ⚠️ **TEGANGAN TINGGI AC 220V** |
| NC (Normally Closed) | Tidak digunakan | Biarkan terbuka |

---

### 1.4 Modul RC Snubber

| Posisi Pemasangan | Keterangan |
| :--- | :--- |
| Paralel antara terminal **NO** dan **COM** di relay | Meredam lonjakan tegangan (spike) dan EMI saat relay memutus beban induktif AC pompa |
| Spesifikasi yang disarankan: **100 Ohm + 0.1µF / 400V** | Kapasitor **harus rated minimal 400V AC** agar aman |

---

### 1.5 ESP8266 (NodeMCU / Wemos D1) — Ringkasan Pin Aktif

| Pin Board | GPIO | Fungsi | Arah |
| :--- | :--- | :--- | :--- |
| D1 | GPIO 5 | Kontrol Relay (Active LOW) | OUTPUT |
| D2 | GPIO 4 | Input Pulsa YF-S201 (via Voltage Divider) | INPUT (Interrupt) |
| D5 | GPIO 14 | Input Switch Pelampung (Pull-up Internal) | INPUT |
| 5V / VIN | — | Rel distribusi daya 5V | Power Output |
| GND | — | Rel distribusi Ground | Ground |

> ⚠️ **Pin yang TIDAK BOLEH digunakan:** GPIO 0 (D3), GPIO 2 (D4), GPIO 15 (D8) karena berfungsi sebagai penentu mode booting ESP8266.

---

## Bab 2: Panduan Perakitan PCB Bolong (Perfboard)

### 2.1 Rekomendasi Tata Letak Fisik Komponen

Gambarkan zona penempatan pada perfboard (ukuran minimal **9×7 cm**):

```
┌─────────────────────────────────────────────────────────┐
│  ZONA A: DAYA        │  ZONA B: MIKROKONTROLER          │
│  [Adaptor 5V / 2A]   │  [ESP8266 NodeMCU / Wemos D1]    │
│  [Rel GND & 5V]      │  (Pasang dengan pin header        │
│  [Kapasitor 470µF]   │   agar bisa dilepas)             │
├─────────────────────────────────────────────────────────┤
│  ZONA C: LOGIKA RENDAH                                  │
│  [Voltage Divider R1+R2]  [Switch Pelampung Konektor]   │
├─────────────────────────────────────────────────────────┤
│  ZONA D: RELAY & SNUBBER (TERPISAH, PINGGIR BOARD)      │
│  [Modul Relay]  [RC Snubber]                            │
│  ⚠️ Sedekat mungkin dengan konektor keluar kabel AC     │
└─────────────────────────────────────────────────────────┘
```

**Aturan Penempatan:**
- 🟢 **Berdekatan:** Voltage divider dengan pin D2 ESP8266 (jalur sinyal pendek = lebih tahan noise).
- 🔴 **Dijauhkan:** Modul relay & konektor AC **harus** di sisi berlawanan dari antena Wi-Fi ESP8266.
- 🟡 **Kapasitor 470µF–1000µF** dipasang paralel pada jalur 5V masuk ke ESP8266 sebagai decoupling dari EMI relay.

---

### 2.2 Panduan Jalur Kabel Jumper (Langkah-demi-Langkah)

#### Langkah 1 — Buat Rel Distribusi Daya
1. Pada baris pertama perfboard, solderlah **jalur GND** (sambungkan setiap pin GND dengan kawat jumper / timah sepanjang baris).
2. Pada baris kedua, solderlah **jalur 5V** (sambungkan semua sumber 5V dalam satu jalur).

#### Langkah 2 — Pasang ESP8266 (Zona B)
1. Solder **pin header female** di tengah perfboard.
2. Sambungkan **pin GND** ESP8266 → Rel GND.
3. Sambungkan **pin 5V/VIN** ESP8266 → Rel 5V.

#### Langkah 3 — Rangkaian Voltage Divider YF-S201 (Zona C)
1. Sambungkan **kaki kiri R1 (1k Ohm)** → Konektor masukan kabel Kuning YF-S201.
2. Sambungkan **kaki kanan R1** → **kaki kiri R2 (2k Ohm)** → **Pin D2 (GPIO 4) ESP8266**.
3. Sambungkan **kaki kanan R2** → Rel GND.
4. Sambungkan **kabel Merah YF-S201** → Rel 5V.
5. Sambungkan **kabel Hitam YF-S201** → Rel GND.

#### Langkah 4 — Konektor Switch Pelampung (Zona C)
1. Pasang **konektor 2-pin** untuk kabel switch pelampung.
2. Sambungkan satu pin konektor → Rel GND.
3. Sambungkan pin konektor lainnya → **Pin D5 (GPIO 14) ESP8266**.

#### Langkah 5 — Modul Relay & Isolasi Daya (Zona D)
1. **Lepas jumper VCC-JDVCC** pada modul relay sebelum dipasang.
2. Sambungkan **VCC relay** → Rel 5V ESP8266.
3. Sambungkan **GND relay** → Rel GND.
4. Sambungkan **JD-VCC relay** → Output 5V adaptor **LANGSUNG** (jalur terpisah dari VCC ESP8266).
5. Sambungkan **IN relay** → **Pin D1 (GPIO 5) ESP8266**.

#### Langkah 6 — RC Snubber (Paralel pada Kontak Relay)
1. Solder rangkaian RC Snubber (modul jadi atau R 100 Ohm seri dengan C 0.1µF/400V).
2. Pasang **paralel** langsung antara terminal **NO** dan **COM** relay (bukan di jalur sinyal logika).

#### Langkah 7 — Kapasitor Decoupling EMI
1. Pasang kapasitor elektrolit **470µF–1000µF** secara paralel pada jalur 5V dan GND yang masuk ke ESP8266 (perhatikan polaritas: kaki panjang = positif/5V).

---

## ⚠️ Peringatan K3 (Keselamatan)

> [!CAUTION]
> **BAHAYA TEGANGAN TINGGI — LISTRIK AC 220V**
> Kontak relay (NO, COM, NC) terhubung langsung ke jaringan listrik AC 220V dari PLN. Bekerja dengan kabel AC saat adaptor ESP8266 sudah tersambung adalah **BERISIKO KEMATIAN**. Pastikan kabel AC dari stopkontak/MCB sudah **DIPUTUS** sebelum melakukan penyambungan kabel pompa ke terminal relay.

> [!WARNING]
> **Kapasitor RC Snubber Harus Rated AC**
> Gunakan kapasitor film (polyester/polypropylene) dengan rating tegangan **minimal 400V AC** atau **630V DC**. Kapasitor elco biasa atau kapasitor keramik tidak dirancang untuk tegangan AC dan dapat meledak atau terbakar.

> [!WARNING]
> **Tegangan Berlebih pada GPIO ESP8266**
> Pastikan rangkaian voltage divider (R1+R2) terpasang **sebelum** menghubungkan kabel kuning sensor YF-S201 ke pin D2. Menghubungkan langsung sinyal 5V ke GPIO ESP8266 (yang toleransi max ~3.6V) **akan merusak chip secara permanen** dan tidak dapat diperbaiki.

> [!IMPORTANT]
> **Gunakan Kabel Shielded untuk Jalur Sensor**
> Kabel data sensor YF-S201 dan kabel switch pelampung **jangan diletakkan berdekatan atau sejajar** dengan kabel listrik AC pompa. Induksi elektromagnetik dari kabel AC dapat menyebabkan pembacaan pulsa sensor salah atau ESP8266 crash.

> [!NOTE]
> **Uji Dulu di Breadboard**
> Sebelum menyolder ke perfboard, rakit terlebih dahulu di breadboard tanpa beban AC pompa untuk memverifikasi semua pembacaan sensor dan transisi state machine sudah benar via Serial Monitor.
