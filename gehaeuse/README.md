# Gehäuse

**In Arbeit.** Gewählt ist die Form „Winkel“: flaches Gehäuse auf einem dünnen Fuß, wahlweise mit Front aus 2 mm Holz. Bisher gibt es nur die Lichtprobe. Noch wurde nichts gedruckt oder anprobiert, und die Maße in [board.toml](board.toml) sind nicht am Board nachgemessen.

## Lichtprobe

Sie zeigt, wie gleichmäßig die LED das Leuchtfenster ausleuchtet, und ob Loch, Glas und Lichtsensor dort sitzen, wo `board.toml` sie annimmt.

| Datei | Material | Inhalt |
|---|---|---|
| [lichtprobe-rahmen.stl](druck/lichtprobe-rahmen.stl) | Gehäusefarbe | linke Seite des Gehäuses |
| [lichtprobe-einsaetze.stl](druck/lichtprobe-einsaetze.stl) | Weiß | drei Einsätze, an 1, 2 oder 3 Kerben zu erkennen |

Druck: 0,4-mm-Düse, Schichthöhe 0,2 mm, PLA, 100 % Füllung, ohne Stützen. Die Teile liegen schon richtig.

| Einsatz | Dicke am Ende | Dicke über der LED |
|---|---|---|
| 1 Kerbe | 0,8 mm | 0,8 mm |
| 2 Kerben | 0,8 mm | 1,4 mm |
| 3 Kerben | 0,6 mm | 1,8 mm |

1. Das Board vom Strom trennen.
2. Einen Einsatz von hinten in den Rahmen legen, die offene Seite zum Glas hin.
3. Den Rahmen von vorn auf die Seite mit der LED setzen. Der Stift gehört in das Loch beim Lichtsensor. Nicht drücken: Klemmt etwas, stimmt ein Maß nicht.
4. Das Board anschließen und die LED einschalten, siehe [Testbefehle](../docs/entwicklung.md), zum Beispiel `python3 scripts/board.py led 255 255 255`. Ohne Entwicklerversion geht es während einer Erinnerung.
5. Aus drei Metern ansehen, bei Tag und im Dunkeln.

## Ändern

Alle Maße stehen in `board.toml`. Gebraucht werden Python ab 3.11, `manifold3d` und `numpy`:

```
pip install manifold3d numpy
python gehaeuse/lichtprobe.py    # schreibt die Dateien in druck/
python gehaeuse/pruefen.py       # geschlossen, frei vom Board, ohne Stützen druckbar
```

`entwurf/` enthält die drei Grundformen, aus denen gewählt wurde.
