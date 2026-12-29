#include "parse.h"

#include <ArduinoJson.h>
#include <algorithm>
#include <stdlib.h>
#include <string.h>
#include <string>

namespace {

float number(JsonVariantConst v) { return v.is<float>() ? v.as<float>() : NAN; }

// Tradegate liefert manche Zahlen als Text mit Komma ("321,60", "1.234,50").
float numberOrText(JsonVariantConst v) {
  if (!v.is<const char*>()) return number(v);
  std::string s = v.as<const char*>();
  if (s.find(',') != std::string::npos) {
    s.erase(std::remove(s.begin(), s.end(), '.'), s.end());
    std::replace(s.begin(), s.end(), ',', '.');
  }
  s.erase(std::remove(s.begin(), s.end(), ' '), s.end());
  char* end = nullptr;
  float f = strtof(s.c_str(), &end);
  return end != s.c_str() ? f : NAN;
}

// Kopiert Text ohne Leerzeichen am Rand; kürzt nie mitten in einem UTF-8-Zeichen.
void copyText(char* dst, size_t size, const char* src) {
  if (!src) src = "";
  while (*src == ' ') src++;
  size_t n = strlen(src);
  while (n && src[n - 1] == ' ') n--;
  if (n > size - 1) {
    n = size - 1;
    while (n && (uint8_t(src[n]) & 0xC0) == 0x80) n--;
  }
  memcpy(dst, src, n);
  dst[n] = 0;
}

// "HERZOGENAURACH" -> "Herzogenaurach"; gemischte Schreibweise bleibt.
void titleCase(char* s) {
  bool umlaut = false;
  for (const char* p = s; *p; p++) {
    if (*p >= 'a' && *p <= 'z') return;
  }
  bool start = true;
  for (char* p = s; *p; p++) {
    uint8_t c = *p;
    if (umlaut) {               // zweites Byte von Ä Ö Ü (C3 84/96/9C)
      if (!start && (c == 0x84 || c == 0x96 || c == 0x9C)) *p = c + 0x20;
      umlaut = false;
      start = false;
    } else if (c == 0xC3) {
      umlaut = true;
    } else if (c >= 'A' && c <= 'Z') {
      if (!start) *p = c + 32;
      start = false;
    } else {
      start = c < 0x80;
    }
  }
}

int weekdayOf(int y, int m, int d) {   // Sakamoto, 0 = Sonntag
  static const int t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
  if (m < 3) y--;
  return (y + y / 4 - y / 100 + y / 400 + t[m - 1] + d) % 7;
}

}  // namespace

bool parseCurrent(const char* json, size_t len, CurrentWeather& out) {
  JsonDocument doc;
  if (deserializeJson(doc, json, len)) return false;
  JsonObjectConst cur = doc["current"];
  if (!cur["temperature_2m"].is<float>() || !cur["weather_code"].is<float>()) return false;
  CurrentWeather w;
  w.temperature = cur["temperature_2m"];
  w.apparent = number(cur["apparent_temperature"]);
  w.humidity = number(cur["relative_humidity_2m"]);
  w.wind = number(cur["wind_speed_10m"]);
  w.code = int(cur["weather_code"].as<float>());
  w.isDay = (cur["is_day"] | 1) != 0;
  out = w;
  return true;
}

bool parseForecast(const char* json, size_t len, Forecast& out) {
  JsonDocument doc;
  if (deserializeJson(doc, json, len)) return false;
  JsonObjectConst d = doc["daily"];
  JsonArrayConst times = d["time"];
  Forecast f;
  for (size_t i = 1; i < times.size() && f.count < DAY_COUNT; i++) {   // 0 = heute
    int y, m, day;
    const char* t = times[i] | "";
    if (sscanf(t, "%d-%d-%d", &y, &m, &day) != 3 || m < 1 || m > 12) continue;
    if (!d["weather_code"][i].is<float>() || !d["temperature_2m_max"][i].is<float>()) continue;
    DayForecast& o = f.days[f.count++];
    o.weekday = weekdayOf(y, m, day);
    o.day = day;
    o.month = m;
    o.code = int(d["weather_code"][i].as<float>());
    o.tMax = d["temperature_2m_max"][i];
    o.tMin = number(d["temperature_2m_min"][i]);
    o.precipitation = number(d["precipitation_sum"][i]);
  }
  if (!f.count) return false;
  out = f;
  return true;
}

bool parseFuel(const char* json, size_t len, FuelPrices& out) {
  JsonDocument filter;
  filter["ok"] = true;
  JsonObject fs = filter["stations"].add<JsonObject>();
  for (const char* key : {"name", "brand", "street", "houseNumber", "place", "dist", "price", "isOpen"}) {
    fs[key] = true;
  }
  JsonDocument doc;
  if (deserializeJson(doc, json, len, DeserializationOption::Filter(filter))) return false;
  if (!(doc["ok"] | false) || !doc["stations"].is<JsonArrayConst>()) return false;

  // Die drei günstigsten geöffneten einsortieren; bei gleichem Preis die nähere zuerst.
  FuelPrices f;
  for (JsonObjectConst s : doc["stations"].as<JsonArrayConst>()) {
    float price = number(s["price"]);
    if (!(s["isOpen"] | false) || !(price > 0)) continue;
    int milli = int(lroundf(price * 1000));
    float dist = s["dist"] | 0.0f;
    int pos = f.count;
    while (pos > 0 && (milli < f.stations[pos - 1].price ||
                       (milli == f.stations[pos - 1].price && dist < f.stations[pos - 1].distance))) {
      pos--;
    }
    if (pos >= STATION_COUNT) continue;
    if (f.count < STATION_COUNT) f.count++;
    for (int i = f.count - 1; i > pos; i--) f.stations[i] = f.stations[i - 1];

    Station& o = f.stations[pos];
    o = Station();
    o.price = milli;
    o.distance = dist;
    copyText(o.brand, sizeof(o.brand), s["brand"] | "");
    if (!o.brand[0]) copyText(o.brand, sizeof(o.brand), s["name"] | "");
    copyText(o.place, sizeof(o.place), s["place"] | "");
    titleCase(o.place);
    char street[40];
    copyText(street, sizeof(street), s["street"] | "");
    titleCase(street);
    std::string full = street;
    const char* house = s["houseNumber"] | "";
    if (*house) full += std::string(" ") + house;
    copyText(o.street, sizeof(o.street), full.c_str());
  }
  out = f;
  return true;
}

bool parseYahoo(const char* json, size_t len, Quote& out) {
  JsonDocument filter;
  JsonObject r = filter["chart"]["result"][0].to<JsonObject>();
  for (const char* key : {"currency", "regularMarketPrice", "regularMarketTime", "gmtoffset", "chartPreviousClose"}) {
    r["meta"][key] = true;
  }
  r["timestamp"] = true;
  r["indicators"]["quote"][0]["close"] = true;
  JsonDocument doc;
  if (deserializeJson(doc, json, len, DeserializationOption::Filter(filter))) return false;
  JsonObjectConst res = doc["chart"]["result"][0];
  JsonObjectConst meta = res["meta"];
  if (!(number(meta["regularMarketPrice"]) > 0)) return false;

  Quote q;
  q.price = meta["regularMarketPrice"];
  q.time = time_t(meta["regularMarketTime"] | 0LL);
  copyText(q.currency, sizeof(q.currency), meta["currency"] | "");

  // Schlusskurse vor dem aktuellen Handelstag, danach der aktuelle Kurs.
  const long long offset = meta["gmtoffset"] | 0LL;
  const long long today = (q.time + offset) / 86400;
  JsonArrayConst stamps = res["timestamp"];
  JsonArrayConst closes = res["indicators"]["quote"][0]["close"];
  float previous = NAN;
  size_t i = 0;
  for (JsonVariantConst c : closes) {
    if (i >= stamps.size()) break;
    long long day = (stamps[i++].as<long long>() + offset) / 86400;
    if (!c.is<float>() || (q.time && day >= today)) continue;
    previous = c;
    if (q.historyCount == HISTORY_POINTS - 1) {
      memmove(q.history, q.history + 1, (HISTORY_POINTS - 2) * sizeof(float));
      q.historyCount--;
    }
    q.history[q.historyCount++] = previous;
  }
  q.history[q.historyCount++] = q.price;
  if (isnan(previous)) previous = number(meta["chartPreviousClose"]);
  if (previous > 0) q.changePct = (q.price / previous - 1) * 100;
  out = q;
  return true;
}

bool parseTradegate(const char* json, size_t len, Quote& out) {
  JsonDocument doc;
  if (deserializeJson(doc, json, len)) return false;
  float last = numberOrText(doc["last"]);
  float close = numberOrText(doc["close"]);
  if (!(last > 0)) return false;
  Quote q;
  q.price = last;
  strcpy(q.currency, "EUR");
  if (close > 0) q.changePct = (last / close - 1) * 100;
  out = q;
  return true;
}
