# Release und Web-Flasher

Ein Versions-Tag baut alles, veröffentlicht aber nichts. Das Release bleibt ein Entwurf und die Flasher-Seite offline, bis der Maintainer beides freigibt. **Vor der [Abnahme](abnahme.md) (#17) geht die Seite nicht online**, und GitHub Pages bleibt ausgeschaltet. README und Hilfe verweisen schon auf die Seite und die Releases, beides gibt es erst nach der Freigabe.

## Release bauen

1. Alles, was hineinsoll, ist auf `main` und die CI ist grün.
2. Tag setzen: `git tag v1.2.3 && git push origin v1.2.3`. Die Version entspricht genau diesem Muster.
3. Der Workflow [Release](../.github/workflows/release.yml) testet, baut und legt einen Release-Entwurf an, den nur Mitwirkende mit Schreibrecht sehen. Seine Dateien:

| Datei | Zweck |
|---|---|
| `tonnenticker-1.2.3.bin` | Firmware allein, für Updates über das WLAN |
| `tonnenticker-1.2.3-flasher.zip` | die fertige Flasher-Seite samt Firmware |
| `SHA256SUMS` | Prüfsummen |

Veröffentlicht werden nur Dateien aus der CI. Eine selbst gebaute Firmware enthält Pfade des eigenen Rechners samt Benutzernamen. `scripts/build_flasher.py` bricht deshalb ab, wenn es solche Pfade oder private Begriffe (Secret `PRIVATE_TERMS`) findet.

## Vor der Freigabe prüfen

Die veröffentlichte Variante braucht einen eigenen Test, siehe [ADR 0003](adr/0003-testfunktionen-nur-in-entwicklerversion.md). Mit den Dateien aus dem Entwurf:

```sh
gh release download v1.2.3 --dir entwurf
unzip entwurf/tonnenticker-1.2.3-flasher.zip -d entwurf/site
python3 test/flasher_test.py entwurf/site SSID_DATEI PASSWORT_DATEI     # etwa eineinhalb Minuten
```

Das Skript flasht genau die Dateien und Adressen, die auch die Seite verwendet, und richtet das WLAN über USB ein. Danach flasht es erneut ohne Löschen und vergleicht den Einstellungsbereich über eine Prüfsumme, die das Board selbst berechnet. Name und Passwort des WLANs erscheinen in keiner Ausgabe.

`test/release_board_test.py` führt das Board danach vom gelöschten Flash bis zu den Terminen und belegt, dass die Testfunktionen fehlen. Zum Vergleich braucht es die Entwicklerversion aus demselben Stand:

```sh
pio run -e dev
python3 test/release_board_test.py entwurf/site SSID_DATEI PASSWORT_DATEI     # etwa fünf Minuten, löscht das Board
```

- Die veröffentlichte Firmware bekommt dieselben Testbefehle wie die Entwicklerversion und darf keinen beantworten. Die Entwicklerversion muss zum Schluss jeden erfolgreich ausführen, auch das Speichern, sonst bewiese das Schweigen nichts.
- Das WLAN kommt über Improv. Sprache und die Adresse des Bremer Rathauses legt kurz die Entwicklerversion ab, denn an der veröffentlichten kann nur ein Mensch tippen. Mit `--by-hand` wartet das Skript stattdessen, bis jemand beides am Display eingegeben hat.
- Die Termine ruft die veröffentlichte Firmware selbst bei binable ab. Das Skript findet sie danach im Speicher. Die Entwicklerversion zeigt sie an und liefert das Bild `captures/release-dates.png`.
- Farben, Lesbarkeit und die Bedienung mit dem Finger prüft die [Abnahme](abnahme.md).

Die Seite im Browser prüft `test/flasher_browser_test.mjs` mit Chromium ohne Fenster, Einrichtung wie bei den [Webseiten des Geräts](entwicklung.md#webseiten). Mit den beiden Dateien am Ende installiert es zusätzlich über die Seite auf dem angeschlossenen Board, **löscht es dabei** und richtet das WLAN ein:

```sh
node test/flasher_browser_test.mjs entwurf/site
node test/flasher_browser_test.mjs entwurf/site SSID_DATEI PASSWORT_DATEI     # etwa zweieinhalb Minuten
```

Dabei ist nur der USB-Anschluss ersetzt. Die Auswahl des Anschlusses und den Zugriff in einem echten Chrome prüft ein Mensch, siehe [Abnahme](abnahme.md#2-installieren-im-browser).

## Freigeben

Diese Schritte macht nur der Maintainer von Hand:

1. Einmalig nach der Abnahme: unter _Settings → Pages_ als Quelle **GitHub Actions** wählen. Unter _Settings → Environments → github-pages_ sich selbst als _Required reviewer_ eintragen, dann braucht jede Veröffentlichung eine Bestätigung.
2. Den Entwurf auf der Release-Seite veröffentlichen.
3. Unter _Actions → Web-Flasher veröffentlichen → Run workflow_ die Version eintragen. Der Workflow nimmt nur ein veröffentlichtes Release und prüft dessen Prüfsummen.
4. Beim ersten Mal <https://toblum.github.io/tonnenticker/> öffnen und die Links aus dem [README](../README.md) anklicken.

Zurück auf eine ältere Version geht es für die Flasher-Seite mit Schritt 3 und deren Nummer. Offline geht die Seite unter _Settings → Pages → Unpublish site_.

## Ältere Versionen

Nutzer dürfen in der Weboberfläche und im Flasher auch eine ältere Version installieren, zum Beispiel wenn eine neue Fehler hat. Eine Sperre hätte keinen Nutzen, solange Dateien nicht signiert sind. Dafür muss jede Version mit den Daten einer neueren zurechtkommen:

- Unbekannte Einstellungen überspringt das Gerät. Was es nicht lesen kann, gilt als nicht gespeichert.
- Wer die Form gespeicherter Daten ändert, nimmt dafür einen neuen Schlüssel oder eine neue Zeile und lässt den Sinn der alten unverändert.
- Ändern sich Board oder `partitions.csv`, braucht `kFirmwareProject` in `firmware_update.h` einen anderen Namen. Ein Update über das WLAN lässt die Aufteilung des Flashs, wie sie ist. Solche Versionen passen deshalb nur noch per USB.

## Seite lokal ansehen

```sh
export TONNENTICKER_VERSION=0.0.1
pio run -e release
python3 scripts/build_flasher.py 0.0.1 .pio/flasher --local
python3 -m http.server --directory .pio/flasher/site
```

`--local` erlaubt die Pfade des eigenen Rechners. Diese Dateien nicht weitergeben. Wechselt `TONNENTICKER_VERSION`, baut PlatformIO alle Varianten neu.

- Die Seite liegt in `web/`. Die Bilder des Geräts erzeugt der Simulator: `.pio/build/simulator/program --language de --time 2027-03-09T16:00 --screenshot web/device-de.png`, für Englisch mit `en`.
- [ESP Web Tools](https://github.com/esphome/esp-web-tools) (Apache 2.0) und die Schriften lädt `build_flasher.py` in genau festgelegten Fassungen, prüft ihre Prüfsummen und legt sie der Seite bei. Besucher laden nichts von fremden Servern. Bei einem Wechsel der Version `web/bundled-licenses.txt` prüfen.

## WLAN über USB

Die Firmware spricht auf der seriellen Schnittstelle [Improv](https://www.improv-wifi.com/serial/), auch die veröffentlichte (`lib/core/src/improv.h`). Wer das USB-Kabel anschließt, kann damit:

- Version und Namen der WLANs in Reichweite sehen und ob eines gespeichert ist
- das Gerät in ein anderes WLAN bringen, das es dann statt des alten verwendet

Passwort, Name des gespeicherten WLANs und Adresse gibt Improv nie heraus. Eine Bestätigung am Display verlangt es nicht, denn wer das Kabel anschließen kann, kann auch neue Firmware aufspielen und den unverschlüsselten Speicher samt Passwort und Adresse auslesen. Gegen Zugriff auf das Gerät selbst schützt die Firmware nicht, siehe [Datenschutz](datenschutz.md#was-auf-dem-gerät-gespeichert-ist).
