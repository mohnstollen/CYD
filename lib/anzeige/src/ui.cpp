#include "ui.h"

#include <algorithm>
#include <stdio.h>
#include <string.h>
#include <string>

#include "icons.h"

namespace ui {
namespace {

const uint32_t BG = 0x0B1220, CARD = 0x182233, LINE = 0x2C3A50;
const uint32_t WHITE = 0xFFFFFF, DIM = 0xA3B1C4, WARN = 0xFFC233, WATER = 0x6CB8FF;
const uint32_t GREEN = 0x3DD68C, RED = 0xFF7B72;
// Das Layout ist in 320x240 gedacht: sx() rechnet waagerechte Maße um, sy()
// senkrechte sowie Icon- und Strichgrößen. Die Schriften wachsen wie sy().
constexpr int sx(int v) { return v * W / 320; }
constexpr int sy(int v) { return v * H / 240; }
const int HEADER = sy(28);
const char* const WEEKDAYS[] = {"So", "Mo", "Di", "Mi", "Do", "Fr", "Sa"};

lgfx::VLWfont fSmall, fText, fTitle, fNumber, fBig;
Settings cfg;

typedef lgfx::textdatum_t Datum;
const Datum LEFT = lgfx::textdatum_t::baseline_left;
const Datum CENTER = lgfx::textdatum_t::baseline_center;
const Datum RIGHT = lgfx::textdatum_t::baseline_right;

// Zeichenfläche in Bildschirmkoordinaten; rechnet auf den Streifen um.
struct Canvas {
  LGFX_Sprite& g;
  int top;

  uint32_t rgb(uint32_t c) { return g.color888(c >> 16, c >> 8, c); }
  void rect(int x, int y, int w, int h, uint32_t c) { g.fillRect(x, y - top, w, h, rgb(c)); }
  void card(int x, int y, int w, int h, uint32_t fill, uint32_t border) {
    g.fillSmoothRoundRect(x, y - top, w, h, 6, rgb(border));
    g.fillSmoothRoundRect(x + 2, y + 2 - top, w - 4, h - 4, 4, rgb(fill));
  }
  void icon(int code, int x, int y, int size, bool day) {
    if (y + size + 4 < top || y - 4 > top + g.height()) return;
    drawWeatherIcon(g, code, x, y - top, size, day, BG);
  }
  int width(const std::string& s, const lgfx::VLWfont& f) {
    g.setFont(&f);
    return g.textWidth(s.c_str());
  }
  // y = Grundlinie
  void text(int x, int y, const std::string& s, const lgfx::VLWfont& f, uint32_t color, Datum datum = LEFT) {
    if (y + sy(24) < top || y - sy(80) > top + g.height()) return;
    g.setFont(&f);
    g.setTextDatum(datum);
    g.setTextColor(rgb(color));
    g.drawString(s.c_str(), x, y - top);
  }
};

void popChar(std::string& s) {   // letztes UTF-8-Zeichen entfernen
  while (!s.empty() && (uint8_t(s.back()) & 0xC0) == 0x80) s.pop_back();
  if (!s.empty()) s.pop_back();
}

std::string fit(Canvas& c, std::string s, const lgfx::VLWfont& f, int width) {
  if (c.width(s, f) <= width) return s;
  while (!s.empty() && c.width(s + "…", f) > width) popChar(s);
  while (!s.empty() && s.back() == ' ') s.pop_back();
  return s + "…";
}

// Bricht nach Wörtern in höchstens maxLines Zeilen um; was nicht passt, wird gekürzt.
// Mit split wird ein zu breites "Automatentankstelle" an der Wortfuge getrennt.
int wrap(Canvas& c, std::string rest, const lgfx::VLWfont& f, int width, std::string* out, int maxLines, bool split) {
  int n = 0;
  while (!rest.empty()) {
    if (c.width(rest, f) <= width || n == maxLines - 1) {
      if (split && c.width(rest, f) > width) return maxLines + 1;
      out[n++] = fit(c, rest, f, width);
      break;
    }
    size_t cut = std::string::npos;
    for (size_t p = rest.find(' '); p != std::string::npos; p = rest.find(' ', p + 1)) {
      if (c.width(rest.substr(0, p), f) > width) break;
      cut = p;
    }
    if (cut == std::string::npos) {           // erstes Wort allein ist zu breit
      cut = rest.find(' ');
      const size_t joint = rest.substr(0, cut).find("tankstelle");
      if (split && joint != std::string::npos && joint > 0) {
        out[n++] = fit(c, rest.substr(0, joint) + "-", f, width);
        rest = rest.substr(joint);
        continue;
      }
    }
    out[n++] = fit(c, rest.substr(0, cut), f, width);
    rest = cut == std::string::npos ? "" : rest.substr(cut + 1);
  }
  return n;
}

int wrap(Canvas& c, const std::string& s, const lgfx::VLWfont& f, int width, std::string* out, int maxLines) {
  int n = wrap(c, s, f, width, out, maxLines, true);
  return n <= maxLines ? n : wrap(c, s, f, width, out, maxLines, false);
}

std::string shortStreet(std::string s) {   // "Erlanger Straße 41" -> "Erlanger Str. 41"
  for (const char* word : {"straße", "Straße", "strasse", "Strasse"}) {
    size_t p = s.find(word);
    if (p != std::string::npos) return s.replace(p + 3, strlen(word) - 3, ".");
  }
  return s;
}

std::string format(const char* fmt, double v) {
  char buf[32];
  snprintf(buf, sizeof(buf), fmt, v);
  return buf;
}

std::string temp(float v) {
  if (isnan(v)) return "–";
  long t = lroundf(v);
  return (t < 0 ? "−" : "") + std::to_string(labs(t)) + "°";
}

std::string deNumber(float v, int decimals) {   // 1234.5 -> 1.234,50
  char buf[32];
  snprintf(buf, sizeof(buf), "%.*f", decimals, fabs(v));
  std::string s = buf;
  size_t dot = s.find('.');
  if (dot != std::string::npos) s[dot] = ',';
  else dot = s.size();
  for (int p = int(dot) - 3; p > 0; p -= 3) s.insert(p, ".");
  return s;
}

std::string clockText(time_t t) {
  struct tm tm;
  localtime_r(&t, &tm);
  char buf[8];
  strftime(buf, sizeof(buf), "%H:%M", &tm);
  return buf;
}

std::string whenText(time_t t, time_t now) {   // "11:42" oder "Fr 17:35"
  struct tm a, b;
  localtime_r(&t, &a);
  localtime_r(&now, &b);
  std::string s = clockText(t);
  if (a.tm_yday != b.tm_yday || a.tm_year != b.tm_year) s = std::string(WEEKDAYS[a.tm_wday]) + " " + s;
  return s;
}

void header(Canvas& c, const std::string& title, View view, bool stale, time_t now) {
  c.rect(0, 0, W, HEADER, CARD);
  c.text(sx(8), sy(20), title, fText, WHITE);
  std::string t = now ? clockText(now) : "--:--";
  c.text(W - sx(8), sy(20), t, fText, WHITE, RIGHT);
  int x = W - sx(8) - c.width(t, fText) - sx(14);
  if (stale) {
    c.text(x, sy(20), "!", fTitle, WARN, RIGHT);
    x -= sx(16);
  }
  for (int i = VIEW_COUNT - 1; i >= 0; i--) {
    c.g.fillSmoothCircle(x - sy(3), sy(14) - c.top, sy(3), c.rgb(i == view ? WHITE : 0x4A5A72));
    x -= sx(12);
  }
}

void message(Canvas& c, int y, const std::string& line1, const std::string& line2 = "") {
  c.text(W / 2, y, line1, fText, WHITE, CENTER);
  if (!line2.empty()) c.text(W / 2, y + sy(24), line2, fSmall, DIM, CENTER);
}

template <typename T>
void noData(Canvas& c, int y, const Source<T>& s, bool wifi, const char* what) {
  if (!wifi) message(c, y, "Verbinde mit WLAN …", "Klappt es nicht: Zugangsdaten in config.h prüfen");
  else if (s.failed) message(c, y, std::string(what) + ": keine Daten", "Neuer Versuch folgt automatisch");
  else message(c, y, std::string("Lade ") + what + " …");
}

void drawWeather(Canvas& c, const AppData& d, time_t now) {
  bool stale = !d.wifi || d.weather.failed || d.forecast.failed;
  header(c, cfg.location, VIEW_WEATHER, stale, now);

  if (!d.wifi && !d.weather.available && !d.forecast.available) {
    noData(c, sy(120), d.weather, d.wifi, "Wetter");
    return;
  }

  if (d.weather.available) {
    const CurrentWeather& w = d.weather.value;
    c.icon(w.code, sx(8), sy(36), sy(86), w.isDay);
    c.text(sx(102), sy(84), temp(w.temperature), fBig, WHITE);
    int y = sy(53);
    if (!isnan(w.apparent)) { c.text(W - sx(8), y, "gefühlt " + temp(w.apparent), fSmall, DIM, RIGHT); y += sy(19); }
    if (!isnan(w.wind)) { c.text(W - sx(8), y, format("Wind %.0f km/h", w.wind), fSmall, DIM, RIGHT); y += sy(19); }
    if (!isnan(w.humidity)) c.text(W - sx(8), y, format("%.0f %% Feuchte", w.humidity), fSmall, DIM, RIGHT);
    c.text(sx(102), sy(118), fit(c, describeWeather(w.code), fTitle, W - sx(110)), fTitle, WHITE);
  } else {
    noData(c, sy(78), d.weather, d.wifi, "Wetter");
  }

  c.rect(sx(8), sy(134), W - sx(16), 1, LINE);
  if (!d.forecast.available) {
    noData(c, sy(185), d.forecast, d.wifi, "Vorhersage");
    return;
  }
  const Forecast& f = d.forecast.value;
  const int col = W / DAY_COUNT;
  for (int i = 0; i < f.count; i++) {
    const DayForecast& day = f.days[i];
    const int x = i * col, cx = x + col / 2;
    if (i) c.rect(x, sy(142), 1, sy(92), LINE);
    char label[16];
    snprintf(label, sizeof(label), "%s %d.%d.", WEEKDAYS[day.weekday], day.day, day.month);
    c.text(cx, sy(154), label, fText, WHITE, CENTER);
    c.icon(dayCode(day.code, day.precipitation), x + sx(6), sy(162), sy(48), true);
    c.text(x + sx(60), sy(183), temp(day.tMax), fTitle, WHITE);
    c.text(x + sx(60), sy(205), temp(day.tMin), fText, DIM);
    bool dry = !(day.precipitation >= 0.1f);
    c.text(cx, sy(230), dry ? "trocken" : deNumber(day.precipitation, 1) + " mm", fSmall, dry ? DIM : WATER, CENTER);
  }
}

void drawFuel(Canvas& c, const AppData& d, time_t now) {
  header(c, "Super E10", VIEW_FUEL, d.fuelConfigured && (!d.wifi || d.fuel.failed), now);
  if (!d.fuelConfigured) {
    message(c, sy(120), "Kein Tankerkönig-Key", "Bitte in config.h eintragen");
    return;
  }
  if (!d.fuel.available) {
    noData(c, sy(120), d.fuel, d.wifi, "Spritpreise");
    return;
  }
  const FuelPrices& f = d.fuel.value;
  if (!f.count) message(c, sy(120), "Keine Tankstelle geöffnet", std::string("im Umkreis von ") + cfg.fuelRadiusKm + " km");

  const int cardW = sx(102), gap = sx(4), y0 = sy(36), cardH = sy(176);
  for (int i = 0; i < f.count; i++) {
    const Station& s = f.stations[i];
    const int x = sx(3) + i * (cardW + gap), cx = x + cardW / 2, inner = cardW - sx(8);
    c.card(x, y0, cardW, cardH, CARD, s.price == f.stations[0].price ? GREEN : LINE);

    // Preis im Tankstellenformat: 1,85 und hochgestellte 9
    char main[16], tenth[2] = {char('0' + s.price % 10), 0};
    snprintf(main, sizeof(main), "%d,%02d", s.price / 1000, s.price / 10 % 100);
    int w1 = c.width(main, fNumber), w2 = c.width(tenth, fTitle);
    int px = cx - (w1 + 2 + w2) / 2;
    c.text(px, y0 + sy(38), main, fNumber, WHITE);
    c.text(px + w1 + 2, y0 + sy(30), tenth, fTitle, WHITE);
    c.rect(x + sx(10), y0 + sy(50), cardW - sx(20), 1, LINE);

    std::string lines[3];
    int n = wrap(c, s.brand, fText, inner, lines, W > 320 ? 3 : 2);
    const int first = n == 1 ? 82 : n == 2 ? 72 : 68, step = n == 3 ? 16 : 20;
    for (int k = 0; k < n; k++) c.text(cx, y0 + sy(first + k * step), lines[k], fText, WHITE, CENTER);
    n = wrap(c, shortStreet(s.street), fSmall, inner, lines, 2);
    for (int k = 0; k < n; k++) c.text(cx, y0 + sy((n == 1 ? 120 : 113) + k * 17), lines[k], fSmall, DIM, CENTER);
    c.text(cx, y0 + sy(n == 1 ? 139 : 147), fit(c, s.place, fSmall, inner), fSmall, DIM, CENTER);
    c.text(cx, y0 + sy(167), deNumber(s.distance, 1) + " km", fSmall, WATER, CENTER);
  }
  if (d.fuel.updated) c.text(sx(8), sy(232), "Stand " + whenText(d.fuel.updated, now), fSmall, DIM);
  c.text(W - sx(8), sy(232), "Tankerkönig · MTS-K · CC BY 4.0", fSmall, DIM, RIGHT);
}

void sparkline(Canvas& c, const Quote& q, int x, int y, int w, int h, uint32_t color) {
  float lo = q.history[0], hi = lo;
  for (int i = 1; i < q.historyCount; i++) {
    lo = std::min(lo, q.history[i]);
    hi = std::max(hi, q.history[i]);
  }
  float span = hi > lo ? hi - lo : 1;
  int px = 0, py = 0;
  for (int i = 0; i < q.historyCount; i++) {
    int nx = x + i * w / (q.historyCount - 1);
    int ny = y + h - int(lroundf((q.history[i] - lo) / span * h));
    if (i) c.g.drawWideLine(px, py - c.top, nx, ny - c.top, 1, c.rgb(color));
    px = nx;
    py = ny;
  }
  c.g.fillSmoothCircle(px, py - c.top, sy(3), c.rgb(color));
}

void drawStocks(Canvas& c, const AppData& d, time_t now) {
  bool stale = !d.wifi, any = false;
  for (const auto& s : d.stocks) {
    stale |= s.failed;
    any |= s.available;
  }
  header(c, "Aktien", VIEW_STOCKS, stale, now);
  if (!any) {
    noData(c, sy(120), d.stocks[STOCK_COUNT - 1], d.wifi, "Kurse");
    return;
  }
  const int rowH = (H - HEADER) / STOCK_COUNT;
  for (int i = 0; i < STOCK_COUNT; i++) {
    const int y = HEADER + i * rowH;
    if (i) c.rect(sx(8), y, W - sx(16), 1, LINE);
    const Source<Quote>& s = d.stocks[i];
    if (!s.available) {
      c.text(sx(8), y + sy(31), fit(c, cfg.stocks[i].name, fTitle, sx(190)), fTitle, WHITE);
      c.text(W - sx(8), y + sy(31), s.failed ? "nicht verfügbar" : "wird geladen …", fSmall, DIM, RIGHT);
      continue;
    }
    const Quote& q = s.value;
    std::string cur = q.currency;
    std::string price = deNumber(q.price, q.price >= 10000 ? 0 : 2);
    if (cur == "EUR") price += " €";
    else if (cur == "USD") price += " $";
    c.text(W - sx(8), y + sy(34), price, fNumber, WHITE, RIGHT);
    c.text(sx(8), y + sy(31), fit(c, cfg.stocks[i].name, fTitle, W - sx(26) - c.width(price, fNumber)), fTitle, WHITE);
    c.text(sx(8), y + sy(56), q.time ? "Stand " + whenText(q.time, now) : std::string("Tradegate"), fSmall, DIM);

    uint32_t color = DIM;
    if (!isnan(q.changePct)) {
      const int dir = q.changePct >= 0.005f ? 1 : q.changePct <= -0.005f ? -1 : 0;
      color = dir > 0 ? GREEN : dir < 0 ? RED : DIM;
      std::string pct = (dir > 0 ? "+" : dir < 0 ? "−" : "") + deNumber(q.changePct, 2) + " %";
      c.text(W - sx(8), y + sy(57), pct, fText, color, RIGHT);
      int ax = W - sx(8) - c.width(pct, fText) - sy(18), ay = y + sy(46) - c.top;
      if (dir > 0) c.g.fillTriangle(ax, ay + sy(10), ax + sy(12), ay + sy(10), ax + sy(6), ay, c.rgb(color));
      if (dir < 0) c.g.fillTriangle(ax, ay, ax + sy(12), ay, ax + sy(6), ay + sy(10), c.rgb(color));
    }
    if (q.historyCount >= 2) sparkline(c, q, sx(122), y + sy(45), sx(82), sy(14), color);
  }
}

bool load(lgfx::VLWfont& font, const uint8_t* data) {
  if (!font.loadFont(new lgfx::PointerWrapper(data))) return false;   // lebt so lange wie das Programm
  font.spaceWidth = std::max(3, font.yAdvance / 6);   // LovyanGFX rät hier zu breit
  return true;
}

}  // namespace

bool begin(const FontData& f, const Settings& settings) {
  cfg = settings;
  return load(fSmall, f.small) && load(fText, f.text) && load(fTitle, f.title) &&
         load(fNumber, f.number) && load(fBig, f.big);
}

void draw(LGFX_Sprite& strip, int top, View view, const AppData& data, time_t now) {
  Canvas c{strip, top};
  strip.fillScreen(c.rgb(BG));
  if (view == VIEW_FUEL) drawFuel(c, data, now);
  else if (view == VIEW_STOCKS) drawStocks(c, data, now);
  else drawWeather(c, data, now);
}

}  // namespace ui
