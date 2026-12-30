# CYD-Anzeige: Wetter, E10-Preise, Aktien

Infoanzeige für zwei Geräte:

| Gerät | Display | Umgebung |
|---|---|---|
| **CYD** („Cheap Yellow Display“, ESP32-2432S028) | 2,8", 320×240 | `cyd` |
| **Guition JC3248W535C** (ESP32-S3) | 3,5", 480×320 | `jc3248w535` |

Das Gerät holt alle Daten selbst per WLAN, ein Server ist nicht nötig.

| Wetter | Super E10 | Aktien |
|---|---|---|
| ![Wetter](docs/1-wetter.png) | ![E10](docs/2-sprit.png) | ![Aktien](docs/3-aktien.png) |

JC3248W535C: [Wetter](docs/jc3248/1-wetter.png), [E10](docs/jc3248/2-sprit.png), [Aktien](docs/jc3248/3-aktien.png)

(Vorschau mit gespeicherten Antworten und einem erfundenen Telekom-Kurs.)

* **Wetter:** aktuell und die nächsten drei Tage für Herzogenaurach
* **Super E10:** die drei günstigsten geöffneten Tankstellen im Umkreis, der
  niedrigste Preis ist grün umrandet
* **Aktien:** drei Kurse mit Veränderung zum Vortag und 10-Tage-Verlauf

Die Ansichten wechseln alle 3 Minuten wie beim 2,7"-E-Paper (`VIEW_SECONDS`);
**Antippen** blättert sofort weiter. Ein gelbes `!` in der Kopfzeile heißt: Eine
Quelle dieser Ansicht war zuletzt nicht erreichbar, es stehen die letzten Daten da.

## Einrichten

1. [PlatformIO](https://platformio.org) installieren (VS-Code-Erweiterung oder `pip install platformio`).
2. `src/config.example.h` nach `src/config.h` kopieren und eintragen:
   WLAN (2,4 GHz), [Tankerkönig-Key](https://onboarding.tankerkoenig.de) (kostenlos), Aktien.
   `config.h` steht in der `.gitignore`.
3. Gerät per USB anschließen, flashen und Log ansehen:
   ```sh
   pio run -e cyd -t upload            # CYD
   pio run -e jc3248w535 -t upload     # JC3248W535C
   pio device monitor
   ```

**Aktien** brauchen Yahoo-Symbol (z. B. `SAP.DE`), ISIN und Anzeigenamen.

**Wenn etwas nicht passt:**

| Problem | Abhilfe |
|---|---|
| Bild auf dem Kopf | `DISPLAY_ROTATION 3` |
| Farben negativ | `DISPLAY_INVERT true` |
| Display bleibt dunkel | Log: „Display nicht erkannt“ heißt anderes Modell; `cyd` erkennt ESP32-2432S028 (ILI9341 und ST7789) und 2432W328 |
| Upload bricht ab | CYD: BOOT-Taste beim Verbinden halten oder `upload_speed = 115200`. JC3248W535C: BOOT halten, RESET kurz drücken, BOOT loslassen, erneut hochladen |
| `!` bei einer Ansicht | Log zeigt den HTTP-Code je Quelle |

## Datenquellen

| Quelle | Daten | Abruf |
|---|---|---|
| [Open-Meteo](https://open-meteo.com/en/docs/dwd-api) (DWD ICON-D2, Vorhersage ICON seamless), CC BY 4.0 | Wetter | 10 / 60 min |
| [Tankerkönig](https://creativecommons.tankerkoenig.de) (MTS-K), CC BY 4.0 | E10-Preise | 5 min |
| Yahoo Finance (inoffiziell) | Kurse mit Verlauf, verzögert | 10 min |
| Tradegate (inoffiziell) | Ersatz ohne Verlauf, wenn Yahoo nicht antwortet | – |

Yahoo sperrt manche Clients anhand ihres Verbindungsaufbaus (HTTP 429). Dann
erscheint „Tradegate“ statt der Uhrzeit, und die Verlaufslinie fehlt.

## Technik

Der CYD hat kein PSRAM, ein ganzes Bild passt nicht in den Speicher. Gezeichnet wird
deshalb in Streifen von 320×40 Pixeln (25 KB), das flackert nicht. Der Datenabruf
läuft in einem eigenen Task auf dem zweiten Kern.

Beim JC3248W535C kann der Displaychip (AXS15231B) weder ins Querformat drehen noch
Ausschnitte aktualisieren. Die Streifen werden deshalb gedreht im PSRAM gesammelt
und als ganzes Bild übertragen. HTTPS-Zertifikate werden gegen die
Mozilla-Wurzelzertifikate geprüft.

```
src/            main.cpp (Ansichtswechsel), net.cpp (Abruf), board_*.cpp (Display und Touch je Gerät), config.example.h
lib/anzeige/    läuft auch auf dem PC: parse (JSON), ui (Ansichten), icons (Wetter-Icons)
assets/         Schriften (IBM Plex Sans Condensed, SIL OFL) und Zertifikate, aus tools/ erzeugt
test/           Parser-Tests mit echten Antworten
preview/        rendert die Ansichten auf dem PC
```

```sh
pio test -e native                # Parser-Tests
pio run -e preview -t exec        # Vorschaubilder in docs/ (Linux)
pio run -e preview_jc3248 -t exec # dasselbe in 480×320
```
