# Tonnenticker

Zeigt an, welche Tonnen an einer Adresse als Nächstes abgeholt werden, und erinnert rechtzeitig ans Rausstellen. Der englische Name in Klammern ist der Begriff im Code.

## Language

**Abfallart** (WasteType):
Eine Kategorie von Abfall, die getrennt gesammelt wird, zum Beispiel Restmüll, Bio oder Papier.
_Avoid_: Müllsorte, Tonnentyp

**Tonne** (Bin):
Das, was für genau eine **Abfallart** an die Straße gestellt wird, auch wenn es ein Sack oder ein Weihnachtsbaum ist.
_Avoid_: Behälter, Eimer

**Abholung** (Collection):
Ein Kalendertag, an dem an der Adresse eine oder mehrere **Tonnen** geleert werden.
_Avoid_: Termin für eine einzelne **Abholung**, Leerung, Abfuhr

**Termine** (Schedule, dates):
Alles, was für eine Adresse an **Abholungen** bekannt ist, so wie es die **Datenquelle** liefert und das Gerät speichert. Nur in der Mehrzahl.
_Avoid_: Kalender, Abfuhrplan

**Pickup** (Pickup):
Eine einzelne **Tonne** an einem einzelnen Tag, der kleinste Eintrag der **Termine**. Alle mit demselben Tag bilden eine **Abholung**. Nur ein Begriff im Code, auf dem Gerät kommt er nicht vor.

**Rausstell-Phase** (ReminderWindow):
Der Zeitraum rund um eine **Abholung**, in dem ihre **Tonnen** hervorgehoben werden, weil jetzt etwas zu tun ist.
_Avoid_: Alarm, Erinnerungszeit

**Erledigt** (Done):
Zustand einer **Abholung**, für die nach Angabe der Nutzer nichts mehr zu tun ist. Ob die **Tonnen** nur draußen oder schon wieder drinnen sind, wird nicht unterschieden.
_Avoid_: Steht draußen, quittiert, bestätigt

**Hotspot** (Hotspot):
Das eigene WLAN des Geräts, über das ein Handy die Einrichtung öffnet.
_Avoid_: Access Point, AP

**Datenquelle** (Provider):
Ein Dienst, der für eine Adresse die **Abholungen** liefert, zum Beispiel binable.
_Avoid_: Backend, Entsorger
