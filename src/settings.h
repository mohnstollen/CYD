// Bindet config.h ein. Fehlt sie, findet der Compiler ein gleichnamiges Header
// aus dem ESP32-SDK; deshalb wird der Inhalt geprüft, nicht nur die Datei.
#pragma once
#include "config.h"

#ifndef TANKERKOENIG_API_KEY
#error "Bitte src/config.example.h nach src/config.h kopieren und anpassen"
#endif
