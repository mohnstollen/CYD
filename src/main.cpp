// Wetter, Spritpreise und Aktienkurse auf dem CYD oder dem JC3248W535C.
//
// Die drei Ansichten wechseln alle VIEW_SECONDS Sekunden; Antippen blättert
// sofort weiter. Einstellungen: src/config.h (Vorlage config.example.h).

#include <Arduino.h>
#include "board.h"
#include "net.h"
#include "settings.h"

static LGFX_Sprite strip;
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
    boardPush(strip, y);
  }
}

// true genau einmal pro Antippen
static bool tapped() {
  static uint8_t pressed = 0;   // aufeinanderfolgende Messungen mit Berührung
  if (!boardTouched()) {
    pressed = 0;
    return false;
  }
  if (pressed < 3) pressed++;
  return pressed == 2;
}

void setup() {
  Serial.begin(115200);
  Serial.println("\nWetter-, Sprit- und Kursanzeige");
  if (!boardBegin()) Serial.println("Display nicht erkannt – falsches Gerät (pio run -e …)?");

  strip.setColorDepth(16);
  bool ok = strip.createSprite(ui::W, ui::STRIP_H);
  ok &= ui::begin(boardFonts(), {LOCATION_NAME, FUEL_RADIUS_KM, STOCKS});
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
