// LOLIN / WEMOS S3 Mini Pro  (ESP32-S3FH4R2: 4 MB flash, 2 MB PSRAM, 0.85" 128x128 LCD)
// Pins confirmed from a working ESPHome config for this exact board.
#pragma once

// ---- LCD (SPI) --------------------------------------------------------------------------
#define LCD_SCLK   40
#define LCD_MOSI   38
#define LCD_CS     35
#define LCD_DC     36
#define LCD_RST    34
#define LCD_BL     33          // backlight, HIGH = on
#define LCD_SPI_HZ 40000000    // 80 MHz also worked for the ESPHome user; 40 MHz is the safe start

// How the plain start-up sets the panel. Where the picture sits in its memory is in screen_choice.h.
// Keep the controller unmirrored and turn the picture in software: mirroring moves the visible part of its memory.
#define LCD_MADCTL  0x08       // BGR, not mirrored
#define LCD_INVERT  1          // this panel needs colour inversion ON

// ---- user buttons (active low) ----------------------------------------------------------
#define BTN_LEFT    0
#define BTN_MIDDLE  47
#define BTN_RIGHT   48

// ---- RGB LED (WS2812): data pin, and a pin that must be HIGH to power it -----------------
#define LED_DATA    8
#define LED_POWER   7
#define LED_LEVEL   0.12f      // 0..1 brightness scale for the mood colour

// ---- behaviour ---------------------------------------------------------------------------
#define FRAME_MS          33   // frame cap (about 30 fps)
#define AUTOPILOT_RESUME  45000 // ms of quiet after a button press before autopilot resumes
