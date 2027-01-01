# Gehäuse

Ein flaches Gehäuse auf zwei Füßen für Tisch oder Regal. Das Kabel kommt links heraus, oben rechts leuchtet die Erinnerung.

> **Noch nie gedruckt oder anprobiert.** Länge der Platine, Größe des Glases und Lochabstand quer sind am Board gemessen. Die übrigen Maße in [board.toml](board.toml) stammen aus fremden Messungen, einem Datenblatt und Fotos. Drucke zuerst nur das Vorderteil und probiere es an.

## Teile

| Datei in `druck/` | Gewicht | Wofür |
|---|---|---|
| `1-vorderteil.stl` | 11 g | Rahmen mit Wänden |
| `2-halter.stl` | 3 g | zwei Halter zur Auswahl: 1 Kerbe für 1,2 mm dicke Platinen, 2 Kerben für 1,6 mm |
| `3-rueckteil.stl` | 13 g | Deckel mit Füßen |
| `optional-leuchteinsaetze.stl` | 1 g | drei weiße Einsätze mit verschiedener Dicke, für gleichmäßigeres Licht |

Dazu zwei M3-Schrauben, 6 bis 8 mm lang, und zwei M3-Einschmelzgewinde, höchstens 6 mm lang, für ein Loch von 4,0 mm.

**Druck:** PLA, 0,4-mm-Düse, Schichthöhe 0,2 mm, 4 Wandlinien, 20 % Füllung, ohne Stützen. Die Teile liegen schon richtig. Das Rückteil steht auf der glatten Innenseite, die Füße ragen nach oben. Ein Rand (Brim) hilft, wenn es sich löst.

## Zuerst anprobieren

Nur das Vorderteil drucken, das Board vom Strom trennen und von hinten einlegen. Nicht drücken.

- Die drei Stifte gehen in die Befestigungslöcher, und die Platine liegt auf.
- Das Glas passt in den Ausschnitt, hat ringsum Luft und schließt vorn bündig ab.
- LED und Lichtsensor sitzen hinter ihren Öffnungen, der USB-Stecker geht durch das Loch links.

Passt etwas nicht, den Wert in `board.toml` ändern und die Dateien neu erzeugen.

## Zusammenbauen

1. Einschmelzgewinde mit dem Lötkolben in die zwei Löcher links einsetzen, bis sie bündig sind.
2. Hinter das Leuchtfenster weißes Papier oder einen Leuchteinsatz legen, die offene Seite zum Glas.
3. Das Board einlegen.
4. Den Halter auf die Stifte stecken, die flachen Stege nach hinten. Den nehmen, bei dem nichts klappert und der Deckel trotzdem schließt.
5. Das Rückteil an der Seite ohne Schraubenlöcher unter die schräge Leiste haken, zuklappen und leicht festschrauben.
6. Nach dem Einschalten in den [Einstellungen](../README.md) das Bild drehen, falls es auf dem Kopf steht.

Von hinten lassen sich BOOT und RESET mit einer Büroklammer drücken. Der Schiebeschalter und die Anschlüsse für Akku, Lautsprecher und microSD liegen innen.

## Mit Holzfront

Statt `1-vorderteil.stl` das `holz-vorderteil.stl` drucken und `holzfront.svg` aus 2 mm Holz lasern und aufkleben. Die Linien sind die Schnittkanten ohne Ausgleich für die Breite des Strahls. Dazu passen die `holz-leuchteinsaetze.stl`.

## Ändern

Gebraucht werden Python ab 3.11, `manifold3d` und `numpy`:

```
pip install manifold3d numpy
python gehaeuse/case.py          # schreibt die Dateien in druck/
python gehaeuse/pruefen.py       # Passung, Stützen, Standfestigkeit
```

Maße des Boards stehen in `board.toml`, Spiel, Wandstärken und Neigung oben in `case.py`. `ansicht/` enthält die Seite mit dem 3D-Modell, die Daten dazu schreibt `python gehaeuse/case.py view models.json`. `entwurf/` enthält die Grundformen, aus denen gewählt wurde.

## Stand und offene Punkte

Der erste Druck des Vorderteils steht noch aus. Danach klären:

- Gehen die Stifte in die Befestigungslöcher, und passen die Einschmelzgewinde in das Loch von 4,0 mm?
- Passt das Glas in den Ausschnitt, und schließt es vorn bündig ab? Die Höhe des Glases und seine Lage entlang der Platine sind geschätzt.
- Sitzen LED, Lichtsensor und USB-Stecker richtig?
- Welcher Halter passt, der für 1,2 mm oder der für 1,6 mm?
- Welcher Leuchteinsatz gefällt? Die LED sitzt nur etwa 2,5 mm hinter der Front, ohne Einsatz bleibt ein heller Fleck.
- Läuft das Board am USB-Kabel in beiden Stellungen des Schiebeschalters? Laut Schaltplan hängt er am Tasteneingang des Akku-Chips, geprüft ist das nicht. Im geschlossenen Gehäuse ist er nicht erreichbar.

Noch mit dem Messschieber zu messen und mit `status = "measured"` in `board.toml` einzutragen:

1. Höhe von der Vorderseite der Platine bis zur Oberfläche des Glases
2. Dicke der Platine
3. Abstand vom Glas zum Platinenrand auf der LED-Seite
4. Löcher: Durchmesser und Abstand längs
5. Höchstes Bauteil auf der Rückseite, ab Platine
6. USB-C: Abstand der Buchsenmitte zur nächsten langen Kante, Breite und Dicke des Steckers samt Mantel

Hat das Gehäuse einmal gepasst, fehlt noch ein Hinweis darauf im [README](../README.md) des Projekts.
