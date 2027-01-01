# Abnahme-Checkliste

Diese Punkte kann nur ein Mensch am echten Gerät beurteilen. Alles Messbare prüfen die [Tests am Board](entwicklung.md#board-bedienen).

Die Teile 1 bis 5 dauern zusammen etwa eine halbe Stunde. Sie bauen aufeinander auf: Teil 1 und 2 löschen, was auf dem Board gespeichert ist, Teil 5 löscht am Ende noch einmal alles. Teil 6 ist für später und braucht andere Geräte oder Wartezeit.

| Teil | Dauer | Firmware | Was es braucht |
|---|---|---|---|
| [1. Display, Touch und LED](#1-display-touch-und-led) | 10 Minuten | Entwicklerversion | Rechner mit dem Projekt, dunkler Raum, **löscht WLAN, Adresse und Einstellungen** |
| [2. Installieren im Browser](#2-installieren-im-browser) | 6 Minuten | veröffentlichte | Chrome oder Edge, **löscht das Board** |
| [3. Einrichten mit dem Handy](#3-einrichten-mit-dem-handy) | 5 Minuten | veröffentlichte | Handy, eigene Adresse, Abfallkalender |
| [4. Einstellungen im Browser](#4-einstellungen-im-browser) | 6 Minuten | veröffentlichte | Handy oder Rechner im selben WLAN |
| [5. Update und Zurücksetzen](#5-update-und-zurücksetzen) | 5 Minuten | veröffentlichte | zweite Version, **löscht am Ende alles** |
| [6. Wenn mehr Zeit ist](#6-wenn-mehr-zeit-ist) | offen | veröffentlichte | weitere Handys, zweites Gerät |

Stimmt in Teil 1 etwas nicht, nennt die Zeile darunter die Stelle im Code. Ohne Angabe steht sie in `src/device/board.h`. Danach neu bauen und flashen. Alles andere bitte im Ticket notieren.

Fotos und Screenshots vom Gerät zeigen in den Teilen 3 bis 6 Adresse, WLAN oder PIN. Sie gehören nicht in Issues oder ins Repository.

## 1. Display, Touch und LED

**Das löscht WLAN, Adresse, API-Key, Termine, Sprache und alle Einstellungen auf dem Board.** So beginnt die Abnahme immer gleich, auch wenn vorher jemand Farben, Drehung oder Nachtmodus geändert hat. Board per USB an den Rechner mit dem Projekt anschließen, dann:

```sh
pio run -e dev && python3 scripts/board.py flash dev
python3 scripts/board.py forget-wifi
for key in address api_key fetch response done today settings language; do python3 scripts/board.py save $key; done
python3 scripts/board.py log 1 --reset
```

Das Display fragt jetzt nach der Sprache. Klebt noch eine Schutzfolie darauf, jetzt abziehen.

### Testbild

`python3 scripts/board.py pattern` zeigt oben Schwarz mit einem roten Quadrat in der linken Ecke, darunter sechs Farbflächen und unten einen Grauverlauf.

- [ ] Die Flächen sind von links nach rechts Rot, Grün, Blau, Gelb, Weiß, Schwarz.
  - Rot und Blau vertauscht: `config.rgb_order` auf `true`
  - Weiß und Schwarz vertauscht: `config.invert` auf `true`
- [ ] Das rote Quadrat ist oben links, wenn das Gerät wie vorgesehen steht.
  - Es ist unten rechts: `kLandscape` auf `3`
- [ ] Das Bild füllt das Display ohne Rand und Streifen. Der Grauverlauf ist gleichmäßig und ohne deutlichen Farbstich.
- [ ] Auch schräg von der Seite ist alles gut zu erkennen.

### Touch und Tastatur

`python3 scripts/board.py touch-test` zeigt zu jeder Berührung die erkannte Stelle, zum Beispiel `Touch: 12 8`, und nach dem Loslassen die Dauer. Strg+C beendet den Test. Nur hier meldet das Board Berührungen, denn daraus ließe sich ein Passwort ablesen.

- [ ] Oben links ergibt Werte nahe `0 0`, unten rechts nahe `319 239`.
  - Gedreht oder gespiegelt: `config.offset_rotation` beim Touch ändern, `2` dreht um 180°, ab `4` ist gespiegelt
- [ ] Jedes Antippen erscheint genau einmal. Ohne Berührung erscheint nichts, auch nicht nach einer Minute.

Danach `python3 scripts/board.py log 1 --reset`, „Deutsch“ antippen und ein WLAN mit Schloss auswählen:

- [ ] Die Liste der WLANs lässt sich flüssig schieben, ohne versehentlich ein Netz zu öffnen.
- [ ] Ein erfundenes Passwort mit Großbuchstaben, Ziffern und Sonderzeichen lässt sich ohne viele Fehler tippen, auch mit den Tasten am Rand. Das Zeichen über dem Finger ist dabei zu sehen.

### LED

- [ ] `python3 scripts/board.py led 255 0 0` leuchtet rot, `led 0 255 0` grün, `led 0 0 255` blau.
  - Farben vertauscht: `kLedRedPin`, `kLedGreenPin` und `kLedBluePin` tauschen
- [ ] `led 255 255 255` wirkt weiß, `led 20 0 0` ist deutlich dunkler als `led 255 0 0` und flackert nicht, `led 0 0 0` ist ganz aus.

### Erinnerung

Zwei Tonnen für den nächsten Tag speichern und die Uhr auf den Vorabend stellen:

```sh
echo '{"typeMap":{},"collections":{"paper":{"dates":["2027-01-06"]},"reusableMaterials":{"dates":["2027-01-06"]}}}' > termine.json
python3 scripts/board.py save response termine.json
python3 scripts/board.py log 3 --reset && python3 scripts/board.py time 1799168400
```

- [ ] Das orange Bild fällt auch von der anderen Seite des Raums auf.
- [ ] Die LED pulsiert weich, abwechselnd blau und gelb. Gelb wirkt weder grün noch orange.
  - Farbstich: `kGreenGain` und `kBlueGain` in `lib/core/src/led_signal.cpp`
- [ ] „Abholung erledigt“ und danach „Erledigt“ lassen sich mit dem Finger sicher treffen. Dabei öffnen sich nie ungewollt die Einstellungen.
- [ ] Das Zahnrad oben rechts ist zu erkennen, stört aber nicht.

### Lichtsensor

`python3 scripts/board.py info` zeigt den Messwert unter `light`. Kleiner heißt heller, bei Tageslicht ist 0 normal.

- [ ] Mit abgedecktem Sensor steigt der Wert deutlich. Beide Werte notieren. Bleibt er auch im Dunkeln bei 0, ist der Sensor defekt.
- [ ] Mit einer Hand auf dem Sensor wird das Display nach spätestens zehn Sekunden langsam dunkler, ohne Hand wieder hell. Es flackert dabei nicht.

Die Erinnerung von eben stehen lassen, damit die LED pulsiert, und das Licht ausschalten. Gemessen ist bisher Tageslicht (0), ein beleuchteter Raum (50 bis 90) und ein schummriger (390 bis 790, je nach Helligkeit des Displays), aber kein wirklich dunkler. `info` nennt dazu den Messwert als `light` und die Helligkeit des Displays als `backlight`, die von 0 bis 255 reicht:

- [ ] Nach spätestens zehn Sekunden wird das Display langsam dunkler. Weder Display noch LED blenden, und das Display bleibt lesbar.
  - Display zu hell: `kDarkRoom` in `lib/core/src/backlight.cpp` auf den im Dunkeln gemessenen Wert senken, am Ende zu hell oder zu dunkel: `kDimmest`
  - LED zu hell: `led_brightness` in `lib/core/src/settings.h` senken
- [ ] Im Dunkeln flackert nichts, auch nicht während die LED pulsiert.
- [ ] Mit Licht wird es wieder hell und ist gut lesbar, bei Tageslicht und bei normaler Lampe.
  - Bei normaler Lampe zu dunkel: `kLitRoom` in `lib/core/src/backlight.cpp` erhöhen

## 2. Installieren im Browser

Mit der Seite aus dem Release-Entwurf, siehe [Release](release.md). `tonnenticker-…-flasher.zip` auf dem Rechner entpacken, an dem das Board direkt steckt. Dort `python3 -m http.server` starten und <http://localhost:8000> in Chrome oder Edge öffnen. Unter WSL gehört das Board vorher zurück an Windows: `usbipd list` nennt seine Nummer, dann `usbipd detach --busid NUMMER`.

- [ ] „Gerät verbinden“ zeigt das Board in der Auswahl. Die Beschreibung auf der Seite passt dazu.
- [ ] Die Installation läuft durch. Erscheint dabei **Erase device**, das Häkchen setzen. Sonst danach noch einmal auf **Install** klicken und **Erase User Data** wählen, denn eine normale Installation behält die Daten.
- [ ] Das Display fragt nach der Sprache, also ist alles gelöscht. Der Browser fragt nach dem WLAN.
- [ ] Das eigene WLAN steht in der Liste. Ein falsches Passwort führt zu einer Meldung, der zweite Versuch mit dem richtigen klappt.
- [ ] Nach „Deutsch“ fragt das Display gleich nach dem Land, denn das WLAN kennt es schon.
- [ ] Die Anleitung auf der Seite war verständlich.

## 3. Einrichten mit dem Handy

Bisher hat das nur ein Browser am PC getestet, nie ein echtes Handy. Das WLAN ist schon eingetragen, das Display fragt nach der Adresse. Mit dem Pfeil oben links zurück zu den WLANs und dort auf „Per Handy einrichten“:

- [ ] Die Kamera liest den QR-Code und bietet an, dem WLAN beizutreten.
- [ ] Die Seite öffnet sich von selbst oder über einen Hinweis „Im Netzwerk anmelden“. Sonst geht `http://4.3.2.1` im Browser.
- [ ] Das Handy bleibt im Hotspot, obwohl er kein Internet hat. Fragt es nach, reicht einmal „Verbunden bleiben“.
- [ ] Die Seite bietet „WLAN behalten“ an, darunter stehen die WLANs der Umgebung. Dort das eigene antippen und ein falsches Passwort eingeben: Der Fehler steht auf Handy und Display. Verliert das Handy dabei den Kontakt, kommt es selbst oder mit dem QR-Code zurück.
- [ ] Mit dem richtigen Passwort geht es zur Adresse. Vorschläge für Ort und Straße erscheinen.
- [ ] Nach „Prüfen“ der **eigenen Adresse** zeigt das Display die Termine und das Handy „Fertig!“. Danach verschwindet der Hotspot, und das Handy kehrt in sein eigenes WLAN zurück.
- [ ] **Die Termine stimmen mit dem Abfallkalender der Gemeinde überein**, mindestens die nächsten vier.

## 4. Einstellungen im Browser

Eine freie Stelle der Hauptansicht antippen und die angezeigte Adresse auf Handy oder Rechner öffnen:

- [ ] `http://tonnenticker.local` öffnet die Seite. Wo nicht, geht die Adresse mit den Zahlen.
- [ ] Die PIN lässt sich ablesen und in Ruhe eintippen. Danach zeigt das Display wieder die Hauptansicht.
- [ ] Farbe, Uhrzeiten und Helligkeit lassen sich mit den Feldern des Handys bequem einstellen.
- [ ] Eine neue Farbe ist auf dem Display sofort zu sehen und dort als dieselbe zu erkennen.
- [ ] Auch 10 % feste Helligkeit lässt sich im beleuchteten Raum noch lesen.
- [ ] „Bild um 180° drehen“: Das Bild steht richtig, wenn das Gerät umgedreht ist, und Buttons reagieren dort, wo man sie sieht.

Nachtmodus einschalten und den Beginn auf die aktuelle Uhrzeit stellen, dann 30 Sekunden nichts berühren:

- [ ] Display und LED werden ganz dunkel, auch ohne Schimmer.
- [ ] Ein Tipp weckt das Display ohne spürbare Verzögerung und löst nichts aus. Der nächste Tipp wirkt wie gewohnt.

## 5. Update und Zurücksetzen

Dafür braucht es eine zweite Version. Gibt es nur einen Entwurf, reicht ein eigener Build, der auf diesem Rechner bleibt: `TONNENTICKER_VERSION=0.0.2 pio run -e release`, die Datei ist `.pio/build/release/firmware.bin`.

- [ ] Die `.bin`-Datei lässt sich im Browser auswählen und installieren. Beide Anzeigen laufen gleichmäßig mit.
- [ ] Danach findet die Seite das Gerät von selbst wieder und nennt die neue Version. Einstellungen und Termine sind da.
- [ ] Die ZIP-Datei des Flashers wird mit einer verständlichen Meldung abgelehnt.
- [ ] Noch ein Update mit der anderen Version, dabei den Stecker mitten in der Übertragung ziehen: Das Gerät startet mit der bisherigen Version.
- [ ] Und noch eines: Den Stecker ziehen, sobald nach dem Neustart wieder etwas zu sehen ist. Nach dem Einstecken läuft die vorherige Version, und die Seite sagt das.

Ganz zuletzt in den Einstellungen am Display „Auf Werkseinstellungen zurücksetzen“ antippen:

- [ ] Der rote Button lässt sich gut drei Sekunden halten und füllt sich dabei sichtbar. Dann steht dort „Jetzt loslassen“.
- [ ] Wegziehen löscht nichts. Loslassen auf dem Button schon: Das Gerät fragt nach der Sprache.
- [ ] Einmal **nur am Display** einrichten, mit WLAN, Passwort und Adresse. Das geht ohne Anleitung und ohne Ärger.

Damit ist die Abnahme fertig. Die Entscheidung über die Veröffentlichung gehört in das Ticket zur Abnahme (#17), die Schritte dafür stehen unter [Release](release.md#freigeben).

## 6. Wenn mehr Zeit ist

### Licht und Alltag

- [ ] 30 Sekunden reichen nachts zum Nachsehen, fünf Minuten zum Eingeben eines Passworts.
- [ ] Router für eine Viertelstunde ausschalten: „WLAN getrennt“ erscheint neben den Terminen und verschwindet von selbst, wenn der Router wieder läuft.
- [ ] „WLAN ändern“ und zurück: Termine und Verbindung sind noch da.
- [ ] Mit einem **eigenen USB-Netzteil** statt am Rechner ein paar Tage laufen lassen: Nichts öffnet sich von selbst, und keine Abholung steht ungefragt auf „Erledigt“. Am Rechner meldete der Touch-Chip in den Tests mehrmals Berührungen, obwohl niemand das Display anfasste, einmal 22 in 50 Sekunden. Sie lagen alle auf einem Streifen quer über die Mitte, und auf dem Display klebte noch die Schutzfolie. Ob es daran lag, ist offen. Kommt so etwas auch am Netzteil vor, bitte Uhrzeit, Netzteil und Kabel im Ticket notieren.

### Andere Handys und Rechner

- [ ] Die Einrichtung klappt mit iPhone und Android, möglichst auch mit einem Samsung, und mit dem abgetippten Passwort statt des QR-Codes.
- [ ] Bei offener Einrichtungsseite das WLAN am Handy ausschalten, mobile Daten bleiben an: Die Seite meldet „Kein Kontakt zum Gerät“, der Knopf zum Absenden ist gesperrt und das Eingetippte steht noch da. Zurück im Hotspot geht es weiter.
- [ ] „Am Display weiter“ funktioniert in jedem Schritt.
- [ ] An einem Windows-Laptop oder in Firefox öffnet sich die Einrichtungsseite ebenfalls.
- [ ] `http://tonnenticker.local` geht auf iPhone, Android, Windows und Mac.
- [ ] Mit VoiceOver oder TalkBack sind beide Seiten verständlich, auch Meldungen werden vorgelesen.
- [ ] Mit einem zweiten Gerät im Netz: Eines heißt `tonnenticker-2.local`, beide sind erreichbar.

### Installationsseite

- [ ] In Firefox oder Safari erklärt die Seite, was fehlt, oder die Installation funktioniert dort.
- [ ] Beim nächsten Release: **Update Tonnenticker** behält WLAN, Sprache und Adresse.
- [ ] Die englische Seite ist verständlich.
