# Abnahme-Checkliste

Diese Punkte kann nur ein Mensch am echten Gerät beurteilen. Alles Messbare prüft `test/board_test.py`.

Vorbereitung: Board per USB anschließen und die Entwicklerversion flashen, siehe [Entwicklung](entwicklung.md#firmware).

Stimmt etwas nicht, die genannte Zeile in `src/device/board.h` ändern und neu flashen.

## Display

`python3 scripts/board.py pattern` zeigt ein Testbild: oben Schwarz mit einem roten Quadrat in der linken Ecke, darunter sechs Farbflächen, unten einen Grauverlauf. `python3 scripts/board.py log 1 --reset` beendet es.

- [ ] Die Flächen sind von links nach rechts Rot, Grün, Blau, Gelb, Weiß, Schwarz.
  - Rot und Blau vertauscht: `config.rgb_order` auf `true`
  - Weiß und Schwarz vertauscht: `config.invert` auf `true`
- [ ] Das rote Quadrat ist oben links, wenn das Gerät wie vorgesehen steht.
  - Es ist unten rechts: `kLandscape` auf `3`
- [ ] Das Bild füllt das Display ohne Rand und ohne Streifen.
- [ ] Der Grauverlauf ist gleichmäßig und ohne deutlichen Farbstich.
- [ ] Schrift und Farben sind auch schräg von der Seite gut erkennbar.

## Touch

`python3 scripts/board.py touch-test` zeigt zu jeder Berührung die erkannte Stelle, zum Beispiel `Touch: 12 8`. Strg+C beendet den Test. Außerhalb davon meldet das Board keine Berührungen, weil sich daraus ein getipptes Passwort ablesen ließe.

- [ ] Oben links ergibt Werte nahe `0 0`, unten rechts nahe `319 239`.
  - Gedreht oder gespiegelt: `config.offset_rotation` beim Touch ändern, `2` dreht um 180°, ab `4` ist gespiegelt
- [ ] Buttons reagieren dort, wo man sie sieht, auch am Rand.
- [ ] Jedes Antippen löst genau einmal aus.

Für die Bildschirmtastatur `python3 scripts/board.py forget-wifi` und `python3 scripts/board.py log 1 --reset` ausführen, dann ein WLAN antippen:

- [ ] Ein Passwort mit Großbuchstaben, Ziffern und Sonderzeichen lässt sich mit dem Finger ohne viele Fehler tippen, auch mit den Tasten am Rand.
- [ ] Das Zeichen über dem Finger ist beim Tippen zu sehen.
- [ ] Die Liste der WLANs lässt sich flüssig schieben, ohne versehentlich ein Netz zu öffnen.

## LED

- [ ] `python3 scripts/board.py led 255 0 0` leuchtet rot, `led 0 255 0` grün, `led 0 0 255` blau.
  - Farben vertauscht: `kLedRedPin`, `kLedGreenPin` und `kLedBluePin` tauschen
- [ ] `led 20 0 0` ist deutlich dunkler als `led 255 0 0` und flackert nicht.
- [ ] `led 255 255 255` wirkt weiß.
- [ ] `led 0 0 0` ist ganz aus.

Für die Rausstell-Phase eine Antwort mit zwei Tonnen speichern und die Uhr auf den Vorabend stellen:

```sh
echo '{"typeMap":{},"collections":{"paper":{"dates":["2027-01-06"]},"reusableMaterials":{"dates":["2027-01-06"]}}}' > termine.json
python3 scripts/board.py save response termine.json
python3 scripts/board.py log 3 --reset && python3 scripts/board.py time 1799168400
```

- [ ] Das orange Bild fällt auch von der anderen Seite des Raums auf.
- [ ] Die LED pulsiert weich, abwechselnd blau und gelb. Gelb wirkt weder grün noch orange.
  - Farbstich: `kGreenGain` und `kBlueGain` in `lib/core/src/led_signal.cpp`
- [ ] Die LED blendet auch im dunklen Raum nicht. Sonst `led_brightness` in `lib/core/src/settings.h` senken.
- [ ] „Abholung erledigt“ und danach „Erledigt“ lassen sich mit dem Finger sicher treffen.

## Lichtsensor

`python3 scripts/board.py info` zeigt den Messwert unter `light`. Kleiner heißt heller.

- [ ] Mit abgedecktem Sensor steigt der Wert deutlich, mit einer Lampe davor sinkt er. Beide Werte und den Wert bei normalem Raumlicht notieren.

## Web-Flasher

Mit der Seite aus dem Release-Entwurf, siehe [Release](release.md). Dafür `tonnenticker-…-flasher.zip` auf dem Rechner entpacken, an dem das Board direkt steckt, dort `python3 -m http.server` starten und <http://localhost:8000> in Chrome oder Edge öffnen. Über WSL sieht der Browser das Board nicht.

- [ ] „Gerät verbinden“ zeigt das Board in der Auswahl, die Beschreibung auf der Seite passt dazu.
- [ ] Die Installation mit **Erase device** läuft durch. Danach fragt der Browser nach dem WLAN.
- [ ] Das eigene WLAN steht in der Liste und verbindet. Das Display zeigt das ohne Zutun.
- [ ] Ein falsches Passwort führt zu einer Meldung, ein zweiter Versuch klappt.
- [ ] Beim nächsten Release: **Update Tonnenticker** behält WLAN, Sprache und Adresse.
- [ ] In Firefox oder Safari erklärt die Seite, was fehlt, oder die Installation funktioniert dort.
- [ ] Anleitung und Hilfe zum Treiber sind auf Deutsch und Englisch verständlich.
