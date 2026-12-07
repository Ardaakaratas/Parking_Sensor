#ifndef I2C_LCD_H
#define I2C_LCD_H

#include <Arduino.h>
#include <Wire.h>
#include <Print.h>

// Lightweight PCF8574-based 4-pin (I2C) 16x2 HD44780 LCD driver.
// Supports automatic I2C address detection (0x27, 0x3F, and all PCF8574/A addresses).
class I2C_LCD : public Print {
public:
  I2C_LCD(uint8_t cols = 16, uint8_t rows = 2)
    : _addr(0x27), _cols(cols), _rows(rows), _backlight(0x08), _found(false) {}

  bool begin() {
    Wire.begin();
    Wire.setWireTimeout(3000, true);
    _addr = scanAddress();

    delay(50);
    expanderWrite(0x00);
    delay(100);

    // HD44780 4-bit initialization sequence
    write4bits(0x30);
    delayMicroseconds(4500);
    write4bits(0x30);
    delayMicroseconds(4500);
    write4bits(0x30);
    delayMicroseconds(150);
    write4bits(0x20); // Switch to 4-bit mode

    command(0x28); // 4-bit, 2 lines, 5x8 font
    command(0x0C); // Display ON, cursor OFF
    clear();
    command(0x06); // Entry mode: left-to-right

    return _found;
  }

  uint8_t address() const { return _addr; }
  bool isConnected() const { return _found; }

  void clear() {
    command(0x01);
    delayMicroseconds(2000);
  }

  void setCursor(uint8_t col, uint8_t row) {
    static const uint8_t rowOffsets[2] = {0x00, 0x40};
    if (row >= _rows) row = _rows - 1;
    if (col >= _cols) col = _cols - 1;
    command(0x80 | (col + rowOffsets[row]));
  }

  void setBacklight(bool on) {
    _backlight = on ? 0x08 : 0x00;
    expanderWrite(0x00);
  }

  size_t write(uint8_t value) override {
    send(value, 0x01); // RS = 1 (data)
    return 1;
  }

private:
  uint8_t _addr;
  uint8_t _cols;
  uint8_t _rows;
  uint8_t _backlight;
  bool _found;

  static const uint8_t BIT_EN = 0x04;

  uint8_t scanAddress() {
    // Probe the two most common PCF8574 addresses first
    const uint8_t common[] = {0x27, 0x3F};
    for (uint8_t i = 0; i < 2; i++) {
      if (probe(common[i])) {
        _found = true;
        return common[i];
      }
    }
    // Scan remaining PCF8574 (0x20-0x27) and PCF8574A (0x38-0x3F) addresses
    for (uint8_t a = 0x20; a <= 0x27; a++) {
      if (probe(a)) {
        _found = true;
        return a;
      }
    }
    for (uint8_t a = 0x38; a <= 0x3F; a++) {
      if (probe(a)) {
        _found = true;
        return a;
      }
    }
    _found = false;
    return 0x27;
  }

  bool probe(uint8_t addr) {
    Wire.beginTransmission(addr);
    return (Wire.endTransmission() == 0);
  }

  void command(uint8_t value) {
    send(value, 0x00); // RS = 0 (command)
  }

  void send(uint8_t value, uint8_t mode) {
    uint8_t highNibble = value & 0xF0;
    uint8_t lowNibble = (value << 4) & 0xF0;
    write4bits(highNibble | mode);
    write4bits(lowNibble | mode);
  }

  void write4bits(uint8_t value) {
    expanderWrite(value);
    pulseEnable(value);
  }

  void expanderWrite(uint8_t data) {
    Wire.beginTransmission(_addr);
    Wire.write(data | _backlight);
    Wire.endTransmission();
  }

  void pulseEnable(uint8_t data) {
    expanderWrite(data | BIT_EN);
    delayMicroseconds(1);
    expanderWrite(data & ~BIT_EN);
    delayMicroseconds(50);
  }
};

#endif
