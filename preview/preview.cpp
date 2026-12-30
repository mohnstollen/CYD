// Rendert die Ansichten auf dem PC mit demselben Zeichencode wie auf dem CYD.
//   pio run -e preview -t exec               Beispielbilder nach docs/ (CYD)
//   pio run -e preview_jc3248 -t exec        dasselbe in 480x320 nach docs/jc3248/
//   .pio/build/preview/program <Ordner>      zusätzlich Sonderfälle in <Ordner>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "icons.h"
#include "parse.h"
#include "ui.h"

#ifdef UI_480X320
#define FONT_DIR "assets/fonts480/"
#define DOCS "docs/jc3248/"
#else
#define FONT_DIR "assets/fonts/"
#define DOCS "docs/"
#endif

static std::string readFile(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  if (!f) {
    fprintf(stderr, "%s nicht gefunden (im Projektordner starten)\n", path.c_str());
    exit(1);
  }
  return std::string(std::istreambuf_iterator<char>(f), {});
}

static const uint8_t* font(const char* name) {
  auto* s = new std::string(readFile(std::string(FONT_DIR) + name + ".vlw"));
  return reinterpret_cast<const uint8_t*>(s->data());
}

template <typename T>
static void load(Source<T>& s, bool (*parse)(const char*, size_t, T&), const char* file, time_t now) {
  std::string json = readFile(std::string("test/fixtures/") + file);
  s.available = parse(json.data(), json.size(), s.value);
  s.updated = now;
}

static void writePng(LGFX_Sprite& img, const std::string& path) {
  size_t len = 0;
  void* png = img.createPng(&len, 0, 0, ui::W, ui::H);
  std::ofstream(path, std::ios::binary).write(static_cast<char*>(png), len);
  free(png);
  printf("%s\n", path.c_str());
}

static void render(const std::string& path, ui::View view, const AppData& d, time_t now) {
  LGFX_Sprite image, strip;
  image.setColorDepth(16);
  image.createSprite(ui::W, ui::H);
  strip.setColorDepth(16);
  strip.createSprite(ui::W, ui::STRIP_H);
  for (int y = 0; y < ui::H; y += ui::STRIP_H) {
    ui::draw(strip, y, view, d, now);
    strip.pushSprite(&image, 0, y);
  }
  writePng(image, path);
}

int main(int argc, char** argv) {
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
  tzset();
  static const StockConfig stocks[STOCK_COUNT] = {
      {"", "", "Siemens Energy"}, {"", "", "Apple"}, {"", "", "Telekom"}};
  if (!ui::begin({font("klein"), font("text"), font("titel"), font("zahl"), font("gross")},
                 {"Herzogenaurach", "5", stocks})) {
    return 1;
  }

  const time_t now = 1798540920;   // 29.12.2026 11:42
  AppData d;
  d.wifi = true;
  load(d.weather, parseCurrent, "current.json", now);
  load(d.forecast, parseForecast, "forecast.json", now);
  load(d.fuel, parseFuel, "fuel.json", now - 120);
  load(d.stocks[0], parseYahoo, "yahoo.json", now);
  load(d.stocks[1], parseTradegate, "tradegate.json", now);
  d.stocks[2] = d.stocks[0];       // erfundener Kurs mit fallendem Verlauf
  Quote& q = d.stocks[2].value;
  for (int i = 0; i < q.historyCount; i++) q.history[i] = 31.4f - i * 0.12f + (i % 3) * 0.2f;
  q.price = q.history[q.historyCount - 1];
  q.changePct = -0.42f;
  q.time = now - 4 * 86400;

  render(DOCS "1-wetter.png", ui::VIEW_WEATHER, d, now);
  render(DOCS "2-sprit.png", ui::VIEW_FUEL, d, now);
  render(DOCS "3-aktien.png", ui::VIEW_STOCKS, d, now);
  if (argc < 2) return 0;

  const std::string dir = std::string(argv[1]) + "/";
  AppData x = d;
  x.weather.value = CurrentWeather{-12.4f, -18.6f, 100, 104, 86, false};
  for (auto& day : x.forecast.value.days) { day.tMax = -10.2f; day.tMin = -14.8f; day.precipitation = 123.4f; day.code = 95; }
  x.weather.failed = true;
  snprintf(x.fuel.value.stations[0].brand, 40, "Freie Tankstelle Müller-Lüdenscheidt");
  snprintf(x.fuel.value.stations[1].brand, 40, "Raiffeisenwarengenossenschaft");
  snprintf(x.fuel.value.stations[1].street, 48, "Herzogenauracher Damm 112a");
  x.fuel.failed = true;
  x.stocks[0].value.price = 12345.67f;
  x.stocks[1].value.price = 1234.56f;
  x.stocks[1].value.changePct = 0;
  x.stocks[2] = Source<Quote>();
  x.stocks[2].failed = true;
  render(dir + "x-wetter.png", ui::VIEW_WEATHER, x, now);
  render(dir + "x-sprit.png", ui::VIEW_FUEL, x, now);
  render(dir + "x-aktien.png", ui::VIEW_STOCKS, x, now);

  AppData e;                       // Start ohne WLAN, ohne Daten, ohne Key
  render(dir + "e-wlan.png", ui::VIEW_WEATHER, e, 0);
  e.fuelConfigured = false;
  render(dir + "e-key.png", ui::VIEW_FUEL, e, now);
  e.wifi = true;
  render(dir + "e-laden.png", ui::VIEW_STOCKS, e, now);

  LGFX_Sprite sheet;               // alle Icons bei Tag und Nacht
  sheet.setColorDepth(16);
  sheet.createSprite(ui::W, ui::H);
  sheet.fillScreen(sheet.color888(0x0B, 0x12, 0x20));
  const int codes[] = {0, 2, 3, 45, 53, 63, 81, 73, 95, 0, 2, 81};
  for (int i = 0; i < 12; i++) drawWeatherIcon(sheet, codes[i], 4 + i % 4 * 79, 4 + i / 4 * 79, 70, i < 9, 0x0B1220);
  writePng(sheet, dir + "icons.png");
  return 0;
}
