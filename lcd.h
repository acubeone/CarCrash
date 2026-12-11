// vim: filetype=arduino

// Notes:
//  Must use a LCD with I2C support.
//  Change LCD_ADDR to match the mapped address of the LCD display, default: 32 (0x20)

#ifndef _LCD_H_
#define _LCD_H_

#include <Arduino.h>
#include <Wire.h>

enum {
  LCD_ADDR = 0x20,
  LCD_BACKLIGHT = 0x08, // 0b00001000 -> Keeps backlight on (bit 3)
  LCD_PIN_E = 0x04,     // 0b00000100 -> Enable bit (bit 2)
  LCD_PIN_RS = 0x01,    // 0b00000001 -> Register select bit (bit 0)
};

static inline void lcd_send_nibble(byte nibble, byte mode) {
  byte data = (nibble & 0xf0) | mode | LCD_BACKLIGHT;

  Wire.beginTransmission(LCD_ADDR);
  Wire.write(data | LCD_PIN_E); // Pulse enable high
  Wire.endTransmission();
  delayMicroseconds(1); // Wait a moment

  Wire.beginTransmission(LCD_ADDR);
  Wire.write(data & ~LCD_PIN_E); // Pulse enable low
  Wire.endTransmission();
  delayMicroseconds(50); // Wait until command settle
}

static inline void lcd_send_byte(byte value, byte mode) {
  lcd_send_nibble(value & 0xf0, mode);        // Send high nibble
  lcd_send_nibble((value << 4) & 0xf0, mode); // send lower nibble
}

static inline void lcd_command(byte cmd) {
  lcd_send_byte(cmd, 0);

  // Wait a bit more if Clear Display or Return Home commands are sent
  if (cmd == 0x01 || cmd == 0x02)
    delay(2);
}

static inline void lcd_clear() {
  lcd_command(0x01);
}

static inline void lcd_setup(void) {
  // Seems like the HD44780 needs a specific startup sequence
  lcd_send_nibble(0x30, 0);
  delayMicroseconds(4500);
  lcd_send_nibble(0x30, 0);
  delayMicroseconds(150);
  lcd_send_nibble(0x30, 0);
  delayMicroseconds(150);
  lcd_send_nibble(0x20, 0); // Force LCD into 4-bit interface mode
  delayMicroseconds(150);

  lcd_command(0x28); // Function Set: 4-bit mode, 2 lines, 5x8 font
  lcd_command(0x0c); // Display: Display ON, Cursor OFF, Blink OFF
  lcd_command(0x06); // Entry Mode: Increment cursor automatically
  lcd_command(0x01); // Clear display
}

static inline void lcd_write_data(byte data) {
  lcd_send_byte(data, LCD_PIN_RS);
}

static inline void lcd_set_cursor(uint8_t row, uint8_t col) {
  static const uint8_t row_offsets[] = {0x00, 0x40, 0x14, 0x54};
  if (row > 3)
    row = 0; // Prevent overflow, and set cursor home at any invalid position

  lcd_command(0x80 | (row_offsets[row] + col));
}

static inline void lcd_print(const char *msg, uint8_t row, uint8_t col) {
  lcd_set_cursor(row, col);

  while (*msg != '\0') {
    lcd_write_data((byte)*msg);
    msg += 1;
  }
}

static inline void lcd_nprint(const char *msg, uint8_t row, uint8_t col, size_t size) {
  lcd_set_cursor(row, col);

  while (size > 0 && *msg != '\0') {
    lcd_write_data((byte)*msg);
    msg += 1;
    size -= 1;
  }
}

#endif
