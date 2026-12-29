// Antworten der Datenquellen auswerten. Ohne Arduino-Abhängigkeit, damit die
// Tests auf dem PC laufen. Alle Funktionen liefern false bei unbrauchbaren
// Daten und lassen "out" dann unverändert.
#pragma once
#include <stddef.h>
#include "model.h"

bool parseCurrent(const char* json, size_t len, CurrentWeather& out);
bool parseForecast(const char* json, size_t len, Forecast& out);
bool parseFuel(const char* json, size_t len, FuelPrices& out);
bool parseYahoo(const char* json, size_t len, Quote& out);
bool parseTradegate(const char* json, size_t len, Quote& out);
