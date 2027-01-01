# Planung

Was das Gerät kann und warum es sich so verhält. Die Bedienung erklärt das [README](../README.md). Die Begriffe stehen im [Glossar](../GLOSSARY.md).

## Ziel

Ein Gerät, das einmal geflasht und ohne Programmierkenntnisse eingerichtet wird. Danach zeigt es die nächsten **Abholungen** an einer Adresse und erinnert rechtzeitig daran, die **Tonnen** rauszustellen.

## Hardware

Unterstützt wird zunächst nur das ESP32-2432S024C (Guition/Sunton).

| Baustein | Angabe | Herkunft |
|---|---|---|
| Chip | ESP32-D0WD-V3, Revision 3.1 | am Gerät ausgelesen |
| Flash | 4 MB | am Gerät ausgelesen |
| USB-Seriell | CH340 | am Gerät ausgelesen |
| Display | 2,4", 240×320, ILI9341 (SPI: MOSI 13, MISO 12, SCLK 14, CS 15, DC 2) | Kennung und Bildspeicher ausgelesen |
| Hintergrundbeleuchtung | GPIO 27 | am Lichtsensor gemessen |
| Touch | kapazitiv, CST820 (I²C: SDA 33, SCL 32, RST 25, INT 21) | Kennung ausgelesen, RST und INT nicht einzeln geprüft |
| RGB-LED | drei PWM-Pins: 4, 16, 17, leuchtet bei LOW, kein NeoPixel | am Lichtsensor gemessen |
| Lichtsensor | GPIO 34, kleinerer Wert heißt heller | gemessen |

Noch nicht bestätigt, weil es nur ein Mensch sehen kann: Farbreihenfolge und Invertierung des Displays, Ausrichtung von Bild und Touch sowie die Zuordnung der LED-Farben (Rot 4, Grün 16, Blau 17). Dafür gilt bis zur [Abnahme](abnahme.md) die Angabe aus der Community: [platformio-espressif32-sunton](https://github.com/rzeldent/platformio-espressif32-sunton/blob/main/esp32-2432S024C.json).

Pins und Treiber stehen in einer eigenen Board-Definition. Weitere Boards kommen erst dazu, wenn sie jemand testen kann.

## Verhalten

### Anzeige

- Querformat (320×240), um 180° drehbar.
- Oben groß die nächste **Abholung** mit farbigen **Tonnen**, Namen und Tag, zum Beispiel „Morgen, Mittwoch“. Darunter die drei folgenden als kleine Karten.
- In der **Rausstell-Phase** füllt die nächste **Abholung** fast den ganzen Bildschirm, auf Orange statt Hellblau, mit „Heute rausstellen“, dem Tag der **Abholung** („Abholung morgen, Mi 6. Januar“) und dem Button „Abholung erledigt“. Die folgenden schrumpfen auf eine Zeile. Wird sie zu eng, entfällt die letzte.
- Name und Symbol stehen immer neben der Farbe. Nur in dieser Zeile steht das Symbol allein.

### Rausstell-Phase

- Sie beginnt am Vortag um 15 Uhr und endet am Tag der **Abholung** um 12 Uhr. Beide Zeiten sind einstellbar.
- „Abholung erledigt“ beendet Hervorhebung und LED-Signal. Die **Abholung** bleibt bis Mitternacht ihres Tages mit Häkchen sichtbar. Erneutes Tippen auf „Erledigt“ nimmt es zurück. Auch nach Ende der Phase lässt sich beides noch ändern.
- Beginnt die Phase der folgenden **Abholung**, rückt diese nach vorn. Die heutige bleibt bis Mitternacht klein darunter stehen und lässt sich dort antippen.
- Ans Reinholen wird nicht gesondert erinnert.

### LED

- In der **Rausstell-Phase** pulsiert sie sanft in der Farbe der **Tonne**, bei mehreren im Wechsel. Schwarz und Grau werden weiß dargestellt, die übrigen Farben kräftiger als auf dem Display.
- Sonst und nach „erledigt“ ist sie aus. Fehler erscheinen nur auf dem Display.
- Die Helligkeit ist einstellbar, Standard sind 100 %.

### Farben

- Standard: Restmüll schwarz, Bio grün, Papier blau, Wertstoff gelb.
- Farben sind in der Weboberfläche einstellbar. Nicht benötigte **Abfallarten** lassen sich ausblenden.

### Helligkeit und Nachtmodus

- Der Lichtsensor regelt die Helligkeit, von voll in einem beleuchteten Raum bis etwa ein Achtel im Dunkeln. Sie ändert sich nur, wenn das Licht mehrere Sekunden lang deutlich anders ist, und dann langsam. Schatten, Rauschen und die pulsierende LED bewirken nichts.
- Wer das abschaltet, wählt eine feste Helligkeit von 10 bis 100 %. Weniger geht nicht, sonst ließe sich die PIN für die Weboberfläche nicht mehr lesen. Die Helligkeit der LED ist davon unabhängig.
- Der Nachtmodus ist **standardmäßig aus**. Display und LED arbeiten also auch nachts normal.
- Wer ihn einschaltet, bekommt von 22 bis 6 Uhr ein dunkles Display und eine dunkle LED, auch in der **Rausstell-Phase**. Die Zeiten sind einstellbar und gelten nach der Uhr an der Wand, auch bei der Zeitumstellung. Sind beide gleich oder ist die Uhrzeit unbekannt, bleibt es hell.
- Antippen weckt das Display und löst sonst nichts aus, egal wie lange der Finger bleibt oder ob er zweimal tippt. Es wird 30 Sekunden nach der letzten Berührung wieder dunkel. Die LED bleibt dabei aus.
- Einstellungen und Einrichtung bleiben auch nachts an, solange jemand damit arbeitet, ob am Display oder am Handy: bis fünf Minuten nach der letzten Eingabe. Änderungen in der Weboberfläche halten ein helles Display an, wecken ein dunkles aber nicht, denn daneben schläft vielleicht jemand. Nur ein Update der Firmware macht es hell, weil dabei der Stecker drin bleiben muss.

### Drehung

- In der Weboberfläche lässt sich das Bild um 180° drehen, damit das Kabel zur passenden Seite herauskommt. Touch dreht sich mit. Das gilt sofort und bleibt nach einem Neustart.

### Ausfälle und Jahreswechsel

- Die Termine werden einmal täglich zu einem je Gerät zufälligen Zeitpunkt abgerufen und gespeichert. Sie überstehen einen Neustart ohne Internet.
- Fehlversuche wiederholt das Gerät nach 5 Minuten, dann in wachsendem Abstand bis höchstens 6 Stunden. Nennt der Server eine Wartezeit, gilt diese, höchstens aber 7 Tage. Sonst könnte eine einzige fehlerhafte Angabe den Abruf monatelang blockieren.
- Eine fehlerhafte Antwort oder eine ohne künftige Termine ersetzt keine vorhandenen künftigen Termine.
- Klappt der Abruf drei Tage lang nicht, steht anstelle der letzten kleinen Karte „Zuletzt aktualisiert am 4. Januar“. In der **Rausstell-Phase** entfällt der Hinweis.
- Nach einem Stromausfall ohne Internet kennt das Gerät die Uhrzeit nicht. Es zeigt dann die gespeicherten **Abholungen** ab dem zuletzt bekannten Tag mit „Uhrzeit noch unbekannt“, ohne „Heute“, „Morgen“ und **Rausstell-Phase**.
- Ist das WLAN zehn Minuten lang weg, ersetzt „WLAN getrennt“ eine kleine Karte. Antippen führt ohne Neustart zur Auswahl eines anderen WLANs. Von selbst wechselt das Gerät nicht dorthin, denn das WLAN kann zurückkommen. In der **Rausstell-Phase** entfällt der Hinweis.
- Gibt es keine künftigen Termine, steht dort „Noch keine neuen Termine veröffentlicht“.

## Einrichtung

Zuerst wählt man Deutsch oder Englisch. Danach führen drei Wege zum Ziel:

1. **Am Display:** WLAN aus einer Liste wählen, Passwort und Adresse eingeben.
2. **Per Handy:** Ein QR-Code führt zum Hotspot des Geräts, dessen Einrichtungsseite sich möglichst automatisch öffnet.
3. **Im Web-Flasher:** Das WLAN lässt sich direkt nach dem Flashen im Browser eintragen.

### WLAN

- Die Liste zeigt jedes Netz einmal, das stärkste zuerst. Versteckte Netze trägt man von Hand ein.
- Nach einem Fehlschlag steht da, ob das Passwort vermutlich falsch, das Netz nicht erreichbar oder die Verbindung aus anderem Grund gescheitert ist. Das eingegebene Passwort bleibt zum Korrigieren stehen.
- Beim Wechsel des WLANs bleibt das alte gespeichert, bis das neue funktioniert.

### Hotspot

- „Per Handy einrichten“ steht oben in der Liste der WLANs. Das Gerät öffnet dann das WLAN `Tonnenticker` (WPA2) und zeigt QR-Code, Passwort und die Adresse der Seite.
- Das Passwort hat zehn zufällige Zeichen ohne verwechselbare wie `l` und `1`. Jedes Gerät würfelt sein eigenes und behält es.
- Die Seite öffnet sich über die Hotspot-Erkennung des Handys, sonst unter `http://4.3.2.1`. Sie kommt auf Deutsch und Englisch ohne Inhalte aus dem Internet aus.
- `4.3.2.1` ist absichtlich keine private Adresse: Manche Android-Geräte bieten die Seite eines Hotspots sonst nicht an. Solange der Hotspot läuft, erreicht das Gerät die Rechner im Internet mit solchen Adressen nicht.
- Im Internet gehört diese Adresse jemand anderem. Verlässt das Handy den Hotspot, während die Seite offen ist, könnte es über mobile Daten dorthin senden. Deshalb denkt sich das Gerät bei jedem Öffnen des Hotspots eine zufällige Kennung aus. Unmittelbar vor jedem Absenden fragt die Seite sie frisch ab und sendet nur, wenn sie stimmt. Ohne Kontakt sind die Formulare gesperrt, das Eingetippte bleibt stehen und nichts geht später von selbst hinaus. Kennt die Seite die Kennung nicht wieder, beginnt sie von vorn. Fehlermeldungen und Weiterleitungen gelten nie als Antwort des Geräts.
- Es bleibt eine winzige Lücke: Wechselt das Handy genau in den Millisekunden zwischen Abfrage und Absenden das Netz, können WLAN-Passwort oder Adresse unverschlüsselt an die fremde Adresse gehen. HTTPS würde das verhindern, aber für einen Hotspot gibt es kein Zertifikat, dem Handys ohne Warnung vertrauen.
- Beim Verbinden mit dem WLAN kann der Hotspot den Kanal wechseln und das Handy kurz trennen. Das Display zeigt deshalb jeden Schritt und jedes Ergebnis mit, die Seite findet von selbst zurück.
- Am Display lässt sich jederzeit weitermachen, das schließt den Hotspot. Nach der Einrichtung schaltet er sich ab, sobald eine Seite das Ende angezeigt hat, spätestens nach einer Minute oder wenn jemand am Display die Einstellungen öffnet.
- Lässt sich der Hotspot nicht öffnen, steht das am Display, mit „Nochmal“ und „Am Display weiter“.
- Mehrere Handys gleichzeitig sehen denselben Stand. Versucht ein anderes Handy ein anderes WLAN, wird ein schon eingetipptes Passwort verworfen. „Trotzdem speichern“ gibt es nur dort, wo genau die geprüfte Adresse im Formular steht.
- Die Seite ist nur im Hotspot erreichbar, nicht aus dem Heimnetz. Andere Webseiten können nichts ändern: Das Gerät prüft Host, Herkunft und Art jeder Anfrage.

### Adresse

- Möglich sind alle Länder, die binable unterstützt.
- In Deutschland, Österreich, der Schweiz und Liechtenstein schlägt [OpenPLZ](https://www.openplzapi.org) nach Eingabe der Postleitzahl Ort und Straßen vor. Gibt es nur einen Ort, wird er ohne Nachfrage übernommen. Die Eingabe von Hand geht immer, auch wenn die Suche langsam oder nicht erreichbar ist.
- Die Zeitzone folgt dem Land. Hat ein Land mehrere, wählt man sie aus.
- Gespeichert wird die Adresse erst, wenn binable dafür Termine liefert. Sonst steht da, woran es liegt, und jede Angabe lässt sich einzeln korrigieren.
- Kennt binable den Ort, hat aber noch keine Termine, zum Beispiel zum Jahreswechsel, lässt sich die Adresse trotzdem speichern. Das Gerät fragt dann täglich nach.

### Einstellungen am Display

- Antippen einer freien Stelle der Hauptansicht öffnet die Einstellungen. Das Zahnrad oben rechts weist darauf hin. Fehlen noch Termine, gibt es dafür einen Button.
- „WLAN ändern“ führt zur bekannten WLAN-Auswahl, auch per Handy. Adresse, Termine und alle Einstellungen bleiben. Das alte WLAN bleibt gespeichert, bis das neue funktioniert.
- Ohne Berührung kehrt die Hauptansicht zurück: nach zwei Minuten, bei WLAN-Auswahl und Adresse nach fünf. Kommen Termine an, während eine andere Seite offen ist, bleibt die Seite stehen, und die LED erinnert schon.

### Werkseinstellungen

- Das Zurücksetzen löscht alles: WLAN, Adresse, Termine, Einstellungen, API-Key und das Passwort des Hotspots. Danach beginnt die Ersteinrichtung.
- Zur Bestätigung hält man einen Button drei Sekunden lang, bis dort „Jetzt loslassen“ steht. Erst das Loslassen auf dem Button löscht. Wer den Finger vorher wegzieht oder nur tippt, löscht nichts. Ein Touch-Chip, der hängt oder zwischendurch nicht antwortet, ebenso wenig.
- Die Daten sind auch im Speicherchip nicht mehr zu finden, denn das Gerät löscht den ganzen Bereich statt einzelner Werte. Fällt dabei der Strom aus, löscht es beim nächsten Start weiter, bevor es irgendetwas liest. Lässt sich der Speicher dabei nicht lesen, startet das Gerät nicht mit halben Daten, sondern bittet am Display darum, den Stecker neu einzustecken.
- Die Firmware bleibt, wie sie ist. Nur wer in der ersten halben Minute nach einem [Update](#weboberfläche) zurücksetzt, bekommt dabei auch die vorherige Version zurück, denn jeder Neustart in der Probezeit führt zu ihr.

### Weboberfläche

- Sie bleibt im Heimnetz unter `http://tonnenticker.local` erreichbar, sonst unter der IP-Adresse. Beides steht am Display in den [Einstellungen](#einstellungen-am-display).
- Einstellbar sind Adresse, Sprache, **Rausstell-Phase**, Helligkeit von Display und LED, Nachtmodus, Drehung, Farbe und Sichtbarkeit jeder **Abfallart** und der API-Key. Alles gilt sofort und übersteht einen Neustart. Bei einer Abfallart, die das Gerät nicht kennt, gelten Farbe und Sichtbarkeit für alle unbekannten zusammen.
- Eine neue Adresse und ein neuer API-Key ersetzen die bisherigen erst, wenn binable sie angenommen hat. Lehnt binable einen gespeicherten Key später ab, steht das ebenfalls auf der Seite.
- WLAN-Passwort und API-Key gibt sie nie wieder aus, nur ob ein Key eingetragen ist.

Zugang:

- Ohne PIN verrät die Seite nichts über den Haushalt, auch nicht Adresse, Termine oder Sprache. Nur dass hier ein Tonnenticker steht, welche Version läuft und ob ein Update gescheitert ist, ist zu erkennen.
- Die PIN hat sechs zufällige Ziffern und steht nur am Display. Jeder Besuch der Einstellungen bringt eine neue. Sie gilt für eine einzige Anmeldung und höchstens zehn Minuten.
- Nach einer falschen PIN muss dieser Rechner 2 Sekunden warten, dann 4, 8, 16, 32 und immer 60, auch mit neuen Verbindungen. Andere dürfen weiter. Nach Fehlversuchen von 32 Rechnern hilft nur noch eine neue PIN, das steht dann auch dort. Eine neue PIN am Display hebt alle Wartezeiten auf, niemand sperrt sich also aus.
- Die Anmeldung gilt eine Stunde in diesem Browser-Tab, für höchstens zwei Geräte gleichzeitig, und endet mit einem Neustart.
- Fremde Webseiten können nichts lesen oder ändern: Das Gerät antwortet nur unter seinem eigenen Namen oder seiner IP-Adresse, prüft die Herkunft jeder Anfrage und verwendet keine Cookies. Es nimmt nur Anfragen aus dem eigenen Netz an.
- **Die Verbindung ist nicht verschlüsselt.** Für ein Gerät im Heimnetz gibt es kein Zertifikat, dem Browser ohne Warnung vertrauen. Wer im selben WLAN den Funkverkehr mitlesen oder umleiten kann, sieht auch Adresse, PIN und einen gerade eingetippten API-Key und könnte eine laufende Anmeldung mitbenutzen. Das WLAN-Passwort geht hier nie über die Leitung. Die Seite rät deshalb zu einem WLAN, dem man vertraut.

Update:

- Eine neue Firmware kommt als Datei `tonnenticker-….bin` aus dem Release über die Weboberfläche ins Gerät. Dafür gelten Anmeldung und Prüfung der Herkunft wie bei jeder anderen Änderung. Endet die Anmeldung während der Übertragung, durch Abmelden oder nach einer Stunde, bricht das Update mit einer Meldung ab.
- Browser und Display zeigen den Fortschritt. Danach startet das Gerät neu. Die Seite findet es von selbst wieder und sagt, welche Version läuft. Geht die Antwort des Geräts verloren, sagt sie, dass das Ergebnis noch offen ist, und urteilt erst nach dem Neustart. Die Version steht auch auf der Anmeldeseite und am Display in den Einstellungen.
- WLAN, Einstellungen, Termine und „erledigt“ bleiben erhalten. Auch eine ältere Version lässt sich installieren, siehe [Release](release.md#ältere-versionen).
- Angenommen wird nur eine vollständige Firmware des Tonnentickers für genau dieses Board. Falsche Dateien erkennt das Gerät am Anfang, bevor es etwas schreibt. Zuletzt prüft es die ganze Datei so, wie sie im Flash steht. Bis dahin ändert sich an der laufenden Firmware nichts, auch nicht bei einem Abbruch oder Stromausfall.
- **Die Dateien sind nicht signiert.** Die Prüfungen schützen vor Versehen und Übertragungsfehlern, nicht vor Absicht: Wer die PIN vom Display oder das USB-Kabel hat, kann jede Firmware installieren, auch eine manipulierte. Dateien deshalb nur aus dem Release auf GitHub nehmen.
- Eine neue Firmware läuft zuerst auf Probe, siehe [ADR 0004](adr/0004-neue-firmware-auf-probe.md). Stürzt sie in der ersten halben Minute ab, hängt sie oder fehlt die Weboberfläche, läuft wieder die vorherige. Auch wer in dieser Zeit den Stecker zieht, bekommt sie zurück.
- Während eines Updates nimmt das Gerät keine anderen Änderungen an, auch kein anderes WLAN über USB, und ruft nichts ab. Läuft gerade ein Abruf, wartet die Datei. Ist am Display die Frage nach den Werkseinstellungen offen, beginnt kein Update.

Name im Netz:

- Ist `tonnenticker.local` schon vergeben, zum Beispiel an ein zweites Gerät, heißt dieses `tonnenticker-2.local`, dann `-3` bis `-9`. Es behält die Nummer nach einem Neustart. Am Display steht der richtige Name.
- Manche Router, Gastnetze und VPNs leiten solche Namen nicht weiter. Dann hilft die IP-Adresse.

## Technik

- PlatformIO, Arduino-Framework, LovyanGFX und LVGL, siehe [ADR 0001](adr/0001-arduino-lvgl-lovyangfx.md).
- Die Oberfläche läuft auch als Simulator am PC.
- binable ist die erste **Datenquelle** und sitzt hinter einer eigenen Schnittstelle, damit weitere folgen können.
- Ein API-Key ist optional. Die Firmware enthält keinen, man kann einen eigenen eintragen.
- Texte liegen für Übersetzungen an einer zentralen Stelle, siehe [CONTRIBUTING.md](../CONTRIBUTING.md#eine-sprache).
- Der Speicher ist knapp, deshalb messen die Tests am Board den Verbrauch.

### Beobachtungen zur binable-API

- `POST /api/fetch` antwortet ohne Key. Beobachtet wurde `x-ratelimit-limit: 12`, der Zeitraum ist nicht dokumentiert. `x-ratelimit-reset` nennt auch bei Erfolg einen Zeitpunkt, jede Anfrage schob ihn um 30 Minuten hinaus.
- Fehler laut [Dokumentation](https://binable.app/api/docs): 400 Adresse ungültig oder kein Anbieter, 401 API-Key falsch, 404 Anbieter ohne Termine für die Adresse, 429 Limit überschritten. Manche Anbieter antworten auch mit 200 und lauter leeren Listen.
- Der API-Key geht als `Authorization: ApiKey …` mit.
- Die Termine stehen in der Antwort unter `collections`. Das OpenAPI-Schema beschreibt sie nur auf oberster Ebene.
- Es gibt 14 **Abfallarten**. Nicht genutzte kommen mit leerer Terminliste.
- Termine fürs Folgejahr können Ende Dezember noch fehlen.

### Beobachtungen zu OpenPLZ

- Suchbegriffe sind reguläre Ausdrücke ohne Unterscheidung von Groß- und Kleinschreibung, eine Seite hat höchstens 50 Einträge.
- Straßen in Deutschland sind abgekürzt („Marktstr.“). Das Gerät schreibt sie aus. binable versteht beides.
- Orte in Österreich tragen den Bezirk im Namen („Graz, 01.Bez.:Innere Stadt“), einzelne in der Schweiz eine Nummer („Lausanne 25“). Beides lässt das Gerät weg.

### Updates und Veröffentlichung

- Updates kommen per Datei-Upload in der Weboberfläche oder über den Web-Flasher. Die Einstellungen bleiben erhalten, siehe [ADR 0002](adr/0002-zwei-firmware-bereiche.md).
- Der Web-Flasher läuft über GitHub Pages in Chrome oder Edge am Desktop.
- Die Flasher-Seite geht erst nach der Abnahme online, siehe [Release](release.md). Lizenz: MIT.

## Datenschutz

Welche Daten wohin gehen und was auf dem Gerät liegt, steht unter [Datenschutz](datenschutz.md). Dazu kommt:

- Keine persönlichen Daten im Repository: keine Adressen, WLAN-Daten, API-Keys oder privaten E-Mail-Adressen. Eine Prüfung vor jedem Commit und in der CI sichert das ab.
- Getestet wird mit öffentlichen Adressen, zum Beispiel von Rathäusern.

## Kontrolle

- Die Entwicklerversion kann per USB Screenshots liefern und Berührungen simulieren. In der veröffentlichten Firmware fehlen beide Funktionen, siehe [ADR 0003](adr/0003-testfunktionen-nur-in-entwicklerversion.md).
- Echte Farben, Blickwinkel, Touch-Genauigkeit und LED prüft am Ende ein Mensch anhand der [Abnahme-Checkliste](abnahme.md).

## Nicht im ersten Umfang

- Weitere **Datenquellen** und Boards
- Automatische Updates
- Weitere Sprachen neben Deutsch und Englisch
- Erinnerung ans Reinholen
