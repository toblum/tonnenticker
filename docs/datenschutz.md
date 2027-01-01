# Datenschutz

Kurz gesagt: Deine Adresse geht an den Dienst, der die Termine kennt. Ein zweiter schlägt beim Einrichten Ort und Straße vor. Passwörter und Einstellungen bleiben auf dem Gerät. Der Tonnenticker hat kein Konto, keine Werbung und keine Statistik, und das Projekt selbst bekommt keine Daten von deinem Gerät.

## Was an welchen Dienst geht

| Dienst | Was er bekommt | Wann |
|---|---|---|
| [binable](https://binable.app/en/privacy) | deine vollständige Adresse mit Land und, falls eingetragen, deinen API-Key | beim Prüfen der Adresse oder eines Keys, danach einmal täglich, nach Fehlern öfter |
| [OpenPLZ](https://www.openplzapi.org) | Land, Postleitzahl und die Buchstaben, mit denen du die Straße beginnst. Gehören zur Postleitzahl mehrere Orte, auch den gewählten Ort. Keine Hausnummer. | nur beim Eingeben einer Adresse in Deutschland, Österreich, der Schweiz oder Liechtenstein |
| `pool.ntp.org` und `time.cloudflare.com` | nur die Frage nach der Uhrzeit | regelmäßig |
| GitHub | nichts vom Gerät. Dein Browser lädt dort die Installationsseite und die Software. | wenn du die Installationsseite oder ein Release öffnest |

- Wie bei jeder Verbindung ins Internet sehen diese Dienste auch die IP-Adresse deines Anschlusses. Das Gerät meldet sich bei binable und OpenPLZ als „Tonnenticker“.
- Zu binable und OpenPLZ ist die Verbindung verschlüsselt, und das Gerät prüft das Zertifikat. Die Uhrzeit kommt unverschlüsselt.
- Name und Passwort deines WLANs gehen an keinen dieser Dienste. Bei der Installation reicht der Browser sie über das USB-Kabel direkt ans Gerät weiter.
- Was die Dienste mit den Daten tun, regeln sie selbst. Einen Vertrag oder Einfluss darauf hat dieses Projekt nicht.

## Was auf dem Gerät gespeichert ist

- Name und Passwort deines WLANs
- deine Adresse mit Zeitzone und der API-Key, falls eingetragen
- die Termine ab heute, der letzte bekannte Tag, der letzte Abruf und was „erledigt“ ist
- Sprache und Einstellungen
- das Passwort für den Hotspot des Geräts und seine Nummer im Heimnetz

**Der Speicher ist nicht verschlüsselt.** Wer das Gerät in der Hand hat, kann ihn mit einem USB-Kabel und passenden Programmen auslesen, auch das WLAN-Passwort. Am Display und im Browser zeigt das Gerät WLAN-Passwort und API-Key nach dem Speichern nie wieder an.

## Wer im Haushalt was sieht

- **Am Display** stehen die Abholungen für alle sichtbar. Wer es berühren kann, kommt auch in die Einstellungen, denn dort steht die PIN.
- **Im Heimnetz** findet jedes Gerät den Namen `tonnenticker.local`. Ohne PIN verrät die Seite nur, dass hier ein Tonnenticker steht, welche Version läuft und ob gerade ein Update läuft oder eines gescheitert ist. Mit PIN zeigt sie auch die Adresse.

### Die Einstellungen im Browser sind nicht verschlüsselt

Für ein Gerät im Heimnetz gibt es kein Zertifikat, dem Browser ohne Warnung vertrauen. Wer im selben WLAN den Datenverkehr mitliest oder umleitet, kann deshalb Adresse, PIN und einen gerade eingetippten API-Key sehen und deine Anmeldung mitbenutzen. Das WLAN-Passwort wird über diese Seite nie übertragen.

Nutze sie nur in einem WLAN, dem du vertraust. Gib das Gerät nicht über den Router ins Internet frei.

### Der Hotspot bei der Einrichtung per Handy

Dafür öffnet das Gerät ein eigenes WLAN mit einem zufälligen Passwort. Es ist verschlüsselt und läuft nur, solange du mit dem Handy einrichtest. Wer das Passwort am Display abliest, kommt hinein. Es bleibt bis zum Zurücksetzen auf Werkseinstellungen gleich. Ein Handy, das einmal verbunden war, kann also bei einer späteren Einrichtung wieder hinein und dort die Namen der WLANs und die Adresse sehen.

Die Adresse der Seite, `4.3.2.1`, gehört im Internet jemand anderem. Damit dort nichts ankommt, wenn das Handy den Hotspot verlässt, erkundigt sich die Seite vor jedem Absenden, ob sie noch mit dem Gerät spricht. Nur wenn das Handy genau in diesem Augenblick das Netz wechselt, könnten WLAN-Passwort oder Adresse unverschlüsselt dorthin gehen. Mobile Daten auszuschalten macht das unwahrscheinlicher, aber das Handy kann auch in ein anderes bekanntes WLAN wechseln. Ganz ausgeschlossen ist es nur, wenn du das Gerät am Display einrichtest. Die Gründe für diese Adresse stehen in der [Planung](planung.md#hotspot).

## Gerät weitergeben

Setze es vorher zurück: Einstellungen am Display öffnen, „Auf Werkseinstellungen zurücksetzen“ antippen, den roten Button halten und dann loslassen.

Das löscht **alles** aus der Liste oben, auch im Speicherchip selbst. Übrig bleibt nur die Software ohne deine Daten. Ohne bedienbares Display geht es per USB. Achtung: Eine normale Installation behält deine Daten. Was du anklicken musst, steht in der [Hilfe](hilfe.md#ganz-von-vorn-beginnen).

Bei binable, OpenPLZ und GitHub löscht das nichts.

## Wenn du mitmachst

Issues, Pull Requests und Bilder in diesem Repository sind öffentlich. Wie sich persönliche Daten dort vermeiden lassen, steht in [CONTRIBUTING.md](../CONTRIBUTING.md#keine-persönlichen-daten).
