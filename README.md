# Haltestellenanzeige

Das **Waveshare ESP32-S3-LCD-3.16** zeigt die nächsten fünf passenden Bus- und Bahnabfahrten deiner VRR-Haltestelle. Zu jeder Fahrt siehst du Linie, Fahrziel und die verbleibenden Minuten. Die Anzeige nutzt die Echtzeitprognose des VRR, sofern sie vorliegt, und greift sonst auf die Fahrplanzeit zurück. Sie funktioniert eigenständig im WLAN. Home Assistant kannst du bei Bedarf anbinden.

Mit **Fußweg in Minuten** stellst du ein, wie lange du bis zur Haltestelle brauchst. Fährt der Bus in acht Minuten und du brauchst fünf Minuten zu Fuß, zeigt das Display **3 Min**. So siehst du, wann du losgehen musst. Fahrten, die du mit diesem Fußweg nicht mehr erreichst, blendet die Anzeige aus.

## Erste Einrichtung

### 1. Firmware per USB installieren

Wenn das Display schon den WLAN-QR-Code zeigt, kannst du direkt mit Schritt 2 beginnen.

1. Lade die Datei `firmware.factory.bin` auf deinen Computer. [USB-Firmware herunterladen](https://simongron.github.io/Haltestellenanzeige/firmware.factory.bin)
2. Verbinde die Anzeige über ein USB-Datenkabel mit dem Computer. Öffne [ESPHome Web](https://web.esphome.io/) in Chrome oder Edge.
3. Klicke auf **Connect** und wähle den seriellen Anschluss der Anzeige. Klicke anschließend auf **Install**, wähle die heruntergeladene Datei und bestätige die Installation. Lass das Gerät angeschlossen, bis die Installation abgeschlossen ist.

### 2. Anzeige mit dem Heim-WLAN verbinden

1. Warte beim ersten Start etwa eine Minute, bis der WLAN-QR-Code erscheint. Scanne ihn mit dem Handy, um dich mit dem Setup-Hotspot der Anzeige zu verbinden. Für die manuelle Verbindung steht das Hotspot-Passwort auf dem Display.
2. Öffne das WLAN-Portal. Falls es sich nicht automatisch öffnet, rufe im Browser `http://192.168.4.1/` auf, solange dein Handy mit dem Hotspot verbunden ist.
3. Wähle dein Heim-WLAN, gib dessen Passwort ein und tippe auf **Verbinden**. Die Anzeige benötigt ein 2,4-GHz-WLAN mit WPA2 oder WPA3, IPv4 und Internetzugang.
4. Verbinde das Handy wieder mit deinem Heim-WLAN. Sobald auch die Anzeige verbunden ist, erscheint auf dem Display ein zweiter QR-Code für das Webmenü.

### 3. Haltestelle auswählen

1. Scanne den zweiten QR-Code oder öffne die auf dem Display angezeigte IP-Adresse im Browser.
2. Gib unter **Haltestelle einrichten** Ort und Namen ein, zum Beispiel `Essen Halbachstr.`, und verlasse das Eingabefeld. Kennst du die Haltestellen-ID, kannst du sie direkt eingeben, etwa `de:05113:9280`.
3. Bei mehreren Treffern speichert die Anzeige den ersten. Sobald die Haltestelle gespeichert ist, schließt das Webmenü. Die Tafel lädt die Abfahrten, sobald die Uhrzeit feststeht. Um die Auswahl später zu ändern, öffne das Webmenü mit der BOOT-Taste erneut.

### 4. Optional mit Home Assistant verbinden

Öffne in Home Assistant **Einstellungen → Geräte & Dienste** und füge die entdeckte ESPHome-Anzeige hinzu. Für die manuelle Einrichtung verwende die IP-Adresse der Anzeige und Port `6053`. Halte am Gerät **BOOT etwa 5 Sekunden** und lass los. Scanne den QR-Code und füge den Schlüsseltext in Home Assistant ein. Die Schlüsselanzeige ist in den ersten zehn Minuten nach dem Start verfügbar.

Bei getrennten Netzen oder einem isolierten VLAN müssen dein Browser und Home Assistant die IP-Adresse der Anzeige erreichen können.

## BOOT-Taste bedienen

Halte bei laufender Anzeige **nur die BOOT-Taste** gedrückt. Die Aktion startet **beim Loslassen**. Für die Systeminfo kannst du beispielsweise bis zwei zählen, für den API-Schlüssel bis fünf.

| BOOT gedrückt halten | Aktion beim Loslassen |
| --- | --- |
| Kurz drücken (ab 50 ms bis unter 1 Sekunde) | Öffnet die Hilfe für 30 Sekunden. Ein weiterer kurzer Druck schließt sie. |
| 1 bis unter 4 Sekunden | Öffnet die Systeminfo für 60 Sekunden. Dort siehst du IP-Adresse, WLAN, Home-Assistant-Verbindung, Laufzeit und Webserverstatus. Bei bestehender WLAN-Verbindung und gültiger Uhrzeit startet eine Updatesuche. Das Ergebnis steht unter **Updates**. |
| 4 bis unter 10 Sekunden | Zeigt den API-Schlüssel als QR-Code und Text für bis zu 30 Sekunden. Währenddessen ist das Webmenü im Heimnetz ohne Passwort erreichbar. Nach Ablauf der ersten zehn Minuten seit dem Start öffnet dieser Tastendruck die Hilfe. |
| **Ab 10 Sekunden** | **Setzt die Anzeige sofort auf Werkseinstellungen zurück.** WLAN-Zugang, Haltestelle, API-Schlüssel und weitere gespeicherte Einstellungen werden gelöscht. Die Anzeige startet neu und muss erneut eingerichtet werden. |

**Webmenü später öffnen**

Sind seit dem Start bereits zehn Minuten vergangen, drücke kurz die separate **Reset-Taste**, um die Anzeige mit ihren gespeicherten Einstellungen neu zu starten. Halte nach dem Start BOOT etwa fünf Sekunden und lass los. Öffne im Heimnetz die auf dem Display angezeigte Webadresse. Der danebenstehende QR-Code enthält den API-Schlüssel für Home Assistant.

## Einstellungen

- **Fahrplan** · Linien ein- oder ausblenden und den Fußweg einstellen. Die Anzeige zeigt bis zu fünf Abfahrten.
- **Anzeige** · Helligkeit und Kontrastfarbe ändern. Die Kontrastfarbe gilt auch für Hilfe, Systeminfo und Einrichtung. Ein optionales Haltestellen-Präfix kürzt Namen wie `Frankfurt (Main) Hauptbahnhof` auf `Hauptbahnhof`.
- **Nachtruhe** · Das Display manuell ausschalten oder Ruhezeiten einstellen. Gleiche Start- und Endstunden deaktivieren den Zeitplan.
- **Firmware** · Updates werden automatisch installiert. Das Suchintervall lässt sich ändern.

## Firmware aktualisieren

Die Anzeige lädt veröffentlichte Firmware automatisch per WLAN. Über die Update-Entität **Firmware** in Home Assistant kannst du den Versionsstand sehen und verfügbare Updates installieren. WLAN, API-Schlüssel und Einstellungen bleiben dabei erhalten. Lass die Anzeige während der Installation bis zum Neustart am Strom.

Der [Firmware-Workflow](.github/workflows/firmware.yml) baut die öffentliche Firmware bei Pushes auf `main` und veröffentlicht sie über GitHub Pages.
