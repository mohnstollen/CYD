// Kopieren nach src/config.h und anpassen. config.h steht in der .gitignore,
// WLAN-Passwort und API-Key landen also nicht im (öffentlichen) Git-Repo.
#pragma once
#include "model.h"

// --- WLAN (nur 2,4 GHz) ------------------------------------------------------
#define WIFI_SSID     "MeinWLAN"
#define WIFI_PASSWORD "geheim"

// --- Standort: Wetter und Tankstellensuche -----------------------------------
#define LATITUDE      "49.5672"
#define LONGITUDE     "10.8819"
#define LOCATION_NAME "Herzogenaurach"

// --- Spritpreise -------------------------------------------------------------
// Kostenloser Key: https://onboarding.tankerkoenig.de
#define TANKERKOENIG_API_KEY ""
#define FUEL_RADIUS_KM "5"       // höchstens 10, sonst wird die Antwort zu groß

// --- Aktien (genau drei werden angezeigt) ------------------------------------
// Symbol wie bei finance.yahoo.com (Xetra endet auf .DE), ISIN, Anzeigename.
// Die ISIN wird für Tradegate gebraucht, falls Yahoo nicht antwortet.
static const StockConfig STOCKS[STOCK_COUNT] = {
  {"ENR.DE", "DE000ENER6Y0", "Siemens Energy"},
  {"SAP.DE", "DE0007164600", "SAP"},
  {"DTE.DE", "DE0005557508", "Telekom"},
};

// --- Anzeige -----------------------------------------------------------------
#define VIEW_SECONDS     180     // Wechsel der Ansicht, wie beim 2,7"-E-Paper; Antippen blättert sofort
#define BRIGHTNESS       180     // Hintergrundbeleuchtung 0–255
#define DISPLAY_ROTATION 1       // 1 oder 3 (um 180° gedreht)
#define DISPLAY_INVERT   false   // true, falls die Farben negativ erscheinen
