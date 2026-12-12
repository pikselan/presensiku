# Kebijakan TLS / Sertifikat

## 1. Prinsip

Absensi dikirim lewat internet dari perangkat di jaringan sekolah ke VPS.
Token perangkat adalah kredensial jangka panjang; jika bocor, siapa pun
bisa mengirim absensi palsu atas nama perangkat itu.

Karena itu firmware ini **selalu memverifikasi sertifikat server**:

- Root CA tertanam di `src/certs/root_ca.cpp`.
- `WiFiClientSecure::setCACert()` dipanggil untuk setiap request HTTPS.
- **Tidak ada** pemanggilan `setInsecure()` di seluruh kode. Shim di
  `test/platform_check/shim/WiFiClientSecure.h` bahkan sengaja tidak
  mendeklarasikan fungsi itu, sehingga build gagal bila seseorang
  menambahkannya secara tidak sengaja.

## 2. Root CA yang tertanam

```
ISRG Root X1 (Let's Encrypt)
Valid: 2015-06-04 .. 2035-06-04
SHA-256: 96:BC:EC:06:26:49:76:F3:74:60:77:9A:CF:28:C5:A7:
         CF:E8:A3:C0:AA:E1:1A:8F:FC:EE:05:C0:BD:DF:08:C6
```

Cocok untuk VPS yang memakai sertifikat Let's Encrypt (paling umum).

### Mengganti CA

Bila VPS memakai CA lain (ZeroSSL, Cloudflare, self-signed, corporate PKI):

```bash
cd firmware_esp32
python3 tools/pem_to_cpp.py /path/to/fullchain.pem > src/certs/root_ca.cpp
pio run -t upload
```

Aturan:

- Gunakan **root chain lengkap** (root CA + intermediate bila ada).
- Jangan pernah menaruh **private key** di repo.
- Self-signed: embed sertifikat server itu sendiri, dan pastikan
  `subjectAltName` berisi hostname yang dipakai di URL.

### Verifikasi fingerprint tanpa openssl

```bash
python3 - <<'EOF'
import hashlib
pem = open("src/certs/root_ca.cpp").read()
# lihat blok komentar di awal file: fingerprint SHA-256 ada di sana
EOF
```

## 3. Sinkronisasi jam untuk TLS

Verifikasi sertifikat butuh tanggal yang masuk akal. ESP32 tidak punya RTC
dengan baterai, jadi setelah boot sistem memulai **SNTP** (lihat
`platform_esp32.cpp`) ketika URL menggunakan `https://`.

- `clockReady()` = waktu sistem ≥ 2024-01-01.
- Bila jam belum siap, health check HTTPS pertama bisa gagal; perangkat
  masuk RECONNECT dan mencoba lagi — ini normal, bukan kerusakan.
- **Waktu absensi tetap milik server.** Jam lokal hanya untuk validasi
  TLS dan tampilan LCD.

Jika jaringan sekolah memblokir NTP (UDP 123), dua hal bisa terjadi:
sinkronisasi lebih lambat, atau tidak pernah siap. Solusinya:

1. Izinkan `pool.ntp.org` / `time.google.com` / `id.pool.ntp.org`, atau
2. Sediakan endpoint HTTP `/api/v1/device/health` tanpa TLS internal,
   atau
3. Terima waktu dari response health (`server_time`) — firmware sudah
   menyimpan `server_time` dan menggunakannya untuk tampilan, tetapi
   **validasi sertifikat tetap butuh jam sistem**. Untuk skenario ini,
   tambahkan pemanggilan `settimeofday()` berdasarkan response pertama
   (di luar cakupan default karena memerlukan modifikasi pada
   `platform_esp32.cpp`).

## 4. HTTP tanpa TLS

Bila URL konfigurasi memakai `http://`, firmware tetap bisa berjalan
(berguna untuk lab/uji coba), tetapi:

- Token dan UID dikirim dalam teks biasa.
- Log akan mencetak peringatan sekali per boot:
  `Server memakai HTTP tanpa TLS - token rawan disadap`.

**Jangan gunakan HTTP di produksi.**

## 5. Rotasi token

Bila token bocor:

1. Nonaktifkan perangkat di backend.
2. Ganti token di backend.
3. Masuk ke mode AP perangkat (putuskan Wi-Fi atau tekan reset), lalu
   perbarui **Device Token** di halaman konfigurasi.

Perangkat tidak menyimpan token lama di mana pun selain NVS; menimpa
konfigurasi lewat portal akan menggantinya.
