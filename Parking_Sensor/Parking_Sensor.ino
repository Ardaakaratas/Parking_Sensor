/*
 * Arduino Parking Sensor (Distance-Based PWM Volume + 4-Pin I2C LCD)
 * ------------------------------------------------------------------
 * Wiring:
 *   HC-SR04 : VCC -> 5V, GND -> GND, TRIG -> D9, ECHO -> D8
 *   Buzzer  : (+) -> 2x 330 Ohm parallel (165 Ohm) -> D6 (PWM), (-) -> GND
 *   I2C LCD : VCC -> 5V, GND -> GND, SDA -> A4, SCL -> A5
 */

#include <Wire.h>
#include "I2C_LCD.h"

// ---------------- PIN & CONFIGURATION DEFINITIONS ----------------
const uint8_t TRIG_PIN   = 9;
const uint8_t ECHO_PIN   = 8;
const uint8_t BUZZER_PIN = 6; // PWM pin (~980 Hz on Uno/Nano D5/D6)

// Set to true if using an Active Buzzer.
// On a Passive Buzzer, maximum volume is achieved at PWM 127 (50% duty cycle).
const bool AKTIF_BUZZER  = false;

const int MAX_UYARI_CM   = 50; // Warning zone threshold (cm)
const int KRITIK_CM      = 10; // Continuous max-volume alert threshold (cm)
const int MENZIL_DISI    = 999;

const uint8_t SES_MIN    = AKTIF_BUZZER ? 45  : 12;
const uint8_t SES_MAX    = AKTIF_BUZZER ? 255 : 127;

// Non-blocking timing intervals (ms) using millis()
const unsigned long OLCUM_ARALIGI_MS = 60;
const unsigned long LCD_ARALIGI_MS   = 150;
const unsigned long BIP_SURESI_MS    = 55;

// ---------------- OBJECTS & STATE VARIABLES ----------------
I2C_LCD lcd(16, 2);

// 3-sample ring buffer for median filtering (removes ultrasonic spikes)
int olcumTampon[3] = {MENZIL_DISI, MENZIL_DISI, MENZIL_DISI};
uint8_t tamponIndeks = 0;
int mesafeCm = MENZIL_DISI;

unsigned long sonOlcumZamani = 0;
unsigned long sonLcdZamani   = 0;
unsigned long sonBipZamani   = 0;
bool buzzerAcik = false;
uint8_t aktifSesSeviyesi = 0;

// ---------------- HELPER FUNCTIONS ----------------

// Returns the median of 3 integers to filter out single-frame glitches
int medyan3(int a, int b, int c) {
  if (a > b) { int t = a; a = b; b = t; }
  if (b > c) { int t = b; b = c; c = t; }
  if (a > b) { int t = a; a = b; b = t; }
  return b;
}

int hamMesafeOlc() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  // 30,000 us timeout (~5 m) prevents the loop from stalling in open space
  unsigned long sure = pulseIn(ECHO_PIN, HIGH, 30000UL);
  if (sure == 0) {
    return MENZIL_DISI;
  }

  int cm = (int)(sure * 0.0343f / 2.0f);
  if (cm < 2 || cm > 400) {
    return MENZIL_DISI;
  }
  return cm;
}

void lcdGuncelle(int cm) {
  // Line 0: Distance readout (padded to 16 chars to avoid screen flicker)
  lcd.setCursor(0, 0);
  if (cm == MENZIL_DISI) {
    lcd.print("Mesafe: >400 cm ");
  } else {
    char satir0[17];
    snprintf(satir0, sizeof(satir0), "Mesafe: %3d cm  ", cm);
    lcd.print(satir0);
  }

  // Line 1: Status text and visual proximity bar
  lcd.setCursor(0, 1);
  if (cm > MAX_UYARI_CM) {
    lcd.print("Durum: GUVENLI  ");
  } else if (cm <= KRITIK_CM) {
    lcd.print("DUR! COK YAKIN! ");
  } else {
    // 8-block proximity bar for 11..50 cm: "YAKIN [#####   ]"
    int doluBlok = map(cm, KRITIK_CM, MAX_UYARI_CM, 8, 1);
    doluBlok = constrain(doluBlok, 1, 8);

    lcd.print("YAKIN [");
    for (int i = 0; i < 8; i++) {
      if (i < doluBlok) {
        lcd.write(0xFF); // HD44780 solid full-block character
      } else {
        lcd.print(' ');
      }
    }
    lcd.print(']');
  }
}

void buzzerGuncelle(int cm, unsigned long simdi) {
  if (cm > MAX_UYARI_CM) {
    // Safe zone: silent
    analogWrite(BUZZER_PIN, 0);
    buzzerAcik = false;
    aktifSesSeviyesi = 0;
    return;
  }

  if (cm <= KRITIK_CM) {
    // Critical zone: continuous alert at maximum volume
    analogWrite(BUZZER_PIN, SES_MAX);
    buzzerAcik = true;
    aktifSesSeviyesi = SES_MAX;
    return;
  }

  // Warning zone (11..50 cm): increase volume and shorten beep gap as distance drops
  uint8_t hedefSes = (uint8_t)map(cm, KRITIK_CM, MAX_UYARI_CM, SES_MAX, SES_MIN);
  hedefSes = constrain(hedefSes, SES_MIN, SES_MAX);

  unsigned long sessizSure = (unsigned long)map(cm, KRITIK_CM, MAX_UYARI_CM, 50, 420);

  if (buzzerAcik) {
    // Update volume immediately if distance changes mid-beep
    if (aktifSesSeviyesi != hedefSes) {
      analogWrite(BUZZER_PIN, hedefSes);
      aktifSesSeviyesi = hedefSes;
    }
    if (simdi - sonBipZamani >= BIP_SURESI_MS) {
      analogWrite(BUZZER_PIN, 0);
      buzzerAcik = false;
      sonBipZamani = simdi;
    }
  } else {
    if (simdi - sonBipZamani >= sessizSure) {
      analogWrite(BUZZER_PIN, hedefSes);
      buzzerAcik = true;
      aktifSesSeviyesi = hedefSes;
      sonBipZamani = simdi;
    }
  }
}

// ---------------- SETUP & LOOP ----------------

void setup() {
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  analogWrite(BUZZER_PIN, 0);

  Serial.begin(9600);
  Serial.println(F("Starting Parking Sensor..."));

  bool lcdBulundu = lcd.begin();
  if (lcdBulundu) {
    Serial.print(F("I2C LCD detected at address: 0x"));
    Serial.println(lcd.address(), HEX);
  } else {
    Serial.println(F("WARNING: Standard I2C LCD not found. Scanning full I2C bus..."));
    uint8_t bulunan = 0;
    for (uint8_t addr = 0x03; addr <= 0x77; addr++) {
      Wire.beginTransmission(addr);
      if (Wire.endTransmission() == 0) {
        Serial.print(F("  -> I2C device found at: 0x"));
        Serial.println(addr, HEX);
        bulunan++;
      }
    }
    if (bulunan == 0) {
      Serial.println(F("  -> No I2C devices responded (check SDA=A4, SCL=A5, VCC, GND)."));
    }
  }

  // Startup splash screen and short confirmation beep
  lcd.setCursor(0, 0);
  lcd.print("  Park Sensoru  ");
  lcd.setCursor(0, 1);
  lcd.print("  Hazirlaniyor  ");

  analogWrite(BUZZER_PIN, SES_MAX / 2);
  delay(120);
  analogWrite(BUZZER_PIN, 0);

  delay(1000);
  lcd.clear();
}

void loop() {
  unsigned long simdi = millis();

  // 1. Periodic distance measurement with median filtering
  if (simdi - sonOlcumZamani >= OLCUM_ARALIGI_MS) {
    sonOlcumZamani = simdi;

    olcumTampon[tamponIndeks] = hamMesafeOlc();
    tamponIndeks = (tamponIndeks + 1) % 3;
    mesafeCm = medyan3(olcumTampon[0], olcumTampon[1], olcumTampon[2]);
  }

  // 2. Real-time buzzer volume and beep control
  buzzerGuncelle(mesafeCm, simdi);

  // 3. Periodic LCD refresh and Serial telemetry
  if (simdi - sonLcdZamani >= LCD_ARALIGI_MS) {
    sonLcdZamani = simdi;
    lcdGuncelle(mesafeCm);

    Serial.print(F("Distance: "));
    if (mesafeCm == MENZIL_DISI) {
      Serial.print(F(">400"));
    } else {
      Serial.print(mesafeCm);
    }
    Serial.print(F(" cm | Audio PWM: "));
    Serial.println(aktifSesSeviyesi);
  }
}
