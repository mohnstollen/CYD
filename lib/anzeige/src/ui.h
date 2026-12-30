// Zeichnet die drei Ansichten: 320x240 (CYD) oder mit -D UI_480X320 in 480x320.
//
// Der CYD hat kein PSRAM; ein ganzes Bild in 16 Bit (150 KB) passt nicht in den
// Speicher. Deshalb wird in Streifen gerendert: Der Aufrufer gibt einen Sprite
// mit STRIP_H Zeilen und die y-Position des Streifens an. Das flackert nicht
// und braucht nur 25 KB (38 KB bei 480 Pixeln Breite).
#pragma once
#include "model.h"

#define LGFX_USE_V1
#include <LovyanGFX.hpp>

namespace ui {

#ifdef UI_480X320
static const int W = 480;
static const int H = 320;
#else
static const int W = 320;
static const int H = 240;
#endif
static const int STRIP_H = 40;

enum View { VIEW_WEATHER, VIEW_FUEL, VIEW_STOCKS, VIEW_COUNT };

struct FontData {          // Inhalt der Dateien assets/fonts*/*.vlw, passend zur Auflösung
  const uint8_t *small, *text, *title, *number, *big;
};

struct Settings {
  const char* location;
  const char* fuelRadiusKm;
  const StockConfig* stocks;   // STOCK_COUNT Einträge
};

bool begin(const FontData& fonts, const Settings& settings);

// Zeichnet den Ausschnitt [top, top + Höhe von strip) der Ansicht.
// now = 0: Uhrzeit noch unbekannt.
void draw(LGFX_Sprite& strip, int top, View view, const AppData& data, time_t now);

}  // namespace ui
