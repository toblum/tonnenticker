# Arduino mit LVGL und LovyanGFX statt ESP-IDF

Die Firmware nutzt das Arduino-Framework über PlatformIO, LVGL für die Oberfläche und LovyanGFX als Displaytreiber. ESP-IDF gäbe mehr Kontrolle über den knappen Speicher, Arduino ist dem Maintainer aber vertrauter. LVGL bringt Tastatur, Listen und QR-Codes mit und lässt sich am PC simulieren. Dafür nehmen wir den höheren Speicherbedarf gegenüber direktem Zeichnen in Kauf.
