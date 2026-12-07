# Arduino Parking Sensor

An ultrasonic parking sensor built with an Arduino Uno, HC-SR04 sensor, passive buzzer, and a 16x2 I2C LCD. As an obstacle gets closer, the system increases both the beep rate and the buzzer volume directly via PWM without an external amplifier or third-party LCD libraries.

## Features

- **PWM Volume Control:** Drives a passive buzzer on Pin `6` (~980 Hz) using `analogWrite()` duty-cycle control to scale volume with distance.
- **Dynamic Beep Rate:** Beep gap drops from `420 ms` to `50 ms` between `50 cm` and `10 cm`, then switches to a continuous max-volume tone at `<= 10 cm`.
- **Non-Blocking Timing:** Uses `millis()` for sensor polling (`60 ms`), LCD refresh (`150 ms`), and buzzer timing instead of `delay()`.
- **Median Filter:** Applies a 3-sample median filter to HC-SR04 readings to ignore single-frame ultrasonic spikes.
- **Custom I2C LCD Driver (`I2C_LCD.h`):** Lightweight PCF8574/HD44780 driver built directly on `Wire.h` with automatic I2C address scanning (`0x27`, `0x3F`, etc.) and I2C timeout protection.

## Hardware

| Component | Qty | Notes |
| :--- | :---: | :--- |
| Arduino Uno (or Nano) | 1 | ATmega328P |
| HC-SR04 Ultrasonic Sensor | 1 | 2–400 cm range |
| 16x2 I2C LCD (PCF8574) | 1 | Auto-detected (tested at `0x27`) |
| Passive Buzzer | 1 | Active buzzer also supported via `AKTIF_BUZZER` |
| 330 Ω Resistors | 2 | Wired in parallel (`165 Ω` equivalent) for safe pin current and louder output |
| Breadboard & Jumper Wires | 1 set | |

## Wiring

| Module | Pin | Arduino / Rail |
| :--- | :--- | :--- |
| **HC-SR04** | `VCC` / `GND` | `5V` / `GND` |
| **HC-SR04** | `TRIG` / `ECHO` | `D9` / `D8` |
| **Buzzer** | `+` / `-` | `D6` (via 2x 330 Ω parallel) / `GND` |
| **I2C LCD** | `VCC` / `GND` | `5V` / `GND` |
| **I2C LCD** | `SDA` / `SCL` | `A4` / `A5` |

```text
                       +-----------------------+
                       |      Arduino Uno      |
                       |                       |
   Breadboard (+) <----+ 5V                 D9 +----> HC-SR04 TRIG
   Breadboard (-) <----+ GND                D8 +----> HC-SR04 ECHO
                       |                       |
   I2C LCD SDA    <----+ A4                 D6 +--+--[ 330 Ω ]--+--> Buzzer (+)
   I2C LCD SCL    <----+ A5                    |  +--[ 330 Ω ]--+
                       +-----------------------+    (Parallel = 165 Ω)
```

## How It Works

- **Distance Measurement:** Triggers the HC-SR04 for `10 µs` and reads the echo with a `30 ms` timeout (~5 m max) so the loop never hangs in open space. Readings outside `2–400 cm` are treated as out of range, and a 3-sample median filter smooths out noise.
- **Volume Control via PWM:** Unlike `tone()`, which uses a fixed 50% duty cycle, `analogWrite()` on Pin `6` (~980 Hz) lets the duty cycle control loudness directly: `0` is silent, `12` is soft, and `127` (50% duty cycle) gives maximum volume on a passive buzzer.
- **Distance Zones:**

| Distance | LCD Line 0 | LCD Line 1 | Buzzer |
| :--- | :--- | :--- | :--- |
| `> 50 cm` | `Mesafe:  57 cm` | `Durum: GUVENLI` | Off (`PWM = 0`) |
| `11 – 50 cm` | `Mesafe:  24 cm` | `YAKIN [#####   ]` | PWM `12 -> 127`, gap `420 -> 50 ms` |
| `<= 10 cm` | `Mesafe:   8 cm` | `DUR! COK YAKIN!` | Continuous max volume (`PWM = 127`) |

## Setup

No external libraries are needed since `I2C_LCD.h` is included in the repository.

1. Download or clone the repository and open `Parking_Sensor.ino` in Arduino IDE.
2. Select **Arduino Uno** and your serial port under **Tools**, then upload.
3. Optional: open Serial Monitor at `9600` baud to view the detected I2C address, distance, and PWM output.

## Configuration

Main parameters can be adjusted at the top of `Parking_Sensor.ino`:

```cpp
const uint8_t TRIG_PIN   = 9;
const uint8_t ECHO_PIN   = 8;
const uint8_t BUZZER_PIN = 6;     // PWM pin (~980 Hz on D5/D6)

const bool AKTIF_BUZZER  = false; // Set true for an active buzzer (PWM 45..255)

const int MAX_UYARI_CM   = 50;    // Warning threshold (cm)
const int KRITIK_CM      = 10;    // Continuous alert threshold (cm)
```
## DEMO

https://github.com/user-attachments/assets/fcf5e017-636d-4e3e-b087-2c0ac806718a


