# Mitmachen

Schön, dass du dabei sein möchtest. Für die meisten Änderungen brauchst du kein Board: Die ganze Oberfläche läuft auch am PC.

Dokumentation und Issues sind auf Deutsch, Code und Kommentare auf Englisch. Issues auf Englisch sind auch in Ordnung. Die Begriffe für den Code stehen im [Glossar](GLOSSARY.md).

## Loslegen

Du brauchst Git, Python ab 3.10 und einen C++-Compiler (`g++`), am einfachsten unter Linux oder WSL.

```sh
git clone https://github.com/toblum/tonnenticker.git && cd tonnenticker
python3 -m venv .venv && . .venv/bin/activate
pip install -r requirements.txt
git config core.hooksPath .githooks
pio run -e simulator -t exec
```

Öffne dann <http://localhost:8080>. Die vorletzte Zeile schaltet die [Datenschutzprüfung](#keine-persönlichen-daten) vor jedem Commit ein.

## Wo steht was?

| Dokument | Inhalt |
|---|---|
| [Planung](docs/planung.md) | was das Gerät kann und warum es sich so verhält |
| [Entwicklung](docs/entwicklung.md) | Simulator, Tests, Board, Speicher und Aufbau des Codes |
| [Entscheidungen](docs/adr/) | Gründe für Framework, Aufteilung des Speichers, Testfunktionen und Updates |
| [Release](docs/release.md) | Versionen bauen, prüfen und veröffentlichen |
| [Abnahme](docs/abnahme.md) | was nur ein Mensch am Gerät prüfen kann |

Der Code hat zwei Teile. Der **App-Kern** in `lib/core` enthält alle Bildschirme und die ganze Logik. Er weiß nichts von Arduino, Pins oder WLAN-Bibliotheken. Mit der Außenwelt spricht er nur über die **Plattform-Schnittstelle** `lib/core/src/platform.h`. Eine Umsetzung davon läuft auf dem Board (`src/device`), eine andere am PC (`lib/pc_platform`).

## Eine Änderung machen

1. Erstelle einen Branch.
2. Schreibe zuerst einen Test, der das gewünschte Verhalten beschreibt. Die Tests in `test/test_app` bedienen die App wie ein Mensch: Sie stellen die Uhr, tippen auf Texte und prüfen, was zu sehen ist.
3. Ändere den Code und lass die Tests laufen:

   ```sh
   pio test -e test
   pio run -e simulator && python3 test/simulator_test.py
   ```

4. Baue die Firmware für das Board: `pio run -e dev -e release`. Der Platz ist knapp, die CI meldet die Größe.
5. Öffne einen Pull Request. Die CI wiederholt Tests, Build und Datenschutzprüfung.

Hast du kein Board, schreibe das dazu. Mit Board helfen die [Tests für das Gerät](docs/entwicklung.md#board-bedienen).

## Keine persönlichen Daten

Das Repository ist öffentlich, auch alte Commits, Issues und die Protokolle der CI. Deshalb:

- Verwende in Tests und Beispielen nur öffentliche Adressen, zum Beispiel von Rathäusern, und erfundene WLANs.
- Nimm für Bilder den Simulator. Fotos und Screenshots vom eigenen Gerät zeigen oft Adresse, WLAN oder PIN.
- Nutze für Commits die [Noreply-Adresse von GitHub](https://docs.github.com/de/account-and-profile/reference/email-addresses-reference).
- Trage Begriffe, die nie hineindürfen, in `.git/private-terms.txt` ein, etwa deine Straße oder den Namen deines WLANs, einen pro Zeile. Die Datei bleibt auf deinem Rechner.

Die Hooks prüfen das vor jedem Commit. Was sie finden und was nicht, steht in der [Entwicklung](docs/entwicklung.md#datenschutzprüfung).

## Häufige Erweiterungen

### Eine Einstellung

Nimm `led_brightness` als Vorbild und suche danach. Eine Einstellung besteht aus:

1. einem Wert mit Standard in `settings.h` und einer Zeile in `kNumbers` in `settings.cpp`, damit sie gespeichert wird
2. zwei Stellen in `web_settings.cpp`: eine zum Ändern in `change()` und seinen Hilfsfunktionen, eine zum Ausgeben in `settings()`
3. einem Feld in `web/settings.html`. Packe die Seite danach mit `python3 scripts/generate_web_page.py`.
4. Texten in beiden Sprachen in `texts.h` und `texts.cpp`. Texte für die Webseite gehören auch in `kPageTexts` in `web_settings.cpp`.
5. Tests in `test_settings.cpp`

Der Name einer gespeicherten Einstellung und ihr Sinn bleiben für immer gleich, sonst verstehen sich [alte und neue Versionen](docs/release.md#ältere-versionen) nicht mehr.

### Eine Datenquelle

Eine Datenquelle setzt `Provider` aus `provider.h` um, `binable.cpp` ist die erste. Sie baut die Anfrage, liest die Antwort in Stücken und übersetzt Fehler. Eine ganze Antwort passt nicht in den Arbeitsspeicher, deshalb darf sie nie gesammelt werden.

Bisher gibt es keine Auswahl. Für eine zweite Datenquelle ist noch zu tun:

- `DatesRequest` legt fest `Binable` an. Dort muss die Wahl hin, zum Beispiel nach dem Land.
- Gespeichert werden Termine in der Kurzform aus `to_binable_response()`. Die kann für alle Datenquellen bleiben.
- Abfallarten brauchen eine Zuordnung zu `WasteType` in `schedule.h`.
- Einige Texte nennen binable beim Namen. Die Länderliste in `countries.cpp` und die Grenzen für Eingaben in `setup.cpp` richten sich ebenfalls danach.
- Die Seite [Datenschutz](docs/datenschutz.md) muss den neuen Dienst nennen.

Nimm für Tests eine Antwort für eine öffentliche Adresse auf und lege sie in `test/fixtures` ab. Die Tests am PC und in der CI rufen nie einen echten Dienst auf, nur einzelne Tests am Board tun das. Sprich vorher in einem Issue darüber, auch ob der Dienst diese Nutzung erlaubt.

### Eine Sprache

- `Language` in `texts.h` um die Sprache ergänzen und in `texts.cpp` eine vollständige Tabelle anlegen
- die Stellen anpassen, die nur zwei Sprachen kennen: `grep -rn 'kEnglish\|"en"' lib/core/src`. Dazu gehören die Auswahl beim ersten Start, die Ländernamen, die Tastatur und die Buttons beider Webseiten.
- prüfen, ob die Schriften alle Zeichen enthalten. Den Umfang legt `scripts/generate_fonts.sh` fest.
- die Installationsseite in `web/` übersetzen

Die Tests melden abgeschnittene Texte und fehlende Zeichen. Sieh dir die Bilder in `.pio/screenshots` trotzdem an.

### Ein Board

Am einfachsten ist ein Board mit ESP32, 320×240 Pixeln und Touch. Die Oberfläche ist fest für diese Größe gezeichnet, andere Auflösungen brauchen einen Umbau aller Bildschirme.

- **Pins und Treiber** stehen in `src/device/board.h`. Diese Datei braucht eine Fassung je Board.
- **Build:** Board-Datei in `boards/` und eigene Umgebungen in `platformio.ini`. Der Flash ist mindestens 4 MB groß.
- **Name der Firmware:** `kFirmwareProject` in `firmware_update.h` muss sich unterscheiden. Sonst nimmt ein Gerät das Update für das falsche Board an.
- **Installationsseite:** `scripts/build_flasher.py` und `web/` kennen bisher ein Board.
- **Prüfen:** `test/board_test.py` und die [Abnahme](docs/abnahme.md) am echten Gerät

Ein neues Board kommt nur dazu, wenn es jemand besitzt und vor Releases testet.

## Lizenzen

Der Tonnenticker steht unter der [MIT-Lizenz](LICENSE). Mit einem Pull Request stellst du deinen Beitrag unter dieselbe Lizenz. Übernimm keinen Code und keine Bilder, deren Lizenz das nicht erlaubt.

| Was | Lizenz | Wofür |
|---|---|---|
| [arduino-esp32](https://github.com/espressif/arduino-esp32) | LGPL 2.1 oder neuer | Framework der Firmware |
| [ESP-IDF](https://github.com/espressif/esp-idf) | Apache 2.0, einzelne Teile andere | Grundlage des Frameworks |
| [LVGL](https://github.com/lvgl/lvgl) mit QR-Code-Generator | MIT | Oberfläche |
| [LovyanGFX](https://github.com/lovyan03/LovyanGFX) | BSD, Teile MIT | Display und Touch |
| [Barlow](lib/core/src/fonts/OFL-Barlow.txt), [Font Awesome Free](lib/core/src/fonts/OFL-FontAwesome.txt) | SIL Open Font License | Schrift und Symbole |
| [ESP Web Tools](https://github.com/esphome/esp-web-tools) | Apache 2.0 | Installationsseite |
| [Unity](https://github.com/ThrowTheSwitch/Unity) | MIT | nur für Tests |

Die Tonnen sind für dieses Projekt gezeichnet. Die vollständigen Lizenztexte liegen der Installationsseite als `licenses.txt` bei. Kommt etwas Neues hinzu, das mit ausgeliefert wird, gehört es in diese Tabelle und in `scripts/build_flasher.py`.
