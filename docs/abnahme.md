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

## Einrichtung per Handy

Ein Handy konnte bisher niemand testen, nur Seite und Ablauf mit einem Browser am PC. Bitte mit einem iPhone und einem Android-Handy ausprobieren, möglichst auch mit einem Samsung. Vorbereitung wie bei der Bildschirmtastatur, dann „Per Handy einrichten“ antippen:

- [ ] Die Kamera liest den QR-Code und bietet an, dem WLAN beizutreten.
- [ ] Mit dem abgetippten Passwort klappt es auch.
- [ ] Die Seite öffnet sich von selbst oder über einen Hinweis „Im Netzwerk anmelden“. Sonst geht `http://4.3.2.1` im Browser, auch bei eingeschalteten mobilen Daten.
- [ ] Bleibt das Handy im Hotspot, obwohl er kein Internet hat? Fragt es nach, reicht einmal „Verbunden bleiben“.
- [ ] Ein falsches WLAN-Passwort steht danach auf Handy und Display. Verliert das Handy dabei den Kontakt, kommt es selbst oder mit dem QR-Code zurück.
- [ ] Bei offener Seite das WLAN am Handy ausschalten, mobile Daten bleiben an: Die Seite meldet „Kein Kontakt zum Gerät“, der Knopf zum Absenden ist gesperrt und das Eingetippte steht noch da. Zurück im Hotspot geht es weiter.
- [ ] Mit dem richtigen Passwort geht es zur Adresse. Vorschläge für Ort und Straße erscheinen.
- [ ] Nach „Prüfen“ zeigt das Display die Termine und das Handy „Fertig!“. Danach verschwindet der Hotspot und das Handy kehrt in sein eigenes WLAN zurück.
- [ ] „Am Display weiter“ funktioniert in jedem Schritt.
- [ ] Mit VoiceOver oder TalkBack ist die Seite verständlich, auch Meldungen werden vorgelesen.
- [ ] An einem Windows-Laptop oder in Firefox öffnet sich die Seite ebenfalls.

## Einstellungen und Zurücksetzen

Mit eingerichtetem Gerät:

- [ ] Antippen einer freien Stelle öffnet die Einstellungen. Beim normalen Bedienen passiert das nicht ungewollt, auch nicht neben „Abholung erledigt“.
- [ ] „WLAN ändern“ und zurück: Termine und Verbindung sind noch da.
- [ ] Router für eine Viertelstunde ausschalten: „WLAN getrennt“ erscheint neben den Terminen und verschwindet von selbst, wenn der Router wieder läuft.
- [ ] Ganz zuletzt: Beim Zurücksetzen lässt sich der rote Button gut drei Sekunden halten und füllt sich dabei sichtbar. Dann steht dort „Jetzt loslassen“. Wegziehen löscht nichts, Loslassen schon: Das Gerät fragt nach der Sprache.

## Einstellungen im Heimnetz

Mit einem eingerichteten Gerät und einem Handy oder Rechner im selben WLAN:

- [ ] Das Zahnrad oben rechts ist zu erkennen, stört aber nicht. Ein Tipp darauf oder auf eine freie Stelle öffnet die Einstellungen.
- [ ] `http://tonnenticker.local` öffnet die Seite auf iPhone, Android, Windows und Mac. Wo nicht, geht die angezeigte IP-Adresse.
- [ ] Die PIN lässt sich ablesen und in Ruhe eintippen, danach zeigt das Display wieder die Hauptansicht.
- [ ] Farbe, Uhrzeiten und Helligkeit lassen sich mit den Auswahlfeldern des Handys bequem einstellen.
- [ ] Eine neue Farbe ist auf Display und LED sofort zu sehen und dort als dieselbe zu erkennen.
- [ ] Mit VoiceOver oder TalkBack sind Felder und Meldungen verständlich.
- [ ] Mit einem zweiten Gerät im Netz: Eines heißt `tonnenticker-2.local`, beide sind erreichbar.

## Update über das WLAN

Mit den Dateien aus zwei Releases oder Release-Entwürfen:

- [ ] Die `.bin`-Datei lässt sich am Handy und am Rechner auswählen und installieren. Beide Anzeigen laufen gleichmäßig mit.
- [ ] Danach findet die Seite das Gerät von selbst wieder und nennt die neue Version. Einstellungen und Termine sind da.
- [ ] Den Stecker mitten in der Übertragung ziehen: Das Gerät startet mit der bisherigen Version.
- [ ] Den Stecker ziehen, sobald nach dem Neustart wieder etwas zu sehen ist: Nach dem Einstecken läuft die vorherige Version, und die Seite sagt das.
- [ ] Die ZIP-Datei des Flashers wird mit einer verständlichen Meldung abgelehnt.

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

- [ ] Mit abgedecktem Sensor steigt der Wert deutlich, mit einer Lampe davor sinkt er. Bei hellem Tageslicht ist 0 normal. Bleibt der Wert auch im Dunkeln bei 0, ist der Sensor defekt, das erkennt `test/board_test.py` nicht. Beide Werte und den Wert bei normalem Raumlicht notieren.

Der Rechner kann das Licht im Raum nicht ändern. Echte Messwerte gibt es bisher bei Tageslicht (0), im beleuchteten Raum (50 bis 90) und in einem schummrigen (390 bis 790, je nach Helligkeit des Displays), aber nicht in völliger Dunkelheit:

- [ ] Im dunklen Raum wird das Display nach spätestens zehn Sekunden langsam deutlich dunkler, blendet nicht und bleibt lesbar. `info` nennt dazu `backlight` von 0 bis 255.
  - Es bleibt zu hell: `kDarkRoom` in `lib/core/src/backlight.cpp` auf den im Dunkeln gemessenen Wert senken
  - Zu dunkel oder zu hell am Ende: `kDimmest` ändern
- [ ] Mit Licht wird es wieder hell. Bei Tageslicht und bei normaler Lampe ist es gut lesbar.
  - Bei normaler Lampe zu dunkel: `kLitRoom` erhöhen
- [ ] Bei gleichbleibendem Licht flackert nichts, auch nicht im Dunkeln, während die LED pulsiert.
- [ ] Auch 10 % feste Helligkeit lässt sich im beleuchteten Raum noch lesen.

## Nachtmodus und Drehung

In der Weboberfläche einstellen, der Nachtmodus gilt dann nach 30 Sekunden ohne Berührung:

- [ ] In der Nacht sind Display und LED ganz dunkel, auch kein Schimmer der Beleuchtung.
- [ ] Ein Tipp weckt das Display ohne spürbare Verzögerung und löst nichts aus, auch mitten auf „Abholung erledigt“. Der nächste Tipp wirkt wie gewohnt.
- [ ] 30 Sekunden reichen zum Nachsehen, fünf Minuten zum Eingeben eines Passworts.
- [ ] Um 180° gedreht: Das Bild steht richtig, wenn das Gerät umgedreht ist, und Buttons reagieren dort, wo man sie sieht.

## Web-Flasher

Mit der Seite aus dem Release-Entwurf, siehe [Release](release.md). Dafür `tonnenticker-…-flasher.zip` auf dem Rechner entpacken, an dem das Board direkt steckt, dort `python3 -m http.server` starten und <http://localhost:8000> in Chrome oder Edge öffnen. Über WSL sieht der Browser das Board nicht.

- [ ] „Gerät verbinden“ zeigt das Board in der Auswahl, die Beschreibung auf der Seite passt dazu.
- [ ] Die Installation mit **Erase device** läuft durch. Danach fragt der Browser nach dem WLAN.
- [ ] Das eigene WLAN steht in der Liste und verbindet. Das Display zeigt das ohne Zutun.
- [ ] Ein falsches Passwort führt zu einer Meldung, ein zweiter Versuch klappt.
- [ ] Beim nächsten Release: **Update Tonnenticker** behält WLAN, Sprache und Adresse.
- [ ] In Firefox oder Safari erklärt die Seite, was fehlt, oder die Installation funktioniert dort.
- [ ] Anleitung und Hilfe zum Treiber sind auf Deutsch und Englisch verständlich.
