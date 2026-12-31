# Neue Firmware läuft zuerst auf Probe

Nach einem Update über das WLAN startet der Bootloader die neue Firmware genau einmal. Erst wenn die App 30 Sekunden am Stück läuft und dabei die Weboberfläche erreichbar ist, bestätigt sie sich selbst. Jeder Neustart davor führt zurück zur vorherigen Version, egal ob Absturz, Watchdog oder gezogener Stecker. Eine Firmware, die hängt, startet nach zwei Minuten ein Zeitgeber neu. Ein fehlendes WLAN oder Internet zählt nicht als Fehler, sonst scheiterte jedes Update bei einem Ausfall des Routers. Es muss dafür aber die ganzen 30 Sekunden fehlen: Beim Neustart durch den Zeitgeber geht zuerst das WLAN aus, und eine Firmware ohne Weboberfläche hätte sich in diesem Moment noch bestätigt.

Der vorgebaute Bootloader des Frameworks kann das bereits. Das Framework bestätigt eine neue Firmware aber schon vor `setup()`. `verifyRollbackLater()` in `src/device/firmware_slot.cpp` verhindert das.

Der Preis: Wer in der ersten halben Minute den Stecker zieht, muss das Update wiederholen. Nicht abgedeckt bleibt eine Firmware, die erst später abstürzt oder deren Bildschirm nur falsch aussieht. Dann hilft ein weiteres Update oder das USB-Kabel. Den Zeitgeber stellt die neue Firmware selbst. Hängt sie, bevor überhaupt ihr eigener Code beginnt, hilft nur der Watchdog oder das Aus- und Einstecken.
