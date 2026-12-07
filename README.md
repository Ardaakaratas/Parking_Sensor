# Arduino Parking Sensor with Distance-Based Volume Control & I2C LCD

An Arduino-based ultrasonic parking sensor that measures distance in real time, displays the distance alongside a live proximity bar on a 4-pin (I2C) 16×2 LCD, and dynamically scales **both the buzzer volume and beep frequency** as an obstacle gets closer — all without any external amplifier circuit or third-party Arduino libraries.

---

## Features

- **Distance-Based Volume Control (No External Amplifier):** Uses PWM duty-cycle modulation on Pin `6` (~980 Hz) to smoothly increase and decrease buzzer volume according to distance.
- **Dynamic Beep Rate:** Beep intervals shorten from `420 ms` down to `50 ms` between `50 cm` and `10 cm`, switching to a continuous maximum-volume alert at `≤ 10 cm`.
- **Non-Blocking Architecture (`millis()`):** Sensor sampling (`60 ms`), LCD updates (`150 ms`), and buzzer timing run independently without blocking `delay()` calls, ensuring instant reaction to sudden distance changes.
- **Median Noise Filtering:** Uses a 3-sample rolling median filter on HC-SR04 readings to eliminate single-frame ultrasonic spikes and keep both audio and display readings stable.
- **Zero-Dependency I2C LCD Driver (`I2C_LCD.h`):** Built-in HD44780/PCF8574 driver using only Arduino's native `Wire.h`. Automatically scans and detects the LCD's I2C address (`0x27`, `0x3F`, or any `0x20–0x27` / `0x38–0x3F` address) and protects against I2C bus lockups with `Wire.setWireTimeout()`.
- **Flicker-Free 16×2 LCD Output:** Displays live distance in centimeters and an 8-block visual proximity bar without calling `lcd.clear()` on every refresh.
- **Serial Diagnostics:** Outputs startup I2C scan results, live distance, and active PWM volume level at `9600` baud.

---

## Hardware Requirements

| Component | Quantity | Notes |
| :--- | :---: | :--- |
| Arduino Uno (or Nano) | 1 | ATmega328P-based board |
| HC-SR04 Ultrasonic Distance Sensor | 1 | 2 cm – 400 cm range |
| 16×2 I2C LCD Display (4-pin PCF8574) | 1 | Tested at I2C address `0x27` (auto-detected) |
| Passive Buzzer | 1 | Active buzzer also supported via `AKTIF_BUZZER` flag |
| 330 Ω Resistors | 2 | Wired **in parallel** to form an equivalent **165 Ω** resistor |
| Breadboard | 1 | Used to distribute `5V` / `GND` rails and mount components |
| Jumper Wires | ~12 | Male-to-Male and Female-to-Male (for the 4-pin LCD) |

> **Why two 330 Ω resistors in parallel?**
> Connecting two `330 Ω` resistors side-by-side in parallel gives an equivalent resistance of:
>
> $$R_{\text{eq}} = \frac{330 \times 330}{330 + 330} = 165\ \Omega$$
>
> This keeps peak GPIO current well within the Arduino pin's safe limit (~20–30 mA) while delivering louder, clearer audio than a single `330 Ω` resistor.

---

## Wiring & Pinout

### Pin Connections

| Module | Module Pin | Connection |
| :--- | :--- | :--- |
| **Power Rails** | Arduino `5V` | Breadboard `+` (red) power rail |
| **Power Rails** | Arduino `GND` | Breadboard `-` (blue) ground rail |
| **HC-SR04** | `VCC` | Breadboard `+` rail (`5V`) |
| **HC-SR04** | `GND` | Breadboard `-` rail (`GND`) |
| **HC-SR04** | `TRIG` | Arduino Digital Pin `9` |
| **HC-SR04** | `ECHO` | Arduino Digital Pin `8` |
| **Buzzer** | `+` (longer leg) | Via **2 × 330 Ω parallel resistors (165 Ω)** → Arduino PWM Pin `6` |
| **Buzzer** | `-` (shorter leg) | Breadboard `-` rail (`GND`) |
| **I2C 16×2 LCD** | `VCC` | Breadboard `+` rail (`5V`) |
| **I2C 16×2 LCD** | `GND` | Breadboard `-` rail (`GND`) |
| **I2C 16×2 LCD** | `SDA` | Arduino Analog Pin `A4` |
| **I2C 16×2 LCD** | `SCL` | Arduino Analog Pin `A5` |

### Wiring Schematic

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

   HC-SR04 VCC & I2C LCD VCC -------------> Breadboard (+) 5V rail
   HC-SR04 GND, I2C LCD GND, Buzzer (-) --> Breadboard (-) GND rail
```

---

## How It Works

### 1. Ultrasonic Distance Measurement & Filtering
The Arduino triggers the HC-SR04 with a `10 µs` HIGH pulse on `TRIG` (`D9`) and measures the return echo duration on `ECHO` (`D8`) using `pulseIn()` with a `30,000 µs` timeout (~5 m) so the loop never stalls when pointed into open space. Distance is computed from the speed of sound:

$$d\text{ (cm)} = \frac{t\ (\mu\text{s}) \times 0.0343}{2}$$

Readings outside `2–400 cm` are treated as out of range (`>400 cm`). Every new sample is inserted into a 3-element ring buffer, and the **median** of the last 3 readings is used to reject isolated reflection glitches.

### 2. Distance-Based Volume Control with PWM
Arduino's built-in `tone()` function generates a fixed 50% duty-cycle square wave — it changes **pitch**, not **volume**.

To control **volume** directly from an Arduino pin without extra hardware, this project drives the passive buzzer with `analogWrite()` on **Pin `6`**, whose default hardware PWM frequency is approximately **980 Hz** (an ideal parking-sensor tone). For a square wave of duty cycle $D \in [0, 1]$, the fundamental harmonic amplitude scales with $\sin(\pi D)$:

- `analogWrite(6, 0)` → 0% duty cycle (silent)
- `analogWrite(6, 12)` → ~5% duty cycle (soft beep)
- `analogWrite(6, 127)` → 50% duty cycle (**maximum volume**)

*(Values above `127` decrease volume symmetrically back toward `0` at `255` for a passive buzzer.)*

As the obstacle moves from `50 cm` down to `10 cm`, the firmware linearly maps the distance to:
- **PWM volume:** `12` → `127`
- **Silent gap between beeps:** `420 ms` → `50 ms` (fixed `55 ms` beep duration)

### 3. Behavior Zones & LCD Display

| Distance Range | LCD Line 0 | LCD Line 1 | Buzzer Behavior |
| :--- | :--- | :--- | :--- |
| `> 400 cm` | `Mesafe: >400 cm ` | `Durum: GUVENLI  ` | Silent (`PWM = 0`) |
| `51 – 400 cm` | `Mesafe:  57 cm  ` | `Durum: GUVENLI  ` | Silent (`PWM = 0`) |
| `11 – 50 cm` | `Mesafe:  24 cm  ` | `YAKIN [#####   ]` | Volume `12 → 127`, beep gap `420 → 50 ms` |
| `≤ 10 cm` | `Mesafe:   8 cm  ` | `DUR! COK YAKIN! ` | Continuous tone at max volume (`PWM = 127`) |

---

## Project Structure

```text
park_sensoru/
├── park_sensoru.ino   # Main non-blocking firmware (sensor, median filter, PWM audio, LCD UI)
├── I2C_LCD.h          # Self-contained PCF8574 16x2 I2C LCD driver with auto address scan
├── README.md          # Project documentation
└── .gitignore         # Ignored build/OS files
```

---

## Setup & Upload

No external libraries need to be installed — `I2C_LCD.h` is bundled right inside the sketch folder.

### Option A: Arduino IDE
1. Clone or download this repository and open `park_sensoru/park_sensoru.ino` in **Arduino IDE**.
2. Go to **Tools → Board** and select **Arduino Uno** *(or your AVR board)*.
3. Go to **Tools → Port** and select your Arduino's USB serial port.
4. Click **Upload** (`→`).
5. *(Optional)* Open **Tools → Serial Monitor** at `9600` baud to inspect the auto-detected I2C address and live distance/PWM telemetry.

### Option B: `arduino-cli`
```bash
# 1. Compile the sketch
arduino-cli compile --fqbn arduino:avr:uno ./park_sensoru

# 2. Upload to your board (replace the port with your own serial port)
arduino-cli upload -p /dev/cu.usbserial-A5069RR4 --fqbn arduino:avr:uno ./park_sensoru
```

---

## Configuration & Customization

All key parameters are defined at the top of `park_sensoru.ino`:

```cpp
const uint8_t TRIG_PIN   = 9;
const uint8_t ECHO_PIN   = 8;
const uint8_t BUZZER_PIN = 6;     // Must be a PWM pin (~980 Hz on D5/D6)

const bool AKTIF_BUZZER  = false; // Set to true if using an Active Buzzer (PWM 45..255)

const int MAX_UYARI_CM   = 50;    // Warning zone threshold (cm)
const int KRITIK_CM      = 10;    // Continuous max-volume alert threshold (cm)
```

- **Using an Active Buzzer?** Change `AKTIF_BUZZER` from `false` to `true` so PWM maps across `45–255`.
- **Want a longer detection range?** Increase `MAX_UYARI_CM` (e.g., to `100` for 1 meter).

---

## Troubleshooting

| Symptom | Cause & Fix |
| :--- | :--- |
| **LCD backlight is on, but no text appears** | Turn the small blue contrast potentiometer on the back of the I2C module slowly with a screwdriver until characters appear. |
| **Serial Monitor prints `Hicbir I2C cihaz yanit vermedi`** | Check that `SDA → A4`, `SCL → A5`, `VCC → 5V`, and `GND → GND` are firmly seated. On full-size breadboards, make sure the `+`/`-` power rails aren't split in the middle. Press the Arduino **Reset** button after fixing cables. |
| **Buzzer is very quiet** | Verify the two `330 Ω` resistors are wired **in parallel** (`165 Ω`), not in series (`660 Ω`). If using an active buzzer, set `AKTIF_BUZZER = true`. |
| **Distance jumps randomly** | Make sure the HC-SR04 `VCC` is getting a solid `5V` and there are no loose jumper wires on `TRIG` (`D9`) / `ECHO` (`D8`). |

---

## License

This project is open source and available under the [MIT License](https://opensource.org/licenses/MIT).

## DEMO

https://github.com/user-attachments/assets/fcf5e017-636d-4e3e-b087-2c0ac806718a


