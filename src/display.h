#pragma once
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "esp_heap_caps.h"
#include "board_config.h"
#include "screen_choice.h"
static spi_device_handle_t lcd;
static uint16_t* fb;               // render target, native-endian RGB565
static uint8_t* dmaBuf[2];         // byte-swapped copies that the DMA engine reads
static spi_transaction_t dataTr[2][2];
static int curBuf = 0;
static bool inflight = false;

static void IRAM_ATTR preCb(spi_transaction_t* t) { gpio_set_level((gpio_num_t)LCD_DC, (int)(intptr_t)t->user); }

static void lcdCmd(uint8_t c, const uint8_t* d = nullptr, size_t n = 0) {
  spi_transaction_t t = {}; t.length = 8; t.tx_buffer = &c; t.user = (void*)0; spi_device_polling_transmit(lcd, &t);
  if (n) { spi_transaction_t u = {}; u.length = n * 8; u.tx_buffer = d; u.user = (void*)1; spi_device_polling_transmit(lcd, &u); }
}

static void lcdInit() {
  pinMode(LCD_DC, OUTPUT); pinMode(LCD_RST, OUTPUT); pinMode(LCD_BL, OUTPUT); digitalWrite(LCD_BL, LOW);
  spi_bus_config_t bus = {}; bus.mosi_io_num = LCD_MOSI; bus.miso_io_num = -1; bus.sclk_io_num = LCD_SCLK; bus.quadwp_io_num = -1; bus.quadhd_io_num = -1;
  bus.max_transfer_sz = 128 * 128;   // bytes per queued half-frame (16384)
  ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO));
  spi_device_interface_config_t dev = {}; dev.clock_speed_hz = LCD_SPI_HZ; dev.mode = 0; dev.spics_io_num = LCD_CS; dev.queue_size = 4; dev.pre_cb = preCb;
  ESP_ERROR_CHECK(spi_bus_add_device(SPI2_HOST, &dev, &lcd));
}

static void lcdStartPlain() {
  digitalWrite(LCD_RST, HIGH); delay(10); digitalWrite(LCD_RST, LOW); delay(20); digitalWrite(LCD_RST, HIGH); delay(120);
  lcdCmd(0x01); delay(120);                                  // software reset
  lcdCmd(0x11); delay(120);                                  // sleep out
  uint8_t colmod = 0x55; lcdCmd(0x3A, &colmod, 1);           // 16-bit colour
  uint8_t madctl = LCD_MADCTL; lcdCmd(0x36, &madctl, 1);
  lcdCmd(LCD_INVERT ? 0x21 : 0x20);                          // inversion on/off
  lcdCmd(0x13);                                              // normal display mode
  lcdCmd(0x29); delay(20);                                   // display on
}

// Byte-swap the frame (the panel wants big-endian pixels), wait for the previous DMA, then queue this one.
static void present() {
  uint16_t* out = (uint16_t*)dmaBuf[curBuf];
  for (int i = 0; i < 128 * 128; ++i) out[i] = __builtin_bswap16(fb[i]);
  if (inflight) { spi_transaction_t* r; for (int i = 0; i < 2; i++) spi_device_get_trans_result(lcd, &r, portMAX_DELAY); inflight = false; }
  uint8_t ca[4] = {0, (uint8_t)screen::winX, 0, (uint8_t)(screen::winX + 127)}, ra[4] = {0, (uint8_t)screen::winY, 0, (uint8_t)(screen::winY + 127)};
  lcdCmd(0x2A, ca, 4); lcdCmd(0x2B, ra, 4); lcdCmd(0x2C);
  for (int h = 0; h < 2; h++) {
    spi_transaction_t& t = dataTr[curBuf][h]; memset(&t, 0, sizeof(t));
    t.length = 128 * 64 * 2 * 8; t.tx_buffer = (uint8_t*)out + h * 128 * 64 * 2; t.user = (void*)1;
    spi_device_queue_trans(lcd, &t, portMAX_DELAY);
  }
  inflight = true; curBuf ^= 1;
}

// Send the frame as it is and wait until the panel has all of it.
static void presentNow() {
  present();
  spi_transaction_t* r; for (int i = 0; i < 2; i++) spi_device_get_trans_result(lcd, &r, portMAX_DELAY);
  inflight = false;
}

// Find out which screen this is and start it: see screen_choice.h.
static void screenBegin() {
  bool known = screen::readId() == screen::KNOWN_ID;
  lcdInit();
  screen::begin(known, fb, lcdStartPlain, [](uint8_t c, const uint8_t* d, size_t n) { lcdCmd(c, d, n); }, presentNow);
}

