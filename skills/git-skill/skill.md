# Skill: Git Version Control

## Description
Mengelola repositori Git proyek untuk memastikan setiap perubahan versi terdokumentasi dan aman dari kehilangan data. Repositori online tersimpan di: https://github.com/datajemblong-hash/pompa-tandon-otomatis

## Cara Menggunakan
1. **Inisialisasi Repositori:** Jalankan `git init` di folder proyek jika belum diinisialisasi.
2. **Commit Rutin:** Setiap kali fitur baru (misal: ISR Flow Sensor atau state machine) selesai ditulis dan diverifikasi sukses dikompilasi, lakukan commit dengan pesan yang jelas.
3. **Format Commit:**
   * `feat: tambah logika siklus pencegahan pancingan`
   * `fix: perbaiki pembacaan pulseCount interrupt`
   * `docs: update skema kabel di arsitektur`

## Wajib Dilakukan Setiap Ada Perubahan Firmware atau Dokumen
Setiap kali ada perubahan pada file firmware (`src/main.cpp`) atau file dokumen apapun (`.md`, `platformio.ini`, `log.txt`, dll), jalankan 3 perintah berikut secara berurutan menggunakan path Git lengkap:

```powershell
# 1. Tambahkan semua perubahan ke staging area
& 'C:\Program Files\Git\cmd\git.exe' add .

# 2. Buat commit dengan pesan yang deskriptif
& 'C:\Program Files\Git\cmd\git.exe' commit -m "tipe: deskripsi singkat perubahan"

# 3. Push ke GitHub online
& 'C:\Program Files\Git\cmd\git.exe' push
```

> Catatan: Untuk melihat file apa saja yang berubah sebelum commit, jalankan:
> `& 'C:\Program Files\Git\cmd\git.exe' status`
