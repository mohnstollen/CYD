// CYD: ESP32-2432S028 (ILI9341 oder ST7789, resistiver Touch) und 2432W328.
#include <Arduino.h>
#include "board.h"
#include <LGFX_AUTODETECT.hpp>

#include "settings.h"

extern const uint8_t fontKlein[] asm("_binary_assets_fonts_klein_vlw_start");
extern const uint8_t fontText[] asm("_binary_assets_fonts_text_vlw_start");
extern const uint8_t fontTitel[] asm("_binary_assets_fonts_titel_vlw_start");
extern const uint8_t fontZahl[] asm("_binary_assets_fonts_zahl_vlw_start");
extern const uint8_t fontGross[] asm("_binary_assets_fonts_gross_vlw_start");

static LGFX lcd;

ui::FontData boardFonts() { return {fontKlein, fontText, fontTitel, fontZahl, fontGross}; }

bool boardBegin() {
  for (int pin : {4, 16, 17}) {   // RGB-LED auf der Rückseite aus (leuchtet bei LOW)
    pinMode(pin, OUTPUT);
    digitalWrite(pin, HIGH);
  }
  bool ok = lcd.init();
  lcd.setRotation(DISPLAY_ROTATION);
  if (DISPLAY_INVERT) lcd.invertDisplay(!lcd.getInvert());
  lcd.setBrightness(BRIGHTNESS);
  return ok;
}

void boardPush(LGFX_Sprite& strip, int y) { strip.pushSprite(&lcd, 0, y); }

bool boardTouched() {
  int32_t x, y;
  return lcd.getTouch(&x, &y);
}
