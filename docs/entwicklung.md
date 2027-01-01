# Entwicklung

Die Referenz für alle, die am Code arbeiten. Der Einstieg samt Einrichtung und Anleitungen für häufige Erweiterungen steht in [CONTRIBUTING.md](../CONTRIBUTING.md).

## Simulator

```sh
pio run -e simulator -t exec
```

Dann <http://localhost:8080> öffnen. Die Seite zeigt den Bildschirm, Klicks wirken wie Berührungen. Die Termine stammen aus einer gespeicherten binable-Antwort für das Rathaus in Bremen und reichen bis Juni 2027. Der Simulator ist nur vom eigenen Rechner aus erreichbar.

Nach dem Build lässt er sich auch direkt starten, zum Beispiel mit vorgegebener Uhrzeit oder nur für ein Bild. `--time unknown` startet ohne bekannte Uhrzeit:

```sh
.pio/build/simulator/program --time 2027-03-08T14:59
.pio/build/simulator/program --time 2027-03-08T14:59 --screenshot bild.png
```

`--language en` startet auf Englisch und `--response DATEI.json` mit einer anderen binable-Antwort. `--response ""` startet wie ein neues Gerät mit der Einrichtung, zusammen mit `--language de` gleich bei der WLAN-Auswahl. Die erfundenen Netze samt Passwörtern stehen in `src/simulator/main.cpp`. Als Adresse passt zum Beispiel Postleitzahl 28195, Am Markt 21. Die Antworten sind gespeichert, der Straßenname „Fehler“ führt zu einer unbekannten Adresse, „Leer“ zu einer ohne Termine.

Die Webseite des Geräts selbst liegt am nächsten Port, <http://localhost:8081>: die Einstellungen, für ein neues Gerät nach „Per Handy einrichten“ die Seite für das Handy. Als API-Key ist nur `example-key` richtig.

Der Regler unter dem Bild stellt das Raumlicht ein, das Bild wird nach einigen Sekunden dunkler. Ist es im Browser gedreht, steht es im Simulator auf dem Kopf, wie bei einem Gerät, das niemand umdreht. Klicks wirken dort, wo man etwas sieht.

Ohne Browser geht es über HTTP: `POST /touch?x=160&y=200`, `POST /release`, `POST /light?value=4000`, `GET /revision` für Bildnummer und Beleuchtung, `GET /screen.png` und `GET /texts` für alle Texte am Display.

`pio test` startet so viele Compiler, wie der Rechner Kerne hat. Reicht der Arbeitsspeicher dafür nicht, dauert der Build zehnmal so lange. Dann hilft `export PYTHON_CPU_COUNT=3`.

## Tests

```sh
pio test -e test                  # App-Kern
python3 test/pc_tests.py          # danach dasselbe in Teilen und am Stück, zählt die Tests
pio run -e simulator && python3 test/simulator_test.py
python3 test/privacy_check_test.py
python3 test/board_tool_test.py   # ohne Board
```

Tests des App-Kerns bedienen die ganze App über die Plattform-Schnittstelle. `AppDriver` in `test/support/app_driver.h` stellt die Uhr, tippt auf sichtbare Texte und liest den Bildschirm:

```cpp
AppDriver app(std::nullopt, "", "");  // Uhrzeit, Termine und Sprache fehlen
app.tap("English");
ASSERT_SHOWS(app, "Choose Wi-Fi");
app.platform.save_png(".pio/screenshots/choose-wifi.png");
```

Eine binable-Antwort und die Sprache nimmt `AppDriver` als weitere Angaben entgegen. `tap()` findet auch Tasten der Bildschirmtastatur, `type()` sucht jedes Zeichen selbst auf ihren Seiten. `app.platform.set_networks()` gibt die WLANs in Reichweite vor. `layout_problem()` meldet abgeschnittene und überlappende Texte. Die Bilder der Tests liegen in `.pio/screenshots`.

`test/fixtures` enthält echte Antworten öffentlicher Adressen. `pc_tests.py` führt jeden Test zweimal aus: in vier Prozessen nebeneinander und noch einmal alle in einem. Ein Absturz oder ein ausgelassener Test gilt als Fehler. Speicherfehler findet derselbe Lauf mit einem eigenen Build:

```sh
export PLATFORMIO_BUILD_DIR=/tmp/tonnenticker-asan PLATFORMIO_BUILD_FLAGS=-fsanitize=address,undefined
pio test -e test --without-testing && python3 test/pc_tests.py $PLATFORMIO_BUILD_DIR/test/program
```

LVGL gibt es nur einmal pro Programm, deshalb darf ein Test nie zwei `AppDriver` gleichzeitig haben.

### Webseiten

In `lib/core/src/web` stehen die Seite für das Handy im Hotspot (`setup.html`) und die Einstellungen im Heimnetz (`settings.html`). Gemeinsame Teile fügt `include` ein. Nach jeder Änderung packt `python3 scripts/generate_web_page.py` beide für die Firmware, die CI prüft das. Sichtbare Texte gehören nach `texts.cpp`, die Seiten fragen sie beim Gerät ab.

`test/phone_page_test.mjs` und `test/settings_page_test.mjs` bedienen sie in einem schmalen Chromium mit dem Simulator als Gerät, einmal nur mit der Tastatur. Die Bilder liegen danach in `.pio/screenshots/page-*.png` und `settings-page-*.png`:

```sh
npm install --no-save --prefix /tmp/browser playwright-core@1.66.1
npx --prefix /tmp/browser playwright-core install chromium
export PLAYWRIGHT=/tmp/browser/node_modules/playwright-core
pio run -e simulator && node test/phone_page_test.mjs     # etwa eine Minute
node test/settings_page_test.mjs                           # etwa 20 Sekunden
```

Die Tests am PC und in der CI rufen weder binable noch OpenPLZ auf. Nur `test/address_test.py` und `test/release_board_test.py` am Board fragen die echten Dienste, mit der Adresse des Bremer Rathauses.

### Bilder der Dokumentation

Die Bilder in `docs/bilder` stammen aus diesen Tests, mit dem Bremer Rathaus und erfundenen WLANs. Ändert sich die Oberfläche, die passenden Bilder aus `.pio/screenshots` neu kopieren und ansehen:

| Bild | Quelle |
|---|---|
| `hauptansicht`, `main-view` | `main-bremen-de`, `main-bremen-en` |
| `rausstellen`, `put-out-today` | `reminder-evening-de`, `reminder-evening-en` |
| `erledigt` | `reminder-done-de` |
| `per-handy` | `phone-de-code` |
| `adresse` | `address-de-overview` |
| `einstellungen` | `settings-de-version` |
| `weboberflaeche` | Ausschnitt aus `settings-page-de-settings`, ab „Display“ |

## Firmware

| Umgebung | Zweck |
|---|---|
| `dev` | Entwicklerversion, meldet zusätzlich den freien Arbeitsspeicher über USB |
| `release` | veröffentlichte Firmware |

```sh
pio run -e dev -e release
python3 scripts/firmware_size.py dev release
python3 test/release_test.py      # Testfunktionen fehlen in release
python3 scripts/board.py flash dev
```

`flash` behält die Einstellungen und wiederholt fehlgeschlagene Übertragungen mit niedrigerer Geschwindigkeit.

Code nur für die Entwicklerversion steht hinter `#ifdef TONNENTICKER_DEV`, siehe [ADR 0003](adr/0003-testfunktionen-nur-in-entwicklerversion.md). Ausnahme: `locate()`, `shown_tiles()`, `find_tile()` und `Keyboard::find_key()` liegen ohne diesen Schutz im App-Kern, weil auch die Tests am PC damit Texte und Tasten finden. In der veröffentlichten Firmware ruft sie nichts auf, deshalb lässt der Linker sie ganz weg. `partitions.csv` teilt den Flash auf. Die Aufteilung lässt sich auf ausgelieferten Geräten nur noch per USB ändern, siehe [ADR 0002](adr/0002-zwei-firmware-bereiche.md).

## Board bedienen

`scripts/board.py` steuert ein per USB angeschlossenes Board mit der Entwicklerversion:

```sh
python3 scripts/board.py info                  # Chips, Lichtsensor, freier Speicher
python3 scripts/board.py screenshot bild.png
python3 scripts/board.py tap 160 200           # Koordinaten wie im Simulator
python3 scripts/board.py touch 20 200          # halten, bis release folgt
python3 scripts/board.py release
python3 scripts/board.py log 10 --reset        # neu starten und 10 Sekunden mitlesen
python3 scripts/board.py touch-test            # Stelle jeder Berührung anzeigen, bis Strg+C
python3 scripts/board.py wifi SSID_DATEI PASSWORT_DATEI
python3 scripts/board.py forget-wifi           # WLAN-Daten löschen
python3 scripts/board.py fetch https://openplzapi.org/de/Localities?postalCode=28195
python3 scripts/board.py led 255 0 0
python3 scripts/board.py light 4000            # Dunkelheit vortäuschen, 0 ist hell, ohne Zahl zählt der Sensor
python3 scripts/board.py outage on             # WLAN verschwindet, mit off taucht es wieder auf
python3 scripts/board.py time 1799168400       # Uhr stellen, UTC in Sekunden, 0 heißt unbekannt
python3 scripts/board.py save address a.json   # Adresse speichern, siehe unten
python3 scripts/board.py save response a.json  # Termine speichern, wirkt nach dem Neustart
python3 scripts/board.py save done             # ohne Datei: Wert löschen
python3 scripts/board.py pattern               # Testbild, bis zum Neustart
```

- Screenshot und `tap` rechnen vom Glas aus. Ein gedrehtes Bild steht im Screenshot auf dem Kopf, wie im Simulator.
- Den Anschluss findet das Skript selbst. Bei mehreren Boards hilft `--port` oder `TONNENTICKER_PORT`.
- Der Screenshot kommt aus dem Bildspeicher des Displays. Er zeigt, was angekommen ist, aber nicht, wie das Glas die Farben darstellt.
- Jede Anfrage und jede Antwort trägt eine Prüfsumme und wird bei Verlust bis zu fünfmal wiederholt. Eine Prüfsumme über das ganze Bild erkennt, ob es sich beim Auslesen geändert hat.
- `wifi` liest die WLAN-Daten aus zwei Dateien und speichert sie auf dem Board. Sie stehen dabei weder in Prozessliste noch Ausgaben und lassen sich nicht wieder auslesen. Ein erneutes Flashen behält sie.
- `fetch` lässt das Board eine HTTPS-Anfrage stellen, mit einem zweiten Argument als POST mit JSON. Es meldet Dauer, Prüfsumme, Zahl der verstandenen Termine und den Speicher im ungünstigsten Moment. Echte Dienste nur sparsam abfragen.
- Bilder von echten Geräten können eine Adresse zeigen. `captures/` ist deshalb von Git ausgenommen.
- `save` nimmt höchstens etwa 450 Zeichen ohne Zeilenumbruch. Für eine ganze binable-Antwort reicht das nicht, für eine gekürzte schon: `{"typeMap":{},"collections":{"paper":{"dates":["2027-01-06"]}}}`
- `time` schaltet den Zeitabgleich bis zum Neustart ab.
- Mit einer gespeicherten Adresse ruft das Board nach dem Neustart die Termine selbst bei binable ab, zum Beispiel mit `{"street":"Am Markt","houseNumber":"21","zip":"28195","city":"Bremen","country":"DE"}`. `save fetch` ohne Datei vergisst den letzten Abruf, dann folgt sofort ein neuer. Das Limit von binable gilt für alle Geräte im selben Netz.
- `led` wirkt nur außerhalb der Rausstell-Phase, sonst übernimmt sofort wieder die App.
- Neue Befehle kommen in `DevConsole::execute` in `src/device/dev_console.cpp`. Sie müssen eine Wiederholung vertragen. Zugangsdaten dürfen weder in Antworten noch im Protokoll stehen.

Der Kurztest vergleicht das Board Pixel für Pixel mit dem Simulator und stört dabei absichtlich die Übertragung. Außerdem prüft er Rausstell-Phase, LED und „erledigt“ über einen Neustart. Gespeicherte Termine und die Adresse auf dem Board löscht er:

```sh
pio run -e simulator -e dev
python3 scripts/board.py flash dev && python3 test/board_test.py
```

### Helligkeit, Nachtmodus und Drehung

`test/brightness_test.py` täuscht Raumlicht und Finger vor und liest den Pin der Beleuchtung und den Bildspeicher aus. Außerdem nennt es, was der echte Sensor gerade misst. Es löscht Adresse, Termine und Einstellungen:

```sh
python3 test/brightness_test.py     # etwa eineinhalb Minuten
```

### Einrichtung durchspielen

`test/setup_test.py` richtet das Board nur mit Berührungen ein, wie ein Mensch: Sprache, WLAN aus der Liste, erst ein falsches, dann das richtige Passwort, Neustart und ein Netz, das es nicht gibt.

```sh
python3 test/setup_test.py SSID_DATEI PASSWORT_DATEI     # etwa eine Minute
```

- Das Board vergisst dafür Sprache, WLAN, Adresse und Termine und ist am Ende wieder verbunden.
- Name und Passwort erscheinen in keiner Ausgabe. Das Skript fragt das Board nur, wo ein Text oder eine Taste liegt, und macht keine Bilder.

`test/address_test.py` gibt danach die Adresse des Bremer Rathauses ein, von der Länderauswahl bis zur Hauptansicht. Zwischendurch nimmt es dem Board das WLAN. Es nutzt OpenPLZ und einen Abruf bei binable und nennt den knappsten Speicher jedes Schritts:

```sh
python3 test/address_test.py [ORDNER_FÜR_BILDER]     # etwa eine Minute
```

Das WLAN bleibt gespeichert, die Adresse löscht es am Ende wieder.

### Einrichtung per Handy

`test/phone_test.py` spielt die Einrichtung über die Seite für das Handy durch, vom vergessenen WLAN bis zu den Terminen, und misst dabei den Speicher:

```sh
python3 test/phone_test.py SSID_DATEI PASSWORT_DATEI     # etwa eineinhalb Minuten
```

- Der Rechner tritt dem Hotspot nicht bei. WLAN-Daten bekommt das Board nur über USB. Danach öffnet es dieselben Server zusätzlich im Heimnetz, an den Ports 8080 und 8053. Beides gibt es nur in der Entwicklerversion.
- Für binable und OpenPLZ antwortet der Rechner, siehe unten. Während vier Prüfungen der Adresse lädt ein Client ständig die Seite neu. Bei zehn weiteren hält der Rechner die Verschlüsselung zurück, bis langsame Clients nachweislich beide Verbindungen mit den größten Antworten belegen. Ein dritter muss so lange warten. Erst ab da wird gemessen. Bleiben weniger als 20 KB frei, schlägt der Test fehl.
- Mit `--serve` hält der Test bei der Adresse an, dann lässt sich die Seite des Boards im Browser öffnen.
- Ob Handys den Hotspot finden und die Seite von selbst öffnen, prüft nur die [Abnahme](abnahme.md).

### WLAN wechseln und zurücksetzen

`test/reset_test.py` wechselt das WLAN und setzt das Board zurück, beides nur mit Berührungen. Vorher und nachher liest es den Speicher über USB aus und sucht darin nach WLAN-Daten, Adresse, Terminen, API-Key und Hotspot-Passwort:

```sh
python3 test/reset_test.py SSID_DATEI PASSWORT_DATEI                 # etwa eineinhalb Minuten
python3 test/reset_test.py SSID_DATEI PASSWORT_DATEI --memory        # etwa vier Minuten
python3 test/reset_test.py SSID_DATEI PASSWORT_DATEI --power-cuts    # etwa drei Minuten
```

- Die Ausgabe nennt nur, was gefunden wurde, nie den Wert. Der ausgelesene Speicher bleibt im Arbeitsspeicher des Rechners und wird nie zu einer Datei.
- `--memory` misst zwanzigmal den freien Speicher, während ein Abruf der Termine läuft und jemand das WLAN ändert. Statt binable antwortet der Rechner. Bleiben weniger als 20 KB frei, schlägt der Test fehl.
- `--power-cuts` hält den Chip zu verschiedenen Zeitpunkten während des Löschens an und prüft, dass der nächste Start es zu Ende bringt.
- `--whole-flash` durchsucht danach den ganzen Flash samt Firmware. Das dauert etwa sechs Minuten länger.
- Am Ende ist das Board wieder verbunden, Adresse und Termine sind gelöscht.

### Einstellungen im Heimnetz

`test/settings_test.py` ist der Browser im Heimnetz: Name, PIN mit Wartezeit, Anmeldung, fremde Herkunft, Änderungen an Display und LED, Neustart und API-Key. Zuletzt misst es den Speicher, zwanzigmal mit der Hauptansicht und zwanzigmal mit offenen Einstellungen am Display, während das Gerät neue Termine abruft und anzeigt, zwei langsame Browser auf lange Antworten warten und entweder die Seite das Ergebnis abfragt oder zwei weitere langsame Browser kurze Antworten holen. Bei der Hauptansicht speichert dabei auch jemand eine Änderung. Bei drei weiteren Prüfungen bekommt schon vorher ein langsamer Browser seine Antwort:

```sh
python3 test/settings_test.py SSID_DATEI PASSWORT_DATEI     # etwa drei Minuten
```

Die PIN liest es mit dem Befehl `pin` vom Display, den es nur in der Entwicklerversion gibt. Weder PIN noch Adressen erscheinen in der Ausgabe. Die langsamen Browser schicken je 20 Anfragen im Voraus, was echte nie tun und allein etwa 8 KB kostet. Der knappste Moment dauert nur Millisekunden, wenn das Zertifikat des Servers eintrifft, und schwankt deshalb um mehr als 10 KB. Ein einzelner Durchlauf sagt also wenig. Adresse und Einstellungen löscht es am Ende.

### Update über das WLAN

`test/update_test.py` lädt echte Firmware hoch, wie es der Browser tut: gute in beide Bereiche, falsche, beschädigte und abgebrochene Dateien, Neustarts in jedem Abschnitt und Firmware, die abstürzt oder hängt. Zuletzt misst es den Speicher, während Abruf, Update und ein langsamer Browser zusammentreffen:

```sh
pio run -e dev
python3 test/update_test.py SSID_DATEI PASSWORT_DATEI            # alles, etwa 25 Minuten
python3 test/update_test.py SSID_DATEI PASSWORT_DATEI refused    # nur ein Teil: good refused cuts crash hang reset memory
```

- Alle Dateien sind Kopien der gebauten Entwicklerversion mit einer anderen Versionsnummer. Ein einzelnes Byte darin schaltet einen Fehler ein, zum Beispiel einen Absturz vor `setup()`, siehe `src/device/test_fault.h`. In der veröffentlichten Firmware fehlt das.
- Der Teil `hang` dauert lange, weil das Gerät einer hängenden Firmware zwei Minuten lässt.
- Ein Neustart per USB unterbricht den Prozessor, der Flash behält dabei Strom. Echte Stromausfälle prüft die [Abnahme](abnahme.md).
- Welcher Bereich läuft, zeigt `board.py info` unter `slot`. `board.py flash` startet immer den ersten.

### WLAN über USB

`test/flasher_test.py` prüft Improv, das der Web-Flasher nach dem Flashen spricht, mit beiden Varianten: `--running` lässt die Firmware, wie sie ist. Ohne die Angabe flasht es die fertige Seite, siehe [Release](release.md).

```sh
python3 test/flasher_test.py --running SSID_DATEI PASSWORT_DATEI     # etwa eine Minute
```

Improv, Protokoll und die Befehle von `board.py` teilen sich die Schnittstelle. Nur die App liest sie, `DevConsole` bekommt eine Kopie.

### Netzwerk und Speicher messen

`test/network_test.py` prüft Zertifikate samt Ablaufdatum, Zeitabgleich, die Rückkehr nach einem WLAN-Ausfall, unvollständige und endlose Antworten, die Bedienbarkeit während des Abrufs und den Speicherbedarf über je 20 Abrufe. Das Board braucht WLAN-Daten und muss im selben Netz sein wie der Rechner:

```sh
python3 test/network_test.py        # etwa fünf Minuten, löscht die Adresse auf dem Board
```

- Statt binable antwortet der Rechner mit einer gespeicherten Antwort, verschlüsselt und mit einer gleich langen Zertifikatskette. Die Schlüssel entstehen bei jedem Lauf neu.
- Der Rechner verbindet sich zum Board, nicht umgekehrt. So stört keine Firewall, zum Beispiel die von WSL. Diese Weiterleitung (`src/device/test_relay.cpp`) und das Vertrauen in das Testzertifikat gibt es nur in der Entwicklerversion und nur bis zum Neustart.
- Den ungünstigsten Moment der Einrichtung misst `test/phone_test.py`.

Speicherregeln für neue Funktionen:

- Ein Abruf braucht vorübergehend etwa 70 KB, davon zweimal 17 KB am Stück. Mindestens 20 KB müssen dabei frei bleiben.
- Lange Antworten an Browser im Heimnetz und Abrufe wechseln sich deshalb ab. Solange das Gerät einen anderen Server fragt, warten Seite, Texte, Einstellungen und Länder (`WebResponse::later`), kurze Antworten wie `/state` kommen sofort. Eine Änderung wirkt sofort, ihre Antwort kann also nicht warten und muss kurz sein. Braucht die Seite danach die Einstellungen, fragt sie mit `GET` danach. Umgekehrt beginnt ein Abruf erst, wenn höchstens noch der Rest einer Antwort unterwegs ist (`HttpClient::hold()`). Das hat den knappsten Wert aus je 36 Prüfungen von 21 auf 32 KB gehoben. Weniger Empfangspuffer für das WLAN brachten nichts, damit stockte nur die Übertragung.
- Immer nur einen Bildschirm behalten. Eine Liste mit 20 Netzen kostet zum Beispiel 12 KB.
- `text = {}` gibt den Speicher eines `std::string` nicht frei, und beim Anhängen wächst er auf das Doppelte. Was länger liegen bleibt, mit `reserve()` anlegen und mit `swap()` freigeben, siehe `release()` in `web_server.cpp`.
- Antworten stückweise verarbeiten, nie im Ganzen speichern.
- Ein neues LVGL-Widget zuerst in `include/lv_conf.h` einschalten.
- `ESP.getFreeHeap()` zeigt zu viel an, weil es auch Speicher zählt, der sich nicht für Puffer eignet. `free_memory()` in `src/device/memory_probe.h` zählt richtig.

Was sich nicht messen lässt, steht in der [Abnahme-Checkliste](abnahme.md).

## Aufbau

| Pfad | Inhalt |
|---|---|
| `lib/core` | App-Kern: Bildschirme und Logik, kennt weder Arduino noch Pins |
| `lib/core/src/platform.h` | Plattform-Schnittstelle, die einzige Verbindung des Kerns nach außen |
| `lib/core/src/schedule.h` | Tonnen und Abholungen, unabhängig von der Datenquelle |
| `lib/core/src/agenda.h` | was gerade ansteht: Rausstell-Phase, Vorrang, „erledigt“ |
| `lib/core/src/settings.h` | einstellbare Werte mit ihren Standards |
| `lib/core/src/location.h` | gespeicherte Adresse, Zeitzone und API-Key |
| `lib/core/src/dates_updater.h` | wann abgerufen wird und was gespeichert bleibt |
| `lib/core/src/dates_request.h` | ein einzelner Abruf mit Ergebnis oder Fehlergrund |
| `lib/core/src/http_client.h` | besitzt die eine laufende Anfrage, auch wenn ihr Auftraggeber verschwindet |
| `lib/core/src/provider.h` | Schnittstelle für Datenquellen, `binable.cpp` ist die erste |
| `lib/core/src/setup.h` | Ablauf und Prüfungen der Einrichtung, ohne Bildschirme |
| `lib/core/src/wifi_attempt.h` | was die Ablehnungen eines Routers bedeuten |
| `lib/core/src/phone_setup.h` | Einrichtung per Handy: Hotspot öffnen, Anfragen annehmen, wieder schließen |
| `lib/core/src/web_setup.h` | Einrichtung als Webseite: Anfragen, Antworten und Schutz vor fremden Seiten |
| `lib/core/src/web_settings.h` | Einstellungen als Webseite im Heimnetz |
| `lib/core/src/web_login.h` | PIN, Wartezeiten und Anmeldungen |
| `lib/core/src/web_answers.h` | was beide Webseiten gemeinsam haben, auch die Prüfung der Herkunft |
| `lib/core/src/firmware_update.h` | Update: Prüfung der Datei, Ablauf und Probezeit |
| `lib/core/src/web` | die Seiten selbst |
| `lib/core/src/setup_screen.cpp` | Bildschirme für Sprache, WLAN und Handy, Bausteine in `setup_pages.h` |
| `lib/core/src/address_screen.cpp` | Bildschirme für die Adresse |
| `lib/core/src/settings_screen.cpp` | Einstellungen am Display: Name, IP-Adresse, PIN, WLAN und Zurücksetzen |
| `lib/core/src/update_screen.cpp` | Fortschritt, solange eine neue Firmware ankommt |
| `lib/core/src/tiles.cpp` | lange Listen als ein einziges Objekt, spart Speicher |
| `lib/core/src/countries.cpp` | Länder mit Zeitzonen und Form der Postleitzahl |
| `lib/core/src/street_lookup.cpp` | Vorschläge für Orte und Straßen von OpenPLZ |
| `lib/core/src/improv.h` | WLAN-Einrichtung über USB für den Web-Flasher |
| `lib/core/src/text_input.h` | Eingabe einer Textzeile mit Bildschirmtastatur (`keyboard.cpp`) |
| `lib/core/src/locate.h` | wo ein Text oder eine Taste liegt, nur für Tests |
| `lib/core/src/bin_view.cpp` | Farbe, Form und Symbol jeder Abfallart |
| `lib/core/src/reminder_view.cpp` | Ansicht der Rausstell-Phase |
| `lib/core/src/backlight.cpp` | Helligkeit des Displays nach Raumlicht, Beginn und Ende der Nacht |
| `lib/core/src/led_signal.cpp` | Farbe und Pulsieren der LED |
| `lib/core/src/packed_image.cpp` | zeichnet die komprimierten Bilder zeilenweise |
| `lib/core/src/texts.cpp` | alle sichtbaren Texte auf Deutsch und Englisch |
| `lib/web_server` | Webserver, Namensdienst des Hotspots und `tonnenticker.local`, für Board und PC dieselben |
| `lib/pending_reset` | bringt ein begonnenes Zurücksetzen zu Ende, auch wenn der Speicher Fehler meldet |
| `lib/pc_platform` | Plattform für Simulator und Tests |
| `src/device` | Plattform für das Board, Pins und Treiber in `board.h` |
| `src/device/https_request.cpp` | HTTPS-Abruf im Hintergrund |
| `src/device/network_clock.cpp` | Uhrzeit aus dem Internet (NTP) |
| `src/device/wifi_connection.cpp` | WLANs suchen, ausprobieren, verbinden, Zugangsdaten |
| `src/device/factory_reset.cpp` | Marke und Löschen im Flash für das Zurücksetzen |
| `src/device/firmware_slot.cpp` | die beiden Firmware-Bereiche, Rückkehr zur vorherigen |
| `src/device/dev_console.cpp` | Testfunktionen per USB, nur in der Entwicklerversion |
| `src/simulator` | Simulator mit Webseite |
| `web` | Seite des Web-Flashers, zusammengestellt von `scripts/build_flasher.py` |
| `include/lv_conf.h` | LVGL-Einstellungen, für PC und Board dieselben |

- Der Kern bekommt die Uhrzeit in UTC und rechnet selbst in lokale Zeit um.
- Er zeichnet immer im Querformat mit 320×240 Pixeln in RGB565.
- Die Einrichtung kennt nur einen Zustand, den `Setup` verwaltet. Anzeige, Web-Flasher und die Seite für das Handy rufen dieselben Funktionen auf. Jeder fertige Schritt ist gespeichert, nach einem Neustart geht es beim ersten fehlenden weiter.
- WLAN-Daten werden erst gespeichert, wenn die Verbindung klappt. Router melden ein falsches Passwort nicht. Das Gerät schließt darauf, wenn bis zum Ende des Versuchs, also nach drei Fehlern oder 30 Sekunden, mindestens eine Abweisung dabei war. Eine einzelne kommt auch mit richtigem Passwort vor, deshalb versucht es das Gerät so lange weiter. Hat der Router das Gerät dabei auch nur einmal hereingelassen, war das Passwort richtig, selbst wenn es nie eine Adresse bekam, siehe `wifi_attempt.h`.
- Auf dem Display ist immer nur eine von vier Ansichten: Einrichtung, Einstellungen, Hauptansicht oder der Fortschritt eines Updates. Die Hauptansicht gibt ihre Objekte so lange frei und behält nur die Termine.
- Einen Wert im NVS zu löschen, markiert ihn nur, die Bytes bleiben im Flash. Das Zurücksetzen schreibt deshalb eine Marke in den Bereich `reset` und startet neu. Findet der Start die Marke, löscht er das ganze NVS und zuletzt die Marke. Ist sie nicht lesbar, versucht er es jede Sekunde wieder und öffnet den Speicher so lange nicht. Er löscht dann nichts, startet nicht neu und zeigt nach fünf Sekunden einen Hinweis. Neue Daten gehören ins NVS oder müssen in `factory_reset.cpp` mitgelöscht werden.
- Für Speicherabbilder nach einem Absturz gibt es absichtlich keinen Bereich in `partitions.csv`. Sie enthielten Zugangsdaten.
- Die Straßensuche ist nur eine Hilfe. Sie gibt nach acht Sekunden auf und hält nie die Eingabe auf. Eine Anfrage, die das Gerät schon gestellt hat, muss trotzdem erst enden, bevor die nächste beginnt.
- Die Termine aus der Prüfung der Adresse werden gleich gespeichert, ein zweiter Abruf entfällt.
- Die Zeitzonen stammen aus der letzten Zeile der Dateien in der [Zeitzonen-Datenbank](https://www.iana.org/time-zones). Ändert ein Land seine Regeln, muss `countries.cpp` angepasst werden. `scripts/check_time_zones.py` vergleicht beides.
- Eine neue Adresse löscht zuerst Termine, Abrufzeit und „erledigt“ der alten und wird dann samt Zeitzone in einem Stück gespeichert. So passt auch nach einem Stromausfall mittendrin alles zusammen. `cut_power_after()` und `fail_write()` in `pc_platform.h` prüfen jeden einzelnen Schreibvorgang.
- Einstellungen liegen zusammen unter dem Schlüssel `settings`, eine pro Zeile. Unbekannte und beschädigte Zeilen überspringt das Gerät, so schadet auch eine ältere Firmware nicht.
- Der Lichtsensor zeigt bei Tageslicht und in der Nähe einer Lampe genau 0, weil der Wandler Spannungen unter etwa 0,14 V nicht messen kann. 0 heißt also sehr hell und nicht defekt.
- Der Sensor sieht auch das Display selbst und die LED. In einem schummrigen Raum fiel der Messwert von 790 auf 390, als das Display von der geringsten auf volle Helligkeit ging, und von 580 auf 260 mit weißer LED. Heller macht also noch etwas heller, pendelt sich aber ein. Messungen zählen deshalb nur, solange die LED aus oder fast aus ist, also zwischen zwei Pulsen, auch bei mehreren Farben. Die Helligkeit ändert sich nur, wenn alle Messungen von mindestens vier Sekunden und, solange die LED pulsiert, von mehr als einer Pause in dieselbe Richtung weisen. Helligkeit und Messwerte werden nie gespeichert.
- Eine Berührung beginnt erst, wenn zwei Abfragen hintereinander einen Finger an fast derselben Stelle sehen. Ein einzelner Fehlgriff des Touch-Chips löst also nichts aus und weckt auch das Display nicht.
- Lehnt der Router das Board ab, versucht es `wifi_connection.cpp` viermal nach je 3 Sekunden, danach alle 10 Sekunden, bei offenem Hotspot jede Minute. Nach einer Verbindung zählt es neu. Lässt der Router das Board herein, gibt ihm aber 15 Sekunden lang keine Adresse, meldet es sich ab und versucht es noch einmal, auch während es ein neues WLAN ausprobiert. Bei offenem Hotspot geschieht das höchstens einmal pro Minute. Er liegt dann schon auf dem Kanal des Routers, deshalb stört das verbundene Handys kaum. Direkt nach einem Neustart sind ein bis zwei Ablehnungen trotz richtigem Passwort normal.
- Nur null gelesene Finger beweisen, dass niemand das Display berührt, egal wie lange der Touch-Chip schweigt. Nach 20 Sekunden ohne Antwort lässt die App einen gedrückten Button los, ohne ihn auszulösen, und beachtet Berührungen erst wieder, wenn der Chip null Finger gemeldet hat.
- Hotspot und Heimnetz teilen sich einen Webserver. Solange der Hotspot läuft, gibt es die Seite im Heimnetz nicht.
- `tonnenticker.local` beantwortet `local_name.cpp` statt der Bibliothek des Frameworks. Sie kann viel mehr und bräuchte einen eigenen Task mit Stack.
- Der Webserver blockiert nie und kommt ohne eigenen Task aus. Er bedient höchstens zwei Verbindungen und zwei weitere, die nur auf das Ende eines Abrufs warten, füllt den Sendepuffer nur zur Hälfte, behält von Kopfzeilen nur die nötigen und nimmt höchstens 1 KB Inhalt an. So bleibt der Speicherbedarf auch bei unsinnigen Anfragen klein. Wartet jemand, gibt eine Verbindung nach ihrer Antwort den Platz frei. Für jede Antwort hat ein Client höchstens zehn Sekunden.
- Dateien (`application/octet-stream`) nimmt der Webserver an jeder Größe stückweise an und reicht sie an einen `WebReceiver` weiter, höchstens 4 KB je Durchlauf. So bleiben Display und LED bedienbar, während der Flash löscht und schreibt. Nach zehn Sekunden Stille oder fünf Minuten gibt er auf. Die Antwort auf eine abgelehnte Datei kommt erst, wenn der Browser fertig gesendet hat, sonst meldete er nur eine abgebrochene Verbindung. Dafür liest das Gerät bis zu 30 Sekunden weiter, aber nur bei einer Verbindung zur selben Zeit und nur, solange niemand anderes wartet. Sonst könnten zwei abgelehnte Dateien die Seite blockieren, und das ohne Anmeldung.
- Zertifikate mit elliptischen Kurven zu prüfen, etwa die von OpenPLZ, lastet einen Kern vier bis sechs Sekunden aus. Der Watchdog des Boards wartet deshalb 20 statt 5 Sekunden, sonst startet es mitten in der Einrichtung neu.
- Bilder liegen gepackt im Flash und werden streifenweise gezeichnet. LVGL-Schleifen ins IRAM zu legen, macht das Zeichnen um ein Drittel schneller, aber HTTPS in allen Versuchen um die Hälfte langsamer.
- LVGL läuft ohne Theme. Neue Widgets brauchen deshalb eigene Stile, siehe `widgets.h`.
- Eine Antwort mit einem beschädigten Teil oder mit mehr als etwa 12 KB an Terminen und Namen verwirft der Kern ganz. Das Board bricht einen Abruf nach 30 Sekunden oder 64 KB ab.
- Antworten der Datenquelle liest der Kern stückweise, damit sie nie ganz im Arbeitsspeicher liegen. Gespeichert werden nur die Termine ab heute, als verkürzte binable-Antwort.
- Ein Abruf gilt schon beim Start als Fehlversuch und erst bei Erfolg nicht mehr. So fragt ein Gerät, das dabei abstürzt, nicht nach jedem Neustart sofort wieder an.
- Die Tonnen sind für dieses Projekt gezeichnet, als SVG in `scripts/bin_artwork.mjs`. `scripts/generate_images.sh` macht daraus Masken, die der Kern in jeder Farbe einfärben kann. Auch das braucht Node.js.
- Die Schriften enthalten die lateinischen Zeichen europäischer Sprachen. `scripts/generate_fonts.sh` erzeugt sie neu und braucht dafür Node.js.
- Alle Versionen sind in `platformio.ini`, `requirements.txt` und der CI genau festgelegt.

## Datenschutzprüfung

`scripts/privacy_check.py` sucht nach Zugangsdaten und persönlichen Daten: E-Mail-, MAC- und IP-Adressen, Schlüsseln, WLAN-Daten und deutschen Straßenadressen. Es nennt nur Fundstelle und Regel, nie den Wert. Steckt der Fund im Dateinamen, steht dort stattdessen die Blob-Nummer. Den Namen zeigt `git ls-files -s | grep NUMMER`, im Verlauf `git ls-tree -r COMMIT`.

- **Vor jedem Commit** prüfen die Hooks die vorgemerkten Dateien, die Commit-Nachricht und die eigene Git-Adresse.
- **In der CI** kommen alle Dateien, der gesamte Verlauf und die Metadaten aller Commits dazu. Von Hand: `python3 scripts/privacy_check.py --history`

Die Regeln kennen nur allgemeine Muster. Eigene Begriffe wie Straße oder WLAN-Namen findet die Prüfung, wenn sie in `.git/private-terms.txt` stehen, einer pro Zeile. Diese Datei gelangt nie ins Repository. Für die CI lassen sie sich als Secret `PRIVATE_TERMS` hinterlegen.

Bei einem Fehlalarm gehört der Wert in `scripts/public_examples.txt`, aber nur, wenn er wirklich öffentlich ist. Erfundene Passwörter gelten als harmlos, wenn sie `test` oder `example` enthalten. Bilder prüft das Skript nicht, sie muss man selbst ansehen.
