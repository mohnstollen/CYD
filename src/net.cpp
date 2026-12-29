#include "net.h"

#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

#include "config.h"   // fehlt? config.example.h nach config.h kopieren und anpassen
#include "parse.h"

extern const uint8_t rootCerts[] asm("_binary_assets_certs_roots_bin_start");

namespace {

const char* const USER_AGENT = "Mozilla/5.0 (ESP32; CYD)";
const uint32_t MINUTE = 60000;

AppData state;
uint32_t stateVersion = 1;
SemaphoreHandle_t lock;

// Ändert den gemeinsamen Stand; f bekommt AppData&.
template <typename F>
void update(F f) {
  xSemaphoreTake(lock, portMAX_DELAY);
  f(state);
  stateVersion++;
  xSemaphoreGive(lock);
}

bool httpGet(const char* what, const String& url, String& body) {
  WiFiClientSecure client;
  client.setCACertBundle(rootCerts);
  HTTPClient http;
  http.setConnectTimeout(10000);
  http.setTimeout(15000);
  http.setReuse(false);
  http.setUserAgent(USER_AGENT);
  if (!http.begin(client, url)) return false;
  int code = http.GET();
  if (code == HTTP_CODE_OK) body = http.getString();
  // Die URL nicht ausgeben: Sie enthält bei Tankerkönig den API-Key.
  Serial.printf("%s: HTTP %d %s, %u Bytes, freier Heap %u (min. %u)\n", what, code,
                code < 0 ? HTTPClient::errorToString(code).c_str() : "", body.length(),
                ESP.getFreeHeap(), ESP.getMinFreeHeap());
  http.end();
  return code == HTTP_CODE_OK && body.length();
}

template <typename T>
bool fetch(const char* what, const String& url, bool (*parse)(const char*, size_t, T&), T& out) {
  String body;
  if (!httpGet(what, url, body)) return false;
  if (parse(body.c_str(), body.length(), out)) return true;
  Serial.printf("%s: Antwort nicht auswertbar\n", what);
  return false;
}

template <typename T>
void store(Source<T>& s, bool ok, const T& value) {
  s.failed = !ok;
  if (!ok) return;      // alter Wert bleibt stehen
  s.value = value;
  s.available = true;
  s.updated = time(nullptr) > 1700000000 ? time(nullptr) : 0;
}

// --- Quellen --------------------------------------------------------------------

const char* const OPEN_METEO =
    "https://api.open-meteo.com/v1/dwd-icon?latitude=" LATITUDE "&longitude=" LONGITUDE
    "&timezone=Europe%2FBerlin";

bool fetchWeather() {
  // Aktuelles Wetter aus ICON-D2 (nativ, 2,2 km). Außerhalb Mitteleuropas oder
  // bei einer Störung des Modells: ICON seamless.
  const String url = String(OPEN_METEO) +
      "&current=temperature_2m,apparent_temperature,relative_humidity_2m,weather_code,is_day,wind_speed_10m"
      "&models=";
  CurrentWeather w;
  bool ok = fetch("Wetter", url + "dwd_icon_d2_native", parseCurrent, w) ||
            fetch("Wetter (seamless)", url + "icon_seamless", parseCurrent, w);
  update([&](AppData& d) { store(d.weather, ok, w); });
  return ok;
}

bool fetchForecast() {
  // ICON-D2 reicht nur 48 Stunden weit; seamless ergänzt mit ICON-EU.
  Forecast f;
  bool ok = fetch("Vorhersage", String(OPEN_METEO) +
      "&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_sum"
      "&models=icon_seamless&forecast_days=4", parseForecast, f);
  update([&](AppData& d) { store(d.forecast, ok, f); });
  return ok;
}

bool fetchFuel() {
  FuelPrices f;
  bool ok = fetch("Tankerkönig", "https://creativecommons.tankerkoenig.de/json/list.php"
      "?lat=" LATITUDE "&lng=" LONGITUDE "&rad=" FUEL_RADIUS_KM
      "&sort=price&type=e10&apikey=" TANKERKOENIG_API_KEY, parseFuel, f);
  update([&](AppData& d) { store(d.fuel, ok, f); });
  return ok;
}

String urlEncode(const char* s) {
  String out;
  char buf[4];
  for (; *s; s++) {
    if (isalnum(*s) || strchr("-._", *s)) out += *s;
    else { snprintf(buf, sizeof(buf), "%%%02X", uint8_t(*s)); out += buf; }
  }
  return out;
}

bool fetchStocks() {
  bool allOk = true;
  for (int i = 0; i < STOCK_COUNT; i++) {
    if (i) delay(1500);   // Yahoo drosselt schnelle Abfragefolgen
    const StockConfig& s = STOCKS[i];
    Quote q;
    bool ok = fetch("Yahoo", "https://query1.finance.yahoo.com/v8/finance/chart/" + urlEncode(s.symbol) +
                    "?range=1mo&interval=1d", parseYahoo, q);
    // Yahoo sperrt manche Clients (HTTP 429). Tradegate kennt keinen Verlauf,
    // liefert aber Kurs und Veränderung.
    if (!ok && *s.isin) {
      ok = fetch("Tradegate", "https://www.tradegatebsx.com/refresh.php?isin=" + urlEncode(s.isin),
                 parseTradegate, q);
    }
    update([&](AppData& d) { store(d.stocks[i], ok, q); });
    allOk &= ok;
  }
  return allOk;
}

// --- Zeitplan --------------------------------------------------------------------

struct Job {
  bool (*run)();
  uint32_t interval;     // nach Erfolg
  uint32_t retry;        // nach dem ersten Fehler, verdoppelt sich bis 15 Minuten
  uint32_t due = 0;
  uint8_t failures = 0;

  Job(bool (*r)(), uint32_t i, uint32_t e) : run(r), interval(i), retry(e) {}

  void poll() {
    if (int32_t(millis() - due) < 0) return;
    bool ok = run();
    failures = ok ? 0 : min(failures + 1, 5);
    due = millis() + (ok ? interval : min(retry << (failures - 1), 15 * MINUTE));
  }
};

void task(void*) {
  Job weather(fetchWeather, 10 * MINUTE, MINUTE);
  Job forecast(fetchForecast, 60 * MINUTE, MINUTE);
  Job fuel(fetchFuel, 5 * MINUTE, 5 * MINUTE);   // Tankerkönig: höchstens alle 5 Minuten
  Job stocks(fetchStocks, 10 * MINUTE, 2 * MINUTE);

  bool connected = false;
  uint32_t lostAt = millis();
  for (;;) {
    bool now = WiFi.status() == WL_CONNECTED;
    if (now != connected) {
      connected = now;
      lostAt = millis();
      if (now) Serial.printf("WLAN verbunden, IP %s\n", WiFi.localIP().toString().c_str());
      else Serial.println("WLAN getrennt");
      update([&](AppData& d) { d.wifi = now; });
    }
    if (connected) {
      weather.poll();
      forecast.poll();
      if (*TANKERKOENIG_API_KEY) fuel.poll();
      stocks.poll();
    } else if (millis() - lostAt > MINUTE) {   // automatisches Neuverbinden hängt manchmal
      Serial.println("WLAN: neuer Verbindungsversuch");
      WiFi.disconnect();
      WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
      lostAt = millis();
    }
    delay(500);
  }
}

}  // namespace

void netBegin() {
  lock = xSemaphoreCreateMutex();
  state.fuelConfigured = *TANKERKOENIG_API_KEY != 0;
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setHostname("cyd-anzeige");
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "de.pool.ntp.org", "pool.ntp.org");
  // TLS braucht viel Stack
  if (xTaskCreatePinnedToCore(task, "net", 12288, nullptr, 1, nullptr, 0) != pdPASS) {
    Serial.println("Netz-Task konnte nicht gestartet werden");
  }
}

bool netSnapshot(AppData& out, uint32_t& version) {
  xSemaphoreTake(lock, portMAX_DELAY);
  bool changed = version != stateVersion;
  if (changed) {
    out = state;
    version = stateVersion;
  }
  xSemaphoreGive(lock);
  return changed;
}
