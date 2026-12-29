// Zeichnet die drei Ansichten (320x240, quer).
//
// Der CYD hat kein PSRAM; ein ganzes Bild in 16 Bit (150 KB) passt nicht in den
// Speicher. Deshalb wird in Streifen gerendert: Der Aufrufer gibt einen Sprite
// mit STRIP_H Zeilen und die y-Position des Streifens an. Das flackert nicht
// und braucht nur 25 KB.
#pragma once
#include "model.h"

#define LGFX_USE_V1
#include <LovyanGFX.hpp>

namespace ui {

static const int W = 320;
static const int H = 240;
static const int STRIP_H = 40;

enum View { VIEW_WEATHER, VIEW_FUEL, VIEW_STOCKS, VIEW_COUNT };

struct FontData {          // Inhalt der Dateien assets/fonts/*.vlw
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
