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

`python3 scripts/board.py log` zeigt zu jeder Berührung die erkannte Stelle, zum Beispiel `Touch: 12 8`.

- [ ] Oben links ergibt Werte nahe `0 0`, unten rechts nahe `319 239`.
  - Gedreht oder gespiegelt: `config.offset_rotation` beim Touch ändern, `2` dreht um 180°, ab `4` ist gespiegelt
- [ ] Buttons reagieren dort, wo man sie sieht, auch am Rand.
- [ ] Jedes Antippen löst genau einmal aus.

## LED

- [ ] `python3 scripts/board.py led 255 0 0` leuchtet rot, `led 0 255 0` grün, `led 0 0 255` blau.
  - Farben vertauscht: `kLedRedPin`, `kLedGreenPin` und `kLedBluePin` tauschen
- [ ] `led 20 0 0` ist deutlich dunkler als `led 255 0 0` und flackert nicht.
- [ ] `led 255 255 255` wirkt weiß.
- [ ] `led 0 0 0` ist ganz aus.

## Lichtsensor

`python3 scripts/board.py info` zeigt den Messwert unter `light`. Kleiner heißt heller.

- [ ] Mit abgedecktem Sensor steigt der Wert deutlich, mit einer Lampe davor sinkt er. Beide Werte und den Wert bei normalem Raumlicht notieren.
