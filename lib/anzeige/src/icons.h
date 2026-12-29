// Wetter-Icons, aus Grundformen gezeichnet (Form wie beim E-Paper-Dashboard, in Farbe).
#pragma once
#include "ui.h"

const char* describeWeather(int code);

// Wettercode für die Tagesvorschau: Open-Meteo liefert das "schlimmste" Wetter
// des Tages, auch wenn kaum etwas fällt. Unter 0,1 mm zeigen wir nur Wolken.
int dayCode(int code, float precipitation);

// Zeichnet das Icon in das Quadrat (x, y, size).
void drawWeatherIcon(LGFX_Sprite& g, int code, float x, float y, float size, bool isDay, uint32_t background);
