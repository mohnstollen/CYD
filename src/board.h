// Was sich zwischen den Geräten unterscheidet: Display, Touch, Schriftgröße.
// Umsetzung: board_cyd.cpp und board_jc3248.cpp; platformio.ini wählt eine davon aus.
#pragma once
#include "ui.h"

bool boardBegin();

// Schriften in der zur Auflösung passenden Größe
ui::FontData boardFonts();

// Nächster Streifen eines Bildes, von oben nach unten; der letzte zeigt es an.
void boardPush(LGFX_Sprite& strip, int y);

// Wird das Display gerade berührt?
bool boardTouched();
