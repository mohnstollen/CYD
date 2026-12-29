// Wetter, Spritpreise und Aktienkurse auf dem CYD (ESP32-2432S028).
//
// Die drei Ansichten wechseln alle VIEW_SECONDS Sekunden; Antippen blättert
// sofort weiter. Einstellungen: src/config.h (Vorlage config.example.h).

#include <Arduino.h>
#include "ui.h"
#include <LGFX_AUTODETECT.hpp>

#include "config.h"   // fehlt? config.example.h nach config.h kopieren und anpassen
#include "net.h"

extern const uint8_t fontKlein[] asm("_binary_assets_fonts_klein_vlw_start");
extern const uint8_t fontText[] asm("_binary_assets_fonts_text_vlw_start");
extern const uint8_t fontTitel[] asm("_binary_assets_fonts_titel_vlw_start");
extern const uint8_t fontZahl[] asm("_binary_assets_fonts_zahl_vlw_start");
extern const uint8_t fontGross[] asm("_binary_assets_fonts_gross_vlw_start");

static LGFX lcd;
static LGFX_Sprite strip(&lcd);
static AppData data;
static uint32_t dataVersion = 0;
static int view = ui::VIEW_WEATHER;
static uint32_t viewSince = 0;

static time_t clockNow() {
  time_t t = time(nullptr);
  return t > 1700000000 ? t : 0;   // vor der ersten NTP-Antwort unbekannt
}

static void redraw() {
  time_t now = clockNow();
  for (int y = 0; y < ui::H; y += ui::STRIP_H) {
    ui::draw(strip, y, ui::View(view), data, now);
    strip.pushSprite(0, y);
  }
}

// true genau einmal pro Antippen
static bool tapped() {
  static uint8_t pressed = 0;   // aufeinanderfolgende Messungen mit Berührung
  int32_t x, y;
  if (!lcd.getTouch(&x, &y)) {
    pressed = 0;
    return false;
  }
  if (pressed < 3) pressed++;
  return pressed == 2;
}

void setup() {
  Serial.begin(115200);
  Serial.println("\nCYD-Anzeige");
  for (int pin : {4, 16, 17}) {   // RGB-LED auf der Rückseite aus (leuchtet bei LOW)
    pinMode(pin, OUTPUT);
    digitalWrite(pin, HIGH);
  }

  if (!lcd.init()) Serial.println("Display nicht erkannt – anderes CYD-Modell?");
  lcd.setRotation(DISPLAY_ROTATION);
  if (DISPLAY_INVERT) lcd.invertDisplay(!lcd.getInvert());
  lcd.setBrightness(BRIGHTNESS);

  strip.setColorDepth(16);
  bool ok = strip.createSprite(ui::W, ui::STRIP_H);
  ok &= ui::begin({fontKlein, fontText, fontTitel, fontZahl, fontGross},
                  {LOCATION_NAME, FUEL_RADIUS_KM, STOCKS});
  if (!ok) Serial.println("Zu wenig Speicher für die Anzeige");

  netBegin();
  viewSince = millis();
}

void loop() {
  static time_t shownMinute = -1;
  bool dirty = netSnapshot(data, dataVersion);

  if (tapped() || millis() - viewSince >= VIEW_SECONDS * 1000UL) {
    view = (view + 1) % ui::VIEW_COUNT;
    viewSince = millis();
    dirty = true;
  }
  if (clockNow() / 60 != shownMinute) {
    shownMinute = clockNow() / 60;
    dirty = true;
  }
  if (dirty) redraw();
  delay(20);
}
