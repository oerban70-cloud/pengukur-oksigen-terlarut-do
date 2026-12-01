# Pengukur Oksigen Terlarut Air Akuarium — ESP32 + Sensor DO + LCD I2C

Ikanmu megap-megap di permukaan? Oksigen airnya mungkin kurang. Alat kecil
ini mencelupkan probe DO ke air akuarium dan menampilkan angka oksigen
terlarutnya di LCD — kalau oksigen di bawah batas aman ikan, buzzer berbunyi,
LED merah menyala, dan relay menghidupkan aerator sendiri sampai oksigen
kembali aman.

> 🎥 **Video demo (YouTube Shorts):** https://youtube.com/shorts/gsnblp91H6I

## Cara kerja

Probe DO galvanik DFRobot SEN0237-A mengubah oksigen terlarut menjadi
tegangan analog 0–3,0 V yang linier terhadap 0–20 mg/L. Karena tegangan
maksimum modul hanya 3,0 V, outputnya langsung masuk ADC ESP32 (3,3 V)
tanpa pembagi tegangan.

ESP32 membaca tegangan lewat ADC 12-bit, merata-rata 10 sampel supaya angka
stabil, mengonversinya jadi angka mg/L dengan kalibrasi dua titik (air jenuh
udara dan larutan nol oksigen), lalu menampilkannya di LCD 16x2 I2C tiap
detik.

Ikan hias butuh oksigen terlarut minimal **5 mg/L**; di bawah 3 mg/L ikan
stres berat. Air tawar jenuh udara pada 25 °C mengandung 8,25 mg/L oksigen
(tabel saturasi DFRobot) — jadi angka 5 mg/L itu sekitar 60% dari jenuh.
Air hangat menahan oksigen lebih sedikit daripada air dingin, karena itu
kalibrasi memakai suhu air 25 °C sebagai acuan.

Di bawah 5 mg/L, buzzer berbunyi, LED merah menyala, dan relay aktif LOW
menghidupkan aerator 5 V. Di atas 5 mg/L, LED hijau menyala dan aerator
mati.

## Wiring

| Komponen | Pin modul | ESP32 / lain |
|---|---|---|
| Modul DO SEN0237-A | AO | GPIO34 (ADC1, langsung, tanpa pembagi) |
| Modul DO SEN0237-A | VCC | 5V (VIN) |
| Modul DO SEN0237-A | GND | GND |
| LCD 16x2 I2C (0x27) | SDA | GPIO21 |
| LCD 16x2 I2C (0x27) | SCL | GPIO22 |
| LCD 16x2 I2C (0x27) | VCC | 5V (VIN) |
| LCD 16x2 I2C (0x27) | GND | GND |
| Buzzer aktif HIGH | + | GPIO25 |
| Buzzer aktif HIGH | − | GND |
| LED merah + resistor 220 Ω | anoda | GPIO33 |
| LED merah | katoda | GND |
| LED hijau + resistor 220 Ω | anoda | GPIO32 |
| LED hijau | katoda | GND |
| Relay aerator aktif LOW | IN | GPIO26 |
| Relay aerator | VCC | 5V (VIN) |
| Relay aerator | GND | GND |
| Relay aerator | COM | 5V (VIN) |
| Relay aerator | NO | Aerator 5V (+) |
| Aerator 5V | − | GND |
| ESP32 | USB | Adaptor USB 5V |

Skema lengkap: [`schematic.png`](schematic.png)

## Konfigurasi

Semua pengaturan ada di bagian atas sketch
[`PengukurOksigenTerlarutDo/PengukurOksigenTerlarutDo.ino`](PengukurOksigenTerlarutDo/PengukurOksigenTerlarutDo.ino):

- `DO_TEGANGAN_JENUH_MV = 1500 mV` — tegangan modul saat probe di air jenuh
  udara, 25 °C (WAJIB dikalibrasi: tiap modul berbeda karena trimpot
  penguat di papan konverter; baca tegangan dari Serial Monitor lalu isi
  nilainya)
- `DO_TEGANGAN_NOL_MV = 0 mV` — tegangan modul saat probe di larutan nol
  oksigen (air + natrium sulfit)
- `DO_JENUH_MG_PER_L = 8,25` — oksigen jenuh air tawar pada 25 °C, 1 atm
  (tabel saturasi DFRobot)
- `DO_MIN_IKAN_MG_PER_L = 5,0` — batas aman ikan hias; di bawah ini
  buzzer + aerator aktif
- `JUMLAH_SAMPEL = 10`, `INTERVAL_UKUR_MS = 1000` — rata-rata dan
  interval tampil di LCD

## Kalibrasi

Lakukan sekali sebelum dipakai, di air 25 °C:

1. Titik atas: aerasi air bersih 5 menit, celup probe, catat tegangan dari
   Serial Monitor. Isi nilai itu (dalam mV) ke `DO_TEGANGAN_JENUH_MV`.
2. Titik nol: celup probe ke larutan nol oksigen (air + natrium sulfit),
   catat tegangan, isi ke `DO_TEGANGAN_NOL_MV` (biasanya mendekati 0 mV).

## Verifikasi compile

Sketch terverifikasi compile dengan Arduino CLI 1.6.0, ESP32 core 4.0.0:

- Sketch memakai **322.489 byte (24%)** dari program storage
- Variabel global memakai **24.704 byte (7%)** dari dynamic memory
- Library: LiquidCrystal_I2C 1.1.2 (lihat folder `libraries/`)

## Library yang dipakai

- LiquidCrystal_I2C 1.1.2 — lihat `libraries/LiquidCrystal_I2C.zip`
