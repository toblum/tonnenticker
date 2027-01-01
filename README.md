<img src="assets/icon.svg" width="64" height="64" alt="">

# Tonnenticker

Ein kleines Display für Flur oder Küche. Es zeigt, welche Tonnen als Nächstes abgeholt werden, und erinnert am Tag davor ans Rausstellen.

*[English summary](#english)*

<p>
  <img src="docs/bilder/hauptansicht.png" width="320" alt="Hauptansicht: Mittwoch in 2 Tagen werden Papier und Wertstoff abgeholt, darunter drei Karten mit den folgenden Abholungen.">
  <img src="docs/bilder/rausstellen.png" width="320" alt="Erinnerung auf orangem Grund: Heute rausstellen, Papier und Wertstoff, darunter der Button Abholung erledigt.">
</p>

- **Alle sehen es.** Die Erinnerung steht im Raum und nicht nur auf einem Handy.
- **Ohne Programmieren.** Du überträgst die Software im Browser und richtest alles am Display oder mit dem Handy ein.
- **Ohne Konto.** Die Termine kommen vom Dienst [binable](https://binable.app). Auch ein API-Key ist nicht nötig.

Die Bilder in dieser Anleitung stammen aus dem Simulator und zeigen Termine für das Bremer Rathaus.

## Was du brauchst

- **Das Board ESP32-2432S024C**, siehe unten
- **Ein USB-Datenkabel**, das zur Buchse des Boards passt. Manche Kabel können nur laden.
- **Einen Computer mit Chrome oder Edge** für die Installation
- **Ein WLAN mit 2,4 GHz**, in das man mit Name und Passwort kommt
- **Ein USB-Netzteil** für den Dauerbetrieb

Ob es für deine Adresse Termine gibt, siehst du vor dem Kauf auf [binable.app](https://binable.app).

### Das richtige Board

Im Handel heißen viele ähnliche Boards „Cheap Yellow Display“ oder „CYD“. Der Tonnenticker läuft nur auf einem davon:

| | Das muss im Angebot stehen |
|---|---|
| Bezeichnung | **ESP32-2432S024C**, mit einem **C** am Ende |
| Display | 2,4 Zoll, 240×320 Pixel |
| Touch | kapazitiv, wie bei einem Handy |
| Hersteller | oft Sunton oder Guition |

Diese Boards sehen ähnlich aus, passen aber nicht:

- **ESP32-2432S024R** hat einen resistiven, also druckempfindlichen Touch. Auf Berührungen reagiert der Tonnenticker dort nicht.
- **ESP32-2432S024N** hat keinen Touch.
- **ESP32-2432S028R** mit 2,8 Zoll ist das bekannteste „Cheap Yellow Display“. Auch alle anderen Größen passen nicht.

Manche Angebote enthalten mehrere Varianten. Achte dann auf die Auswahl beim Bestellen.

## Installieren

1. Öffne **[toblum.github.io/tonnenticker](https://toblum.github.io/tonnenticker/)** in Chrome oder Edge an einem Computer.
2. Schließe das Board per USB an und folge der Anleitung auf der Seite.

Das dauert etwa fünf Minuten. Am Ende kannst du dort gleich dein WLAN eintragen.

Klappt etwas nicht? Dann hilft die Seite [Hilfe](docs/hilfe.md).

## Einrichten

Zuerst wählst du am Display Deutsch oder Englisch. Danach braucht das Gerät dein WLAN und deine Adresse. Dafür gibt es drei Wege, die du auch mischen kannst:

| Weg | So geht es |
|---|---|
| **Im Browser** | Das WLAN trägst du direkt nach der Installation ein. Die Adresse folgt am Display oder mit dem Handy. |
| **Mit dem Handy** | Tippe in der Liste der WLANs auf „Per Handy einrichten“ und scanne den QR-Code. Das Handy verbindet sich mit dem Gerät und zeigt die Einrichtung. |
| **Am Display** | Wähle dein WLAN aus der Liste und tippe Passwort und Adresse auf der Bildschirmtastatur. |

<p>
  <img src="docs/bilder/per-handy.png" width="320" alt="Per Handy einrichten: QR-Code, daneben Name und Passwort des Hotspots und die Adresse der Seite.">
  <img src="docs/bilder/adresse.png" width="320" alt="Adresse prüfen: Am Markt 21, 28195 Bremen, Deutschland, darunter der Button Prüfen.">
</p>

- Hast du das WLAN schon im Browser eingetragen, fragt das Display nach der Sprache gleich nach der Adresse. Am Handy tippt sie sich leichter: Geh mit dem Pfeil oben links zurück zu den WLANs, tippe auf „Per Handy einrichten“ und am Handy dann auf „WLAN behalten“.
- Öffnet sich die Seite am Handy nicht von selbst, gib dort im Browser `http://4.3.2.1` ein.
- In Deutschland, Österreich, der Schweiz und Liechtenstein schlägt das Gerät Ort und Straße vor. Du kannst sie überall auch selbst eintippen.
- „Prüfen“ fragt die Termine für deine Adresse ab. Kurz darauf siehst du die nächsten Abholungen.
- Fällt zwischendurch der Strom aus, geht es beim letzten fertigen Schritt weiter.

## Im Alltag

**Oben** steht die nächste Abholung mit allen Tonnen, **darunter** die drei folgenden.

**Am Tag vor der Abholung** wird das Display ab 15 Uhr orange, und die LED auf der Platine pulsiert in der Farbe der Tonne. Sind es mehrere, wechselt sie die Farbe. Schwarze Tonnen zeigt sie weiß. Das geht bis 12 Uhr am Tag der Abholung.

**Tonnen draußen?** Tippe auf „Abholung erledigt“. Dann ist Ruhe, und ein Häkchen zeigt allen anderen, dass sich jemand gekümmert hat. Noch ein Tipp auf „Erledigt“ nimmt es zurück.

<p><img src="docs/bilder/erledigt.png" width="320" alt="Hauptansicht mit dem grünen Häkchen Erledigt neben der Abholung von morgen."></p>

Die Termine holt das Gerät einmal am Tag neu. Ohne Internet zeigt es die gespeicherten. Klappt der Abruf drei Tage lang nicht, steht das auf dem Display.

## Einstellungen

Tippe auf das Zahnrad oder eine freie Stelle der Hauptansicht. Dort kannst du das WLAN ändern und das Gerät auf Werkseinstellungen zurücksetzen.

Alles andere stellst du im Browser ein, am Handy oder Computer im selben WLAN:

1. Öffne die Einstellungen am Display. Dort stehen die Adresse der Seite und eine PIN.
2. Rufe im Browser `http://tonnenticker.local` auf. Geht das nicht, nimm die Adresse mit den Zahlen.
3. Gib die PIN ein. Sie gilt für eine Anmeldung und zehn Minuten lang.

<p>
  <img src="docs/bilder/einstellungen.png" width="320" alt="Einstellungen am Display: Adresse der Webseite, PIN, WLAN ändern, auf Werkseinstellungen zurücksetzen.">
  <img src="docs/bilder/weboberflaeche.png" width="240" alt="Einstellungen im Browser: Helligkeit, Drehung und Nachtmodus, darunter Farbe und Sichtbarkeit jeder Tonne.">
</p>

| Einstellung | Standard |
|---|---|
| Adresse und Sprache | wie eingerichtet |
| Beginn und Ende der Erinnerung | 15 Uhr am Vortag bis 12 Uhr am Tag der Abholung |
| Helligkeit der LED | 100 % |
| Helligkeit des Displays | folgt dem Licht im Raum, fest sind 10 bis 100 % möglich |
| Bild um 180° drehen | aus, praktisch für die andere Kabelseite |
| Nachtmodus | aus, sonst sind Display und LED von 22 bis 6 Uhr dunkel. Antippen weckt das Display. |
| Farbe jeder Tonne | Restmüll schwarz, Bio grün, Papier blau, Wertstoff gelb |
| Tonnen ausblenden | alle sichtbar |
| Eigener API-Key für binable | keiner, geht auch ohne |

## Aktualisieren

Welche Version läuft, steht in den Einstellungen am Display. Neue Versionen liegen bei den [Releases](https://github.com/toblum/tonnenticker/releases). Das Gerät sucht nicht selbst danach. Einstellungen und Termine bleiben auf beiden Wegen erhalten:

- **Über das WLAN:** Lade die Datei `tonnenticker-….bin` herunter. Wähle sie in den Einstellungen im Browser unter „Update“ aus.
- **Per USB:** Öffne die [Installationsseite](https://toblum.github.io/tonnenticker/) und klicke auf **Update Tonnenticker**.

Startet eine neue Version nicht richtig, kehrt das Gerät nach einem Update über das WLAN von selbst zur vorherigen zurück.

## Datenschutz

Deine Adresse geht an binable, sonst bekäme das Gerät keine Termine. Vorschläge für Ort und Straße kommen beim Einrichten von OpenPLZ. Passwörter und Einstellungen bleiben auf dem Gerät. Die Einstellungen im Browser sind **nicht verschlüsselt**, nutze sie deshalb nur in einem WLAN, dem du vertraust. Alles Weitere steht auf der Seite [Datenschutz](docs/datenschutz.md).

Gibst du das Gerät weiter, setze es vorher auf Werkseinstellungen zurück.

## Mitmachen

Du möchtest etwas ändern, eine andere Datenquelle anbinden oder ein weiteres Board unterstützen? [CONTRIBUTING.md](CONTRIBUTING.md) zeigt den Einstieg. Die Oberfläche läuft auch am PC, ganz ohne Board.

Fehler und Wünsche gehören in die [Issues](https://github.com/toblum/tonnenticker/issues). Sie sind öffentlich: Schreib dort bitte weder deine Adresse noch WLAN-Daten hinein, auch nicht auf Fotos oder Screenshots.

## Lizenz

[MIT](LICENSE). Was das Projekt sonst noch verwendet, steht bei den [Lizenzen](CONTRIBUTING.md#lizenzen).

## English

Tonnenticker is a small touch display that shows which bins are collected next and reminds the whole household to put them out the day before. The screens are available in English and German.

<p>
  <img src="docs/bilder/main-view.png" width="320" alt="Main view: paper and recyclables are collected on Wednesday, with the three following collections below.">
  <img src="docs/bilder/put-out-today.png" width="320" alt="Reminder on an orange background: Put out today, paper and recyclables, with the button Mark as done.">
</p>

- **Board:** only the **ESP32-2432S024C** works, with a 2.4 inch display and capacitive touch. The variants ending in R or N and all other sizes do not.
- **Dates:** they come from [binable](https://binable.app). Check your address there before you buy. You need neither an account nor an API key.
- **Install:** open [toblum.github.io/tonnenticker/en](https://toblum.github.io/tonnenticker/en/) in Chrome or Edge on a computer and follow the steps. No programming needed.
- **Set up:** choose English, then enter your Wi-Fi (2.4 GHz) and address at the display or with your phone. You can also enter the Wi-Fi in the browser right after installing.
- **Every day:** from 3 pm on the day before a collection the display turns orange and the LED pulses in the colour of the bin. Tap “Mark as done” once the bins are out.
- **Settings:** tap the gear. The display shows the address of a web page and a PIN. There you change colours, times, brightness, night mode and more, or install an update.
- **Privacy:** your address goes to binable. The settings page is not encrypted, so only use it in a Wi-Fi you trust.

The documentation is in German, code and comments are in English. Issues in English are welcome.
