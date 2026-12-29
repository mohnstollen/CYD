// Daten, die zwischen Abruf (net.cpp) und Anzeige (ui.cpp) ausgetauscht werden.
#pragma once
#include <math.h>
#include <stdint.h>
#include <time.h>

static const int DAY_COUNT = 3;
static const int STATION_COUNT = 3;
static const int STOCK_COUNT = 3;
static const int HISTORY_POINTS = 10;

struct StockConfig {
  const char* symbol;   // Yahoo-Symbol
  const char* isin;     // für Tradegate, darf leer sein
  const char* name;
};

struct CurrentWeather {
  float temperature = NAN;
  float apparent = NAN;
  float humidity = NAN;
  float wind = NAN;
  int code = 3;         // WMO-Wettercode
  bool isDay = true;
};

struct DayForecast {
  int weekday = 0;      // 0 = Sonntag wie in struct tm
  int day = 1, month = 1;
  int code = 3;
  float tMax = NAN, tMin = NAN;
  float precipitation = NAN;
};

struct Forecast {
  int count = 0;
  DayForecast days[DAY_COUNT];
};

struct Station {
  char brand[40] = "";
  char street[48] = "";
  char place[40] = "";
  float distance = 0;
  int price = 0;        // Zehntelcent, z. B. 1859
};

struct FuelPrices {
  int count = 0;        // 0 = keine geöffnete Tankstelle im Umkreis
  Station stations[STATION_COUNT];
};

struct Quote {
  char currency[4] = "";
  float price = NAN;
  float changePct = NAN;            // gegenüber dem Schlusskurs des Vortags
  int historyCount = 0;             // 0 = kein Verlauf (Tradegate)
  float history[HISTORY_POINTS] = {};
  time_t time = 0;                  // 0 = unbekannt
};

// Letzter erfolgreicher Wert; schlägt ein Abruf fehl, bleibt er stehen und
// "failed" wird gesetzt (Ausrufezeichen in der Kopfzeile).
template <typename T>
struct Source {
  T value;
  bool available = false;
  bool failed = false;
  time_t updated = 0;
};

struct AppData {
  Source<CurrentWeather> weather;
  Source<Forecast> forecast;
  Source<FuelPrices> fuel;
  Source<Quote> stocks[STOCK_COUNT];
  bool wifi = false;
  bool fuelConfigured = true;
};
