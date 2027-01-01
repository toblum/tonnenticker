# Hilfe

- [Der Computer findet das Board nicht](#der-computer-findet-das-board-nicht)
- [Die Installation schlägt fehl](#die-installation-schlägt-fehl)
- [Das Display bleibt dunkel oder zeigt Unsinn](#das-display-bleibt-dunkel-oder-zeigt-unsinn)
- [Das Display reagiert nicht auf Berührungen](#das-display-reagiert-nicht-auf-berührungen)
- [Etwas öffnet sich von selbst](#etwas-öffnet-sich-von-selbst)
- [Mein WLAN fehlt oder verbindet nicht](#mein-wlan-fehlt-oder-verbindet-nicht)
- [Die Seite am Handy öffnet sich nicht](#die-seite-am-handy-öffnet-sich-nicht)
- [Meine Adresse wird nicht gefunden](#meine-adresse-wird-nicht-gefunden)
- [Es erscheinen keine Termine](#es-erscheinen-keine-termine)
- [tonnenticker.local öffnet sich nicht](#tonnentickerlocal-öffnet-sich-nicht)
- [Die PIN wird nicht angenommen](#die-pin-wird-nicht-angenommen)
- [Ein Update hat nicht geklappt](#ein-update-hat-nicht-geklappt)
- [Ganz von vorn beginnen](#ganz-von-vorn-beginnen)

Ist dein Problem nicht dabei, beschreibe es in einem [Issue](https://github.com/toblum/tonnenticker/issues). Nenne dazu die Version aus den Einstellungen am Display. Issues sind öffentlich, also bitte keine Adresse, keine WLAN-Daten und keine Bilder davon.

## Der Computer findet das Board nicht

In der Auswahl des Browsers fehlt ein Eintrag mit **CH340** oder **USB Serial**:

1. Nimm ein anderes Kabel. Viele Kabel können nur laden und übertragen keine Daten.
2. Probiere einen anderen USB-Anschluss, am besten direkt am Computer.
3. Prüfe den Treiber für den USB-Baustein CH340. Wie das unter Windows, macOS und Linux geht, steht auf der [Installationsseite](https://toblum.github.io/tonnenticker/) unter „Wenn etwas nicht klappt“.

Gibt es gar keine Auswahl, kann der Browser nicht auf USB zugreifen. Nimm Chrome oder Edge an einem Computer. Mit Safari, Handys und Tablets geht es nicht.

## Die Installation schlägt fehl

- Schließe andere Programme, die den Anschluss benutzen, zum Beispiel die Arduino IDE.
- Halte den Knopf **BOOT** auf dem Board gedrückt, während du auf **Install** klickst.
- Bricht die Übertragung mittendrin ab, starte sie einfach noch einmal. Kaputtmachen kannst du damit nichts.
- Meldet das Fenster, dass der Chip nicht passt, ist es ein [anderes Board](../README.md#das-richtige-board).

## Das Display bleibt dunkel oder zeigt Unsinn

- **Tippe einmal auf das Display.** Ist der Nachtmodus an, ist es nachts ganz dunkel.
- **Ziehe den Stecker und stecke ihn wieder ein**, am besten mit einem anderen Netzteil und Kabel.
- **Prüfe die Bezeichnung des Boards.** Die Software passt nur zum ESP32-2432S024C. Bei anderen Boards ist das Display anders angeschlossen.
- **Installiere die Software noch einmal** über die [Installationsseite](https://toblum.github.io/tonnenticker/).

Steht dort „Speicher nicht lesbar“, ziehe den Stecker und stecke ihn neu ein. Kommt die Meldung immer wieder, ist vermutlich der Speicher des Boards defekt.

## Das Display reagiert nicht auf Berührungen

Steht auf deinem Board ein **R** oder **N** am Ende, hat es einen anderen oder keinen Touch. Der Tonnenticker läuft nur auf der Variante mit **C**.

## Etwas öffnet sich von selbst

Öffnen sich die Einstellungen oder steht eine Abholung auf „Erledigt“, obwohl niemand das Display berührt hat? Die Ursache kennen wir noch nicht. Vielleicht stört die Stromversorgung oder etwas auf dem Glas. Einen Versuch wert ist:

1. Klebt noch eine Schutzfolie auf dem Display? Zieh sie ab.
2. Nimm ein anderes Netzteil und ein anderes Kabel.
3. Wische das Display mit einem weichen, trockenen Tuch ab.

Hilft das nicht, schreib bitte ein [Issue](https://github.com/toblum/tonnenticker/issues).

## Mein WLAN fehlt oder verbindet nicht

- **Das Gerät kann nur 2,4 GHz.** Ein WLAN mit nur 5 GHz sieht es nicht. Viele Router bieten beides an, manchmal muss man 2,4 GHz erst einschalten.
- **Versteckte WLANs** stehen nicht in der Liste. Trage den Namen unter „Anderes WLAN eintragen“ ein.
- **„Falsches Passwort“:** Mit dem Auge neben dem Feld siehst du, was du getippt hast. Achte auf Groß- und Kleinschreibung.
- **„Nicht erreichbar“:** Ist der Router an und nah genug? Lade die Liste mit den beiden Pfeilen oben rechts neu.
- **„Keine Verbindung“:** Das WLAN ist da, lässt das Gerät aber nicht hinein. Oft hilft es, den Router neu zu starten. Manche Router lassen nur bekannte Geräte zu.
- **WLANs mit Anmeldeseite oder Benutzernamen**, etwa im Hotel oder in der Firma, funktionieren nicht.

Steht später „WLAN getrennt“ auf dem Display, versucht das Gerät von selbst weiter, sich zu verbinden. Hast du einen neuen Router, tippe auf den Hinweis und wähle das neue WLAN. Adresse und Einstellungen bleiben erhalten.

## Die Seite am Handy öffnet sich nicht

1. Prüfe, ob das Handy mit dem WLAN `Tonnenticker` verbunden ist. Name und Passwort stehen neben dem QR-Code.
2. Fragt das Handy, ob es ohne Internet verbunden bleiben soll, bestätige das. In diesem WLAN gibt es kein Internet.
3. Öffne im Browser `http://4.3.2.1`, mit `http://` davor.
4. Schalte für die Einrichtung die mobilen Daten aus, wenn es immer noch nicht geht.

Steht auf der Seite „Kein Kontakt zum Gerät“, hat das Handy das WLAN gewechselt. Scanne den QR-Code noch einmal. Mit „Am Display weiter“ machst du jederzeit ohne Handy weiter.

## Meine Adresse wird nicht gefunden

- **„Adresse unbekannt“:** Prüfe zuerst die Schreibweise. Stimmt sie, kennt binable deinen Ort wahrscheinlich noch nicht. Probiere die Adresse auf [binable.app](https://binable.app) aus: Was dort nicht geht, geht auch am Gerät nicht.
- **„Keine Termine“:** binable kennt den Ort, hat aber keine Termine für diese Adresse. Stimmt die Hausnummer? Zum Jahreswechsel fehlen oft noch die neuen Termine. Tippe dann auf „Trotzdem speichern“. Das Gerät fragt täglich nach.
- **„Zu viele Anfragen“:** binable begrenzt die Zahl der Anfragen. Warte, so lange es dort steht.
- **„Kein Internet“:** Das WLAN geht, aber binable ist nicht erreichbar. Hat der Router Internet?
- **Keine Vorschläge für Ort oder Straße:** Tippe die Adresse selbst ein. Vorschläge gibt es nur in Deutschland, Österreich, der Schweiz und Liechtenstein, und auch dort fehlt manche Straße.

## Es erscheinen keine Termine

- **„Noch keine neuen Termine veröffentlicht“:** Das kommt vor allem um den Jahreswechsel vor. Neue Termine erscheinen von selbst.
- **„Warte auf die Uhrzeit“ oder „Uhrzeit noch unbekannt“:** Nach dem Einschalten holt das Gerät die Uhrzeit aus dem Internet. Dauert das länger als ein paar Minuten, hat der Router kein Internet oder sperrt Zeitserver (NTP).
- **„Zuletzt aktualisiert am …“:** Der Abruf klappt seit mindestens drei Tagen nicht. Prüfe das Internet. Die gezeigten Termine stimmen weiter, nur neue Verschiebungen fehlen.
- **Eine Tonne fehlt:** Vielleicht ist sie ausgeblendet. Schau in den Einstellungen im Browser unter „Tonnen“ nach.
- **Ein Termin ist falsch:** Vergleiche ihn mit [binable.app](https://binable.app) und dem Kalender deiner Gemeinde. Steht er schon bei binable falsch, kann nur binable ihn ändern.

Die Erinnerung kommt nicht, obwohl die Termine stimmen? Dann steht die Abholung vielleicht schon auf „Erledigt“, oder die Zeiten der Rausstell-Phase sind verstellt.

## tonnenticker.local öffnet sich nicht

1. Tippe die Adresse mit `http://` ein: `http://tonnenticker.local`. Mit `https://` geht es nicht.
2. Nimm die Adresse mit den Zahlen. Sie steht in den Einstellungen am Display unter „oder“.
3. Handy oder Computer müssen im selben WLAN sein wie das Gerät. Ein Gastnetz, ein VPN oder mobile Daten verhindern das oft.
4. Steht am Display ein anderer Name, zum Beispiel `tonnenticker-2.local`, gilt dieser. Das passiert bei mehreren Geräten.

Solange der QR-Code für das Handy zu sehen ist, gibt es diese Seite nicht.

## Die PIN wird nicht angenommen

- Jedes Mal, wenn du die Einstellungen am Display öffnest, gibt es eine neue PIN. Die alte gilt dann nicht mehr.
- Jede PIN gilt für eine Anmeldung und höchstens zehn Minuten.
- Nach einer falschen PIN musst du kurz warten, mit jedem Fehler länger. Mit einer neuen PIN geht es sofort weiter: Schließe die Einstellungen am Display und öffne sie wieder.
- Nach einer Stunde oder einem Neustart endet die Anmeldung, dann fragt die Seite nach einer neuen PIN.

## Ein Update hat nicht geklappt

- **„Das ist keine Firmware-Datei“:** Gebraucht wird `tonnenticker-….bin` aus dem [Release](https://github.com/toblum/tonnenticker/releases), nicht die ZIP-Datei.
- **Die Übertragung bricht ab:** Die bisherige Version läuft weiter. Versuche es noch einmal.
- **Die neue Version startet nicht richtig:** Meist läuft nach höchstens zwei Minuten wieder die vorherige, und die Seite sagt das. Wenn nicht, ziehe den Stecker und stecke ihn wieder ein. Auch wer den Stecker in der ersten halben Minute zieht, bekommt die vorherige zurück.
- **Die neue Version läuft, gefällt dir aber nicht:** Installiere eine ältere Datei aus den Releases auf demselben Weg.
- **Gar nichts geht mehr:** Installiere die Software über USB mit der [Installationsseite](https://toblum.github.io/tonnenticker/). Erscheint dabei **Erase device**, lass das Häkchen weg, dann bleiben die Einstellungen erhalten.

## Ganz von vorn beginnen

Öffne die Einstellungen am Display und tippe auf „Auf Werkseinstellungen zurücksetzen“. Halte den roten Button, bis „Jetzt loslassen“ erscheint, und lass dann los.

Kommst du nicht an die Einstellungen, geht es über USB. Eine normale Installation behält WLAN und Adresse, deshalb braucht es diese Schritte:

1. Installiere die aktuelle Version über die [Installationsseite](https://toblum.github.io/tonnenticker/). Erscheint dabei **Erase device**, setze das Häkchen. Dann ist schon alles gelöscht.
2. Ist **Erase device** nicht erschienen, klicke danach noch einmal auf **Install** und wähle **Erase User Data**. Diesen Eintrag gibt es nur, wenn das Gerät schon die aktuelle Version hat.

Gelöscht ist alles, wenn die Installation mit dem Häkchen oder **Erase User Data** ohne Fehler zu Ende läuft. Funktioniert das Display noch, kannst du es zusätzlich prüfen: Es fragt dann nach der Sprache.

Was dabei alles verschwindet, steht unter [Datenschutz](datenschutz.md#gerät-weitergeben).
