# Kontrak REST API — Presensiku Device Endpoints

> **Status:** kontrak ini **didefinisikan oleh firmware** karena repository
> backend belum berisi implementasi apa pun saat firmware ini dibuat
> (commit awal `f7a6a2b` hanya berisi `README.md`). Nilai default di bawah
> adalah **usulan yang harus dipenuhi backend**. Jika backend nanti
> menerapkan aturan berbeda, **backend yang menjadi acuan** dan firmware
> hanya perlu menyesuaikan pemetaan pada `src/core/api.cpp` (fungsi
> `mapCode()`) serta nama field pada `parseHealth()/parseScan()`.

Semua endpoint menerima dan mengembalikan `application/json`, kecuali
dinyatakan lain.

---

## 1. Autentikasi perangkat

Setiap request **wajib** menyertakan identitas perangkat, baik melalui
header maupun body:

| Lokasi | Nama | Keterangan |
|---|---|---|
| Header | `X-Device-Id` | Device ID dari konfigurasi |
| Header | `X-Device-Token` | Device Token (rahasia) |
| Body   | `device_id` | Dikirim juga agar backend yang hanya membaca body tetap bekerja |
| Body   | `device_token` | Idem |

Backend **wajib** memvalidasi kombinasi Device ID + Token, dan
memastikan perangkat berstatus **aktif**. Token adalah rahasia: tidak
boleh dicatat di log, tidak boleh dikembalikan ke klien, tidak boleh
tampil di LCD.

Perangkat mengirim seluruh request melalui HTTPS dengan **verifikasi
sertifikat aktif** (root CA tertanam di `src/certs/root_ca.cpp`).

---

## 2. Format amplop respons (envelope)

**Sukses**

```json
{
  "success": true,
  "data": { "...": "..." }
}
```

**Gagal**

```json
{
  "success": false,
  "error": {
    "code": "MEMBER_INACTIVE",
    "message": "Anggota dinonaktifkan"
  }
}
```

Aturan penting untuk firmware:

1. Firmware **tidak** menganggap HTTP 200 sebagai sukses. Flag
   `success` dan `error.code` yang menentukan hasil.
2. `error.code` adalah acuan utama. HTTP status hanya dipakai saat
   body tidak bisa diparse.
3. `server_time` di `data` (epoch detik, UTC) dipakai sebagai **acuan
   waktu** untuk tampilan LCD. Waktu ESP32 **tidak pernah** dikirim
   sebagai waktu resmi absensi.

---

## 3. `POST /api/v1/device/health`

Dipanggil saat boot, setiap 20 detik di standby, dan selama reconnect.

**Request**

```json
{
  "device_id": "DEV-GERBANG-01",
  "device_token": "s3cr3t-token"
}
```

**Response sukses — HTTP 200**

```json
{
  "success": true,
  "data": {
    "device_name": "Gerbang Utama",
    "server_time": 1765468800,
    "active": true,
    "message": "OK"
  }
}
```

| Field | Wajib | Keterangan |
|---|---|---|
| `data.device_name` | dianjurkan | Nama yang tampil di baris 1 LCD. Firmware memakai Device ID bila kosong. |
| `data.server_time` | dianjurkan | Epoch detik UTC. Dipakai untuk menampilkan tanggal/jam. |
| `data.active` | opsional | `false` diperlakukan seperti `DEVICE_INACTIVE`. |

**Response gagal**

| Situasi | HTTP | `error.code` | Efek di perangkat |
|---|---|---|---|
| Device tidak dikenal | 401 | `INVALID_DEVICE` | Perangkat tidak masuk standby, tampil "Perangkat tidak valid", portal AP dibuka setelah 15 detik |
| Token salah | 401 | `INVALID_DEVICE` | idem |
| Perangkat dinonaktifkan | 403 | `DEVICE_INACTIVE` | idem |
| Server bermasalah | 5xx | — | Masuk mode reconnect; **tidak menerima absensi** |

Health check dianggap gagal (tidak boleh standby) pada kondisi:
timeout, gagal konek, TLS error, body tidak valid, atau `success=false`.

---

## 4. `POST /api/v1/device/heartbeat`

Dipanggil setiap 60 detik selama standby. Fungsinya menjaga status
online dan menerima koreksi waktu server.

**Request**

```json
{ "device_id": "DEV-GERBANG-01", "device_token": "s3cr3t-token" }
```

**Response** — HTTP 200

```json
{ "success": true, "data": { "server_time": 1765468860 } }
```

HTTP `204 No Content` juga diterima. Body kosong dengan status 2xx
diterima sebagai sukses.

---

## 5. `POST /api/v1/attendance/scan`

Dipanggil **hanya** saat perangkat sedang online (health/heartbeat
terakhir sukses dan belum lewat 180 detik).

**Request**

```json
{
  "device_id": "DEV-GERBANG-01",
  "device_token": "s3cr3t-token",
  "uid": "DEAD0001",
  "transaction_id": "1A2B3C4D-000001-0000"
}
```

| Field | Keterangan |
|---|---|
| `uid` | UID kartu ternormalisasi: **hex uppercase tanpa pemisah**, mis. `04A1B2C3` |
| `transaction_id` | Unik per percobaan absensi. **Retry memakai id yang sama.** |

### Idempotensi transaksi

`transaction_id` dibuat perangkat dengan format
`<bootTag>-<counter>-<wrap>` (hex). Bila request timeout dan hasilnya
tidak diketahui, firmware mengirim **ulang dengan `transaction_id` yang
sama** (maksimal satu kali). Backend **wajib** mendeteksi duplikasi:

> Jika `transaction_id` sudah pernah diproses, kembalikan hasil yang
> sama (atau `ALREADY_CHECKED_IN`) **tanpa** membuat record absensi baru.

Tanpa idempotensi di sisi server, retry bisa menghasilkan absensi ganda.
Firmware tidak pernah mengantre absensi offline.

### Response sukses — HTTP 200

```json
{
  "success": true,
  "data": {
    "member_name": "Budi Santoso",
    "type": "check_in",
    "message": "Absensi tercatat",
    "server_time": 1765468800
  }
}
```

`type`: `check_in` atau `check_out` (dipakai untuk label LCD).

### Response gagal — kode yang dikenali firmware

| `error.code` | HTTP | Tampilan LCD | Bunyi |
|---|---|---|---|
| `UNKNOWN_CARD` / `CARD_NOT_FOUND` / `NOT_REGISTERED` | 404 | KARTU TIDAK DIKENAL | dua bunyi |
| `MEMBER_INACTIVE` / `MEMBER_NOT_ACTIVE` / `INACTIVE_MEMBER` | 403 | ANGGOTA TIDAK AKTIF | dua bunyi |
| `ALREADY_CHECK_IN` / `ALREADY_CHECKED_IN` / `ALREADY_ATTENDED` | 200/409 | SUDAH ABSEN | dua bunyi |
| `ALREADY_CHECKED_OUT` | 200/409 | SUDAH ABSEN | dua bunyi |
| `REJECTED` / `OUTSIDE_SCHEDULE` / `ATTENDANCE_REJECTED` | 4xx | ABSENSI DITOLAK | dua bunyi |
| `INVALID_DEVICE` / `DEVICE_UNAUTHORIZED` / `UNAUTHORIZED` | 401 | PERANGKAT DITOLAK | dua bunyi + reconnect |
| `DEVICE_INACTIVE` | 403 | PERANGKAT DITOLAK | dua bunyi + reconnect |
| `RATE_LIMITED` | 429 | TERLALU CEPAT | dua bunyi |

Kode yang tidak dikenal dipetakan ke `REJECTED` (aman: perangkat tetap
menampilkan penolakan, bukan sukses).

### Kondisi yang **bukan** jawaban sukses

| Situasi | Perlakuan firmware |
|---|---|
| HTTP 5xx | ABSENSI GAGAL, tidak tercatat, lanjut reconnect |
| Timeout (tanpa respons) | Retry sekali dengan `transaction_id` yang sama; bila tetap gagal tampil "TIDAK ADA JAWABAN" |
| Body rusak / JSON tidak valid | ABSENSI GAGAL (tidak pernah dianggap sukses) |
| Koneksi putus | Scan tidak diizinkan sama sekali (gate di state machine) |

---

## 6. Kontrak backend yang perlu dipenuhi (checklist)

- [ ] Menerima `X-Device-Id`, `X-Device-Token` **dan** field body.
- [ ] Menolak perangkat nonaktif dengan `DEVICE_INACTIVE` (403).
- [ ] Mengembalikan `data.server_time` (epoch detik UTC) di health, heartbeat, dan scan.
- [ ] Menyimpan `transaction_id` unik per absensi dan **idempoten** terhadap retry.
- [ ] Mengembalikan `data.member_name` dan `data.type` saat sukses.
- [ ] Tidak pernah membalas HTTP 200 dengan `success=true` untuk absensi yang gagal.
- [ ] HTTPS dengan sertifikat valid (Let's Encrypt atau CA publik lain).
- [ ] Menegakkan rate limit per perangkat (firmware mengirim minimal ~250 ms per scan).

---

## 7. Menyesuaikan firmware bila kontrak backend berbeda

Semua pemetaan berada di satu file: `src/core/api.cpp`.

| Yang ingin diubah | Fungsi |
|---|---|
| Kode error berbeda | `mapCode()` |
| Nama field respons | `parseHealth()`, `parseScan()`, `extractServerEpoch()` |
| Path endpoint | `include/config.h` → `API_PATH_HEALTH`, `API_PATH_HEARTBEAT`, `API_PATH_SCAN` |
| Header autentikasi | `src/platform/esp32/http_client_esp32.cpp` → `addHeader(...)` |

Setelah mengubah, jalankan `test/host/run_host_tests.sh` — simulator
server (`test/host/sim/sim_server.h`) juga perlu disesuaikan agar test
mencerminkan kontrak baru.
