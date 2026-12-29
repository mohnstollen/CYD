// Datenabruf im Hintergrund (eigener FreeRTOS-Task), damit Anzeige und Touch
// während eines Abrufs weiterlaufen.
#pragma once
#include "model.h"

void netBegin();

// Kopiert den aktuellen Stand; true, wenn er sich seit "version" geändert hat.
bool netSnapshot(AppData& out, uint32_t& version);
