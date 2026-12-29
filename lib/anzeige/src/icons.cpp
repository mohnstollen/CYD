#include "icons.h"

#include <algorithm>

namespace {

enum Kind { CLEAR, PARTLY, CLOUDY, FOG, DRIZZLE, RAIN, SHOWERS, SNOW, THUNDER };

const uint32_t SUN = 0xFFC233, MOON = 0xE8E3C8, CLOUD = 0xC4CFDC;
const uint32_t WATER = 0x4DA8FF, FLAKE = 0xFFFFFF, BOLT = 0xFFC233, MIST = 0x93A1B3;

Kind kindOf(int code) {
  if (code == 0) return CLEAR;
  if (code <= 2) return PARTLY;
  if (code == 45 || code == 48) return FOG;
  if (code >= 51 && code <= 57) return DRIZZLE;
  if (code >= 61 && code <= 67) return RAIN;
  if ((code >= 71 && code <= 77) || code == 85 || code == 86) return SNOW;
  if (code >= 80 && code <= 82) return SHOWERS;
  if (code >= 95) return THUNDER;
  return CLOUDY;
}

uint32_t rgb(LGFX_Sprite& g, uint32_t c) { return g.color888(uint8_t(c >> 16), uint8_t(c >> 8), uint8_t(c)); }

void disc(LGFX_Sprite& g, float cx, float cy, float r, uint32_t color) {
  g.fillSmoothCircle(lroundf(cx), lroundf(cy), std::max<int>(1, lroundf(r)), rgb(g, color));
}

void stroke(LGFX_Sprite& g, float x0, float y0, float x1, float y1, float width, uint32_t color) {
  g.drawWideLine(lroundf(x0), lroundf(y0), lroundf(x1), lroundf(y1), std::max(1.0f, width / 2),
                 rgb(g, color));
}

void sun(LGFX_Sprite& g, float cx, float cy, float r, float lw) {
  disc(g, cx, cy, r, SUN);
  for (int i = 0; i < 8; i++) {
    float a = i * float(M_PI) / 4, c = cosf(a), s = sinf(a);
    stroke(g, cx + c * r * 1.45f, cy + s * r * 1.45f, cx + c * r * 1.9f, cy + s * r * 1.9f, lw, SUN);
  }
}

void moon(LGFX_Sprite& g, float cx, float cy, float r, uint32_t background) {
  disc(g, cx, cy, r, MOON);
  disc(g, cx + r * 0.55f, cy - r * 0.28f, r * 0.95f, background);
}

// Wolke im Rechteck (x, y, w, h); der Rand in Hintergrundfarbe hebt sie von der Sonne ab.
void cloud(LGFX_Sprite& g, float x, float y, float w, float h, float gap, uint32_t background) {
  for (int pass = 0; pass < 2; pass++) {
    float o = pass ? 0 : gap;
    uint32_t color = pass ? CLOUD : background;
    float base = y + h * 0.98f, r1 = h * 0.29f, r2 = h * 0.42f, r3 = h * 0.33f;
    disc(g, x + w * 0.04f + r1, base - r1, r1 + o, color);
    disc(g, x + w * 0.48f, y + h * 0.04f + r2, r2 + o, color);
    disc(g, x + w * 0.96f - r3, base - r3, r3 + o, color);
    int left = lroundf(x + w * 0.04f + r1), right = lroundf(x + w * 0.96f - r3);
    int top = lroundf(y + h * 0.5f), bottom = lroundf(base + o);
    g.fillRect(left, top, right - left, bottom - top + 1, rgb(g, color));
  }
}

}  // namespace

const char* describeWeather(int code) {
  switch (code) {
    case 0: return "Klar";
    case 1: return "Überwiegend klar";
    case 2: return "Teils bewölkt";
    case 3: return "Bedeckt";
    case 45: return "Nebel";
    case 48: return "Nebel mit Reif";
    case 51: return "Leichter Niesel";
    case 53: return "Nieselregen";
    case 55: return "Starker Niesel";
    case 56: case 57: return "Gefrierender Niesel";
    case 61: return "Leichter Regen";
    case 63: return "Regen";
    case 65: return "Starker Regen";
    case 66: case 67: return "Gefrierender Regen";
    case 71: return "Leichter Schneefall";
    case 73: return "Schneefall";
    case 75: return "Starker Schneefall";
    case 77: return "Schneegriesel";
    case 80: return "Leichte Schauer";
    case 81: return "Regenschauer";
    case 82: return "Starke Schauer";
    case 85: return "Schneeschauer";
    case 86: return "Starke Schneeschauer";
    case 95: return "Gewitter";
    case 96: case 99: return "Gewitter mit Hagel";
  }
  return "Unbekannt";
}

int dayCode(int code, float precipitation) {
  Kind k = kindOf(code);
  bool wet = k == DRIZZLE || k == RAIN || k == SHOWERS || k == SNOW;
  return wet && !(precipitation >= 0.1f) ? 3 : code;
}

void drawWeatherIcon(LGFX_Sprite& g, int code, float x, float y, float s, bool isDay, uint32_t background) {
  const Kind kind = kindOf(code);
  const float lw = std::max(2.0f, s / 20);
  auto sky = [&](float cx, float cy, float r) {
    if (isDay) sun(g, cx, cy, r, lw);
    else moon(g, cx, cy, r * 1.35f, background);
  };

  if (kind == CLEAR) {
    sky(x + s / 2, y + s / 2, s * 0.22f);
    return;
  }
  if (kind == FOG) {
    cloud(g, x + s * 0.1f, y + s * 0.08f, s * 0.8f, s * 0.5f, 0, background);
    static const float lines[3][2] = {{0.1f, 0.8f}, {0.2f, 0.9f}, {0.1f, 0.7f}};
    for (int i = 0; i < 3; i++) {
      float py = y + s * (0.70f + i * 0.13f);
      stroke(g, x + s * lines[i][0], py, x + s * lines[i][1], py, lw, MIST);
    }
    return;
  }

  const bool withSky = kind == PARTLY || kind == SHOWERS;
  const bool precip = kind != PARTLY && kind != CLOUDY;
  if (withSky) sky(x + s * 0.34f, y + s * 0.32f, s * 0.155f);
  float cx = x + s * 0.05f, cy = y + s * 0.2f, cw = s * 0.9f, ch = s * 0.6f;
  if (withSky && precip) { cx = x + s * 0.18f; cy = y + s * 0.26f; cw = s * 0.78f; ch = s * 0.46f; }
  else if (precip) { cx = x + s * 0.08f; cy = y + s * 0.12f; cw = s * 0.84f; ch = s * 0.54f; }
  else if (withSky) { cx = x + s * 0.2f; cy = y + s * 0.36f; cw = s * 0.78f; ch = s * 0.52f; }
  cloud(g, cx, cy, cw, ch, withSky ? lw : 0, background);
  if (!precip) return;

  const float px = cx + cw * 0.14f, pw = cw * 0.72f;
  const float py = cy + ch + s * 0.08f, ph = y + s - py - s * 0.03f;
  if (kind == THUNDER) {
    float bx = cx + cw * 0.30f, by = cy + ch * 0.62f, bw = cw * 0.4f, bh = y + s - by;
    uint32_t c = rgb(g, BOLT);
    auto X = [&](float f) { return int(lroundf(bx + f * bw)); };
    auto Y = [&](float f) { return int(lroundf(by + f * bh)); };
    g.fillTriangle(X(0.60f), Y(0), X(0.10f), Y(0.58f), X(0.62f), Y(0.58f), c);
    g.fillTriangle(X(0.38f), Y(0.42f), X(0.90f), Y(0.42f), X(0.30f), Y(1), c);
    return;
  }
  for (int i = 0; i < 3; i++) {
    float mx = px + pw * (i + 0.5f) / 3;
    if (kind == RAIN || kind == SHOWERS) {
      stroke(g, mx + ph * 0.22f, py, mx - ph * 0.22f, py + ph, lw, WATER);
    } else if (kind == DRIZZLE) {
      disc(g, mx + ph * 0.1f, py + ph * 0.2f, lw * 0.6f, WATER);
      disc(g, mx - ph * 0.1f, py + ph * 0.8f, lw * 0.6f, WATER);
    } else {   // SNOW
      float r = std::min(ph, pw / 3) * 0.38f, my = py + ph * (i % 2 ? 0.65f : 0.35f);
      for (int k = 0; k < 3; k++) {
        float a = k * float(M_PI) / 3 + float(M_PI) / 2;
        stroke(g, mx - cosf(a) * r, my - sinf(a) * r, mx + cosf(a) * r, my + sinf(a) * r, lw * 0.6f, FLAKE);
      }
    }
  }
}
