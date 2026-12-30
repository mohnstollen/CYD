// Guition JC3248W535C: ESP32-S3, 3,5" 320x480, AXS15231B (QSPI) mit kapazitivem Touch.
//
// Der Displaychip kann weder ins Querformat drehen noch einen Ausschnitt
// aktualisieren. Das Bild wird deshalb gedreht im PSRAM gesammelt und immer
// vollständig übertragen.
#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include <Wire.h>

#include "board.h"
#include "settings.h"

extern const uint8_t fontKlein[] asm("_binary_assets_fonts480_klein_vlw_start");
extern const uint8_t fontText[] asm("_binary_assets_fonts480_text_vlw_start");
extern const uint8_t fontTitel[] asm("_binary_assets_fonts480_titel_vlw_start");
extern const uint8_t fontZahl[] asm("_binary_assets_fonts480_zahl_vlw_start");
extern const uint8_t fontGross[] asm("_binary_assets_fonts480_gross_vlw_start");

static const int PANEL_W = 320, PANEL_H = 480;   // Hochformat, wie das Panel verdrahtet ist
static_assert(ui::W == PANEL_H && ui::H == PANEL_W, "UI_480X320 fehlt in den build_flags");

static const int PIN_BACKLIGHT = 1;
static const int TOUCH_SDA = 4, TOUCH_SCL = 8;
static const uint8_t TOUCH_ADDRESS = 0x3B;

static Arduino_ESP32QSPI bus(45 /* CS */, 47 /* SCK */, 21, 48, 40, 39 /* D0-D3 */);
static Arduino_AXS15231B panel(&bus, GFX_NOT_DEFINED /* RST */, 0, false, PANEL_W, PANEL_H);
static uint16_t* frame = nullptr;
static bool lit = false;

ui::FontData boardFonts() { return {fontKlein, fontText, fontTitel, fontZahl, fontGross}; }

bool boardBegin() {
  Serial.setTxTimeoutMs(10);   // ohne angeschlossenen PC nicht auf das Log warten
  Wire.begin(TOUCH_SDA, TOUCH_SCL, 400000);
  pinMode(PIN_BACKLIGHT, OUTPUT);
  digitalWrite(PIN_BACKLIGHT, LOW);   // dunkel, bis das erste Bild steht
  frame = static_cast<uint16_t*>(ps_malloc(PANEL_W * PANEL_H * sizeof(uint16_t)));
  if (!frame) {
    Serial.println("Kein PSRAM gefunden");
    return false;
  }
  if (!panel.begin()) return false;
  panel.invertDisplay(DISPLAY_INVERT);
  return true;
}

void boardPush(LGFX_Sprite& strip, int y0) {
  if (!frame) return;
  const uint16_t* src = static_cast<const uint16_t*>(strip.getBuffer());
  for (int y = y0; y < y0 + strip.height() && y < ui::H; y++) {
    for (int x = 0; x < ui::W; x++) {
      const uint16_t color = __builtin_bswap16(*src++);   // Sprites liegen Big-Endian im Speicher
      const int px = DISPLAY_ROTATION == 3 ? y : PANEL_W - 1 - y;
      const int py = DISPLAY_ROTATION == 3 ? PANEL_H - 1 - x : x;
      frame[py * PANEL_W + px] = color;
    }
  }
  if (y0 + strip.height() < ui::H) return;
  panel.draw16bitRGBBitmap(0, 0, frame, PANEL_W, PANEL_H);
  if (!lit) {
    analogWrite(PIN_BACKLIGHT, BRIGHTNESS);
    lit = true;
  }
}

bool boardTouched() {
  static const uint8_t READ[11] = {0xB5, 0xAB, 0xA5, 0x5A, 0, 0, 0, 8};
  Wire.beginTransmission(TOUCH_ADDRESS);
  Wire.write(READ, sizeof(READ));
  if (Wire.endTransmission() != 0) return false;
  if (Wire.requestFrom(TOUCH_ADDRESS, uint8_t(8)) != 8) return false;
  uint8_t d[8];
  for (uint8_t& b : d) b = Wire.read();
  // d[0]: Geste, d[1]: Zahl der Finger, danach die Koordinaten im Hochformat
  if (d[0] != 0 || d[1] == 0 || d[1] > 2) return false;
  const int x = (d[2] & 0x0F) << 8 | d[3], y = (d[4] & 0x0F) << 8 | d[5];
  return x < PANEL_W && y < PANEL_H;
}
