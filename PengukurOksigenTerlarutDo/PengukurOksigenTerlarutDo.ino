/*
 * Video YouTube (Short): https://youtube.com/shorts/gsnblp91H6I
 * Channel: Sagalana — https://www.youtube.com/@sagalana8347
 */

// PengukurOksigenTerlarutDo — Pengukur oksigen terlarut air akuarium
// (ESP32 + sensor DO DFRobot SEN0237-A + LCD I2C + buzzer + relay aerator)
// ---------------------------------------------------------------------------
// Probe DO galvanik dicelupkan ke air akuarium. Modul SEN0237-A mengubah
// oksigen terlarut menjadi tegangan analog 0-3,0 V (rentang ukur 0-20
// mg/L), dibaca ESP32 lewat ADC 12-bit, dirata-rata 10 sampel, lalu
// dikonversi jadi angka mg/L dengan kalibrasi dua titik. Hasilnya tampil
// di LCD 16x2 I2C tiap detik.
//
// Ikan hias butuh oksigen terlarut minimal 5 mg/L; di bawah 3 mg/L ikan
// stres berat. Kalau DO di bawah 5 mg/L, buzzer berbunyi, LED merah
// menyala, dan relay menghidupkan aerator sampai oksigen kembali aman.
// Kalau DO aman, LED hijau menyala dan aerator mati.
//
// Kalibrasi (lakukan sekali, di air 25 C):
//   1. Titik atas: aerasi air bersih (mis. air keran yang didiamkan dan
//      diaerasi) 5 menit, celup probe, catat tegangan dari Serial Monitor.
//      Isi nilai itu (dalam mV) ke DO_TEGANGAN_JENUH_MV. Nilai awal
//      1500 mV hanya titik awal — tiap modul berbeda karena trimpot
//      penguat di papan konverter.
//   2. Titik nol: celup probe ke larutan nol oksigen (air + natrium
//      sulfit), catat tegangan, isi ke DO_TEGANGAN_NOL_MV (biasanya
//      mendekati 0 mV).
//   Oksigen jenuh air tawar pada 25 C, 1 atm = 8,25 mg/L (tabel saturasi
//   DFRobot). Kalau suhu airmu jauh dari 25 C, sesuaikan
//   DO_JENUH_MG_PER_L dari tabel saturasi oksigen air tawar.
//
// Wiring (lihat schematic.png):
//   Modul DO SEN0237-A  AO  -> GPIO34 (ADC1), VCC -> 5V (VIN), GND -> GND
//   LCD 16x2 I2C (0x27) SDA -> GPIO21, SCL -> GPIO22, VCC -> 5V, GND -> GND
//   Buzzer aktif HIGH   +  -> GPIO25, - -> GND
//   LED merah (seri resistor 220 ohm)  anoda -> GPIO33, katoda -> GND
//   LED hijau (seri resistor 220 ohm)  anoda -> GPIO32, katoda -> GND
//   Relay aerator aktif LOW  IN -> GPIO26, VCC -> 5V, GND -> GND;
//     kontak relay memutus/menyambung catu aerator 12 V (adaptor sendiri)
//   ESP32 dicatu USB 5V.
//   PERHATIAN: output modul DO maksimum 3,0 V — aman langsung ke ADC
//   ESP32 (3,3 V), TIDAK butuh pembagi tegangan.
//
// Library yang dipakai:
//   LiquidCrystal_I2C 1.1.2 (lihat folder libraries/)
// ---------------------------------------------------------------------------

#include <LiquidCrystal_I2C.h>
#include <Wire.h>

// ------------------------- Konfigurasi -------------------------------------
// Pin sensor dan aktuator.
constexpr uint8_t PIN_DO_ANALOG     = 34;  // AO modul DO SEN0237-A
constexpr uint8_t PIN_BUZZER        = 25;  // buzzer aktif HIGH
constexpr uint8_t PIN_LED_MERAH     = 33;  // LED merah alarm, aktif HIGH
constexpr uint8_t PIN_LED_HIJAU     = 32;  // LED hijau normal, aktif HIGH
constexpr uint8_t PIN_RELAY_AERATOR = 26;  // relay aktif LOW

// Pin I2C LCD (pin default Wire ESP32).
constexpr uint8_t PIN_LCD_SDA = 21;
constexpr uint8_t PIN_LCD_SCL = 22;

// Alamat dan ukuran LCD.
constexpr uint8_t LCD_ALAMAT = 0x27;
constexpr uint8_t LCD_KOLOM  = 16;
constexpr uint8_t LCD_BARIS  = 2;

// ADC ESP32: resolusi 12 bit, referensi 3,3 V (3300 mV).
constexpr uint16_t ADC_MAKS        = 4095;
constexpr float    ADC_TEGANGAN_REF_MV = 3300.0f;

// Kalibrasi DO (lihat cara kalibrasi di header). Satuan mV.
constexpr float DO_TEGANGAN_JENUH_MV = 1500.0f;  // probe di air jenuh udara, 25 C
constexpr float DO_TEGANGAN_NOL_MV   = 0.0f;     // probe di larutan nol oksigen

// Oksigen jenuh air tawar pada 25 C, 1 atm (tabel saturasi DFRobot).
constexpr float DO_JENUH_MG_PER_L = 8.25f;

// Batas aman ikan hias dan rentang ukur sensor.
constexpr float DO_MIN_IKAN_MG_PER_L = 5.0f;   // di bawah ini aerator hidup
constexpr float DO_MAKS_MG_PER_L     = 20.0f;  // rentang ukur SEN0237-A

// Sampling dan interval ukur.
constexpr uint8_t  JUMLAH_SAMPEL    = 10;    // sampel yang dirata-rata
constexpr uint32_t JEDA_SAMPEL_MS   = 20;    // jeda antar sampel
constexpr uint32_t INTERVAL_UKUR_MS = 1000;  // ukur dan tampil tiap 1 detik
constexpr uint32_t BAUD_SERIAL      = 115200;

// ------------------------- Objek global ------------------------------------
LiquidCrystal_I2C lcd(LCD_ALAMAT, LCD_KOLOM, LCD_BARIS);

uint32_t waktuUkurTerakhir = 0;  // millis() pengukuran terakhir

// ------------------------- Fungsi ------------------------------------------
// Baca tegangan keluaran modul DO (mV), rata-rata dari beberapa sampel
// supaya angka di LCD tidak lompat-lompat.
float bacaTeganganDoMv() {
  uint32_t jumlah = 0;
  for (uint8_t i = 0; i < JUMLAH_SAMPEL; i++) {
    jumlah += analogRead(PIN_DO_ANALOG);
    delay(JEDA_SAMPEL_MS);
  }
  float rataRata = jumlah / static_cast<float>(JUMLAH_SAMPEL);
  return rataRata * ADC_TEGANGAN_REF_MV / ADC_MAKS;
}

// Ubah tegangan modul (mV) menjadi oksigen terlarut (mg/L) memakai
// kalibrasi dua titik: tegangan jenuh = DO_JENUH_MG_PER_L, tegangan nol
// = 0 mg/L. Hasil dibatasi ke rentang ukur sensor 0-20 mg/L.
float teganganKeDo(float teganganMv) {
  float rentangMv = DO_TEGANGAN_JENUH_MV - DO_TEGANGAN_NOL_MV;
  float doMgPerL = (teganganMv - DO_TEGANGAN_NOL_MV) / rentangMv
                   * DO_JENUH_MG_PER_L;
  return constrain(doMgPerL, 0.0f, DO_MAKS_MG_PER_L);
}

// Apakah oksigen sudah di bawah batas aman ikan?
bool doRendah(float doMgPerL) {
  return doMgPerL < DO_MIN_IKAN_MG_PER_L;
}

// Tampilkan angka DO dan status di LCD (baris 1: angka, baris 2: status).
void tampilLcd(float doMgPerL, bool rendah) {
  lcd.setCursor(0, 0);
  lcd.print("DO: ");
  lcd.print(doMgPerL, 1);
  lcd.print(" mg/L   ");
  lcd.setCursor(0, 1);
  if (rendah) {
    lcd.print("RENDAH! AERATOR");
  } else {
    lcd.print("AMAN - IKAN SEHAT");
  }
}

// Atur alarm dan aerator: DO rendah -> buzzer bunyi, LED merah nyala,
// relay aerator ON (aktif LOW). DO aman -> buzzer diam, LED hijau nyala,
// relay aerator OFF.
void aturAlarmDanAerator(bool rendah) {
  digitalWrite(PIN_BUZZER, rendah ? HIGH : LOW);
  digitalWrite(PIN_LED_MERAH, rendah ? HIGH : LOW);
  digitalWrite(PIN_LED_HIJAU, rendah ? LOW : HIGH);
  digitalWrite(PIN_RELAY_AERATOR, rendah ? LOW : HIGH);
}

void setup() {
  Serial.begin(BAUD_SERIAL);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_LED_MERAH, OUTPUT);
  pinMode(PIN_LED_HIJAU, OUTPUT);
  pinMode(PIN_RELAY_AERATOR, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);
  digitalWrite(PIN_LED_MERAH, LOW);
  digitalWrite(PIN_LED_HIJAU, HIGH);
  digitalWrite(PIN_RELAY_AERATOR, HIGH);  // relay OFF (aktif LOW)

  Wire.begin(PIN_LCD_SDA, PIN_LCD_SCL);
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("Pengukur DO");
  lcd.setCursor(0, 1);
  lcd.print("Akuarium ESP32");

  Serial.println("Pengukur oksigen terlarut (DO) akuarium siap.");
  Serial.println("Kalibrasi: isi DO_TEGANGAN_JENUH_MV dari air jenuh udara.");
  delay(1500);
  lcd.clear();
}

void loop() {
  uint32_t sekarang = millis();
  if (sekarang - waktuUkurTerakhir < INTERVAL_UKUR_MS) {
    return;
  }
  waktuUkurTerakhir = sekarang;

  float teganganMv = bacaTeganganDoMv();
  float doMgPerL = teganganKeDo(teganganMv);
  bool rendah = doRendah(doMgPerL);

  tampilLcd(doMgPerL, rendah);
  aturAlarmDanAerator(rendah);

  Serial.print("Tegangan: ");
  Serial.print(teganganMv, 0);
  Serial.print(" mV, DO: ");
  Serial.print(doMgPerL, 2);
  Serial.print(" mg/L, ");
  Serial.println(rendah ? "RENDAH - aerator ON" : "AMAN");
}
