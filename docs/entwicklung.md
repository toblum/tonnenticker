# Entwicklung

## Einrichten

Nötig sind Git, Python ab 3.10 und ein C++-Compiler (`g++`). Den Rest lädt PlatformIO beim ersten Build.

```sh
python3 -m venv .venv && . .venv/bin/activate
pip install -r requirements.txt
git config core.hooksPath .githooks
```

Die letzte Zeile schaltet die [Datenschutzprüfung](#datenschutzprüfung) vor jedem Commit ein. Sie ist einmal pro Klon nötig.

## Simulator

```sh
pio run -e simulator -t exec
```

Dann <http://localhost:8080> öffnen. Die Seite zeigt den Bildschirm, Klicks wirken wie Berührungen. Die Termine stammen aus einer gespeicherten binable-Antwort für das Rathaus in Bremen und reichen bis Juni 2027. Der Simulator ist nur vom eigenen Rechner aus erreichbar.

Nach dem Build lässt er sich auch direkt starten, zum Beispiel mit vorgegebener Uhrzeit oder nur für ein Bild:

```sh
.pio/build/simulator/program --time 2027-03-08T14:59
.pio/build/simulator/program --time 2027-03-08T14:59 --screenshot bild.png
```

`--language en` startet auf Englisch, `--response DATEI.json` mit einer anderen binable-Antwort und `--response ""` ohne Termine, also wie ein noch nicht eingerichtetes Gerät.

Ohne Browser geht es über HTTP: `POST /touch?x=160&y=200`, `POST /release` und `GET /screen.png`.

## Tests

```sh
pio test -e test                  # App-Kern
pio run -e simulator && python3 test/simulator_test.py
python3 test/privacy_check_test.py
```

Tests des App-Kerns bedienen die ganze App über die Plattform-Schnittstelle. `AppDriver` in `test/support/app_driver.h` stellt die Uhr, tippt auf sichtbare Texte und liest den Bildschirm:

```cpp
AppDriver app(utc(2027, 3, 8, 13, 59));
app.tap("English");
ASSERT_SHOWS(app, "Monday, 8 March 2027");
app.platform.save_png(".pio/screenshots/start-screen.png");
```

Eine binable-Antwort und die Sprache nimmt `AppDriver` als weitere Angaben entgegen. `layout_problem()` meldet abgeschnittene und überlappende Texte. Die Bilder der Tests liegen in `.pio/screenshots`.

`test/fixtures` enthält echte Antworten öffentlicher Adressen. Tests rufen binable nie auf.

## Firmware

| Umgebung | Zweck |
|---|---|
| `dev` | Entwicklerversion, meldet zusätzlich den freien Arbeitsspeicher über USB |
| `release` | veröffentlichte Firmware |

```sh
pio run -e dev -e release
python3 scripts/firmware_size.py dev release
pio run -e dev -t upload
```

Code nur für die Entwicklerversion steht hinter `#ifdef TONNENTICKER_DEV`, siehe [ADR 0003](adr/0003-testfunktionen-nur-in-entwicklerversion.md). `partitions.csv` teilt den Flash auf. Die Aufteilung lässt sich auf ausgelieferten Geräten nur noch per USB ändern, siehe [ADR 0002](adr/0002-zwei-firmware-bereiche.md).

## Aufbau

| Pfad | Inhalt |
|---|---|
| `lib/core` | App-Kern: Bildschirme und Logik, kennt weder Arduino noch Pins |
| `lib/core/src/platform.h` | Plattform-Schnittstelle, die einzige Verbindung des Kerns nach außen |
| `lib/core/src/schedule.h` | Tonnen und Abholungen, unabhängig von der Datenquelle |
| `lib/core/src/provider.h` | Schnittstelle für Datenquellen, `binable.cpp` ist die erste |
| `lib/core/src/bin_view.cpp` | Farbe, Form und Symbol jeder Abfallart |
| `lib/core/src/texts.cpp` | alle sichtbaren Texte auf Deutsch und Englisch |
| `lib/pc_platform` | Plattform für Simulator und Tests |
| `src/device` | Plattform für das Board, Pins und Treiber in `board.h` |
| `src/simulator` | Simulator mit Webseite |
| `include/lv_conf.h` | LVGL-Einstellungen, für PC und Board dieselben |

- Der Kern bekommt die Uhrzeit in UTC und rechnet selbst in lokale Zeit um.
- Er zeichnet immer im Querformat mit 320×240 Pixeln in RGB565.
- Antworten der Datenquelle liest er stückweise, damit sie nie ganz im Arbeitsspeicher liegen.
- Die Tonnen sind für dieses Projekt gezeichnet, als SVG in `scripts/bin_artwork.mjs`. `scripts/generate_images.sh` macht daraus Masken, die der Kern in jeder Farbe einfärben kann. Auch das braucht Node.js.
- Die Schriften enthalten die lateinischen Zeichen europäischer Sprachen. `scripts/generate_fonts.sh` erzeugt sie neu und braucht dafür Node.js.
- Alle Versionen sind in `platformio.ini`, `requirements.txt` und der CI genau festgelegt.

## Datenschutzprüfung

`scripts/privacy_check.py` sucht nach Zugangsdaten und persönlichen Daten: E-Mail-, MAC- und IP-Adressen, Schlüsseln, WLAN-Daten und deutschen Straßenadressen. Es nennt nur Fundstelle und Regel, nie den Wert.

- **Vor jedem Commit** prüfen die Hooks die vorgemerkten Dateien, die Commit-Nachricht und die eigene Git-Adresse.
- **In der CI** kommen alle Dateien, der gesamte Verlauf und die Metadaten aller Commits dazu. Von Hand: `python3 scripts/privacy_check.py --history`

Die Regeln kennen nur allgemeine Muster. Eigene Begriffe wie Straße oder WLAN-Namen findet die Prüfung, wenn sie in `.git/private-terms.txt` stehen, einer pro Zeile. Diese Datei gelangt nie ins Repository. Für die CI lassen sie sich als Secret `PRIVATE_TERMS` hinterlegen.

Bei einem Fehlalarm gehört der Wert in `scripts/public_examples.txt`, aber nur, wenn er wirklich öffentlich ist. Erfundene Passwörter gelten als harmlos, wenn sie `test` oder `example` enthalten. Bilder prüft das Skript nicht, sie muss man selbst ansehen.
