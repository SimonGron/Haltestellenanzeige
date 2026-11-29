# Haltestellenanzeige

Das **Waveshare ESP32-S3-LCD-3.16** zeigt die nächsten fünf passenden Bus- und Bahnabfahrten deiner VRR-Haltestelle. Zu jeder Fahrt siehst du Linie, Fahrziel und die verbleibenden Minuten. Die Anzeige nutzt die Echtzeitprognose des VRR, sofern sie vorliegt, und greift sonst auf die Fahrplanzeit zurück. Sie funktioniert eigenständig im WLAN. Home Assistant kannst du bei Bedarf anbinden.

Mit **Fußweg (min)** stellst du ein, wie lange du bis zur Haltestelle brauchst. Fährt der Bus in acht Minuten und du brauchst fünf Minuten zu Fuß, zeigt das Display **3 Min**. So siehst du, wann du losgehen musst. Fahrten, die du mit diesem Fußweg nicht mehr erreichst, blendet die Anzeige aus.

## Erste Einrichtung

### 1. Firmware per USB installieren

Wenn das Display schon den WLAN-QR-Code zeigt, kannst du direkt mit Schritt 2 beginnen.

1. Lade die Datei `firmware.factory.bin` auf deinen Computer. [USB-Firmware herunterladen](https://simongron.github.io/Haltestellenanzeige/firmware.factory.bin)
2. Verbinde die Anzeige über ein USB-Datenkabel mit dem Computer. Öffne [ESPHome Web](https://web.esphome.io/) in Chrome oder Edge.
3. Klicke auf **Connect** und wähle den seriellen Anschluss der Anzeige. Klicke anschließend auf **Install**, wähle die heruntergeladene Datei und bestätige die Installation. Lass das Gerät angeschlossen, bis die Installation abgeschlossen ist.

### 2. Anzeige mit dem Heim-WLAN verbinden

1. Warte beim ersten Start etwa eine Minute, bis der WLAN-QR-Code erscheint. Scanne ihn mit dem Handy, um dich mit dem Setup-Hotspot der Anzeige zu verbinden. Für die manuelle Verbindung steht das Hotspot-Passwort auf dem Display.
2. Öffne das WLAN-Portal. Falls es sich nicht automatisch öffnet, rufe im Browser `http://192.168.4.1/` auf, solange dein Handy mit dem Hotspot verbunden ist.
3. Wähle unter **Netzwerk** dein Heim-WLAN oder **Manuell eingeben**. Wenn keine Liste erscheint, gib den WLAN-Namen direkt ein. Gib das Passwort ein und tippe auf **Verbinden**. Die Anzeige benötigt ein 2,4-GHz-WLAN mit WPA2 oder WPA3, IPv4 und Internetzugang. Wenn dein Router IPv6 anbietet, nutzt die Anzeige zusätzlich IPv6. Die Einrichtung und die IP-Adresse auf dem Display bleiben bei IPv4.
4. Verbinde das Handy wieder mit deinem Heim-WLAN. Sobald auch die Anzeige verbunden ist, erscheint auf dem Display ein zweiter QR-Code für das Webmenü.

### 3. Haltestelle auswählen

Nutze die Anzeige in einem vertrauenswürdigen Heimnetz. **Das Webmenü ist nach jedem Neustart zehn Minuten lang ohne Passwort über HTTP erreichbar.** Solange noch keine Haltestelle gespeichert ist, bleibt es auch darüber hinaus offen. Während dieser Zeit können andere Geräte im selben Netz die Einstellungen ändern.

1. Scanne den zweiten QR-Code oder öffne die auf dem Display angezeigte IP-Adresse im Browser.
2. Gib unter **Suche** Ort und Namen ein, zum Beispiel `Essen Halbachstr.`, oder eine Haltestellen-ID wie `de:05113:9280`. Tippe auf **Suchen**.
3. Wähle die Haltestelle aus der Liste und tippe auf **Speichern**. Bei gleichen Namen zeigt die Liste zusätzlich die ID. Erst beim Speichern wechselt die Anzeige die Haltestelle. Die Tafel lädt die Abfahrten, sobald die Uhrzeit feststeht. Speichern startet die Zehn-Minuten-Frist nicht neu.

### 4. Optional mit Home Assistant verbinden

Öffne in Home Assistant **Einstellungen → Geräte & Dienste** und füge die entdeckte ESPHome-Anzeige hinzu. Für die manuelle Einrichtung verwende die IP-Adresse der Anzeige und Port `6053`. Halte am Gerät **BOOT etwa 5 Sekunden** und lass los. Scanne den QR-Code und füge den Schlüsseltext in Home Assistant ein. Die Schlüsselanzeige ist in den ersten zehn Minuten nach dem Start verfügbar.

Bei getrennten Netzen oder einem isolierten VLAN müssen dein Browser und Home Assistant die IP-Adresse der Anzeige erreichen können.

## BOOT-Taste bedienen

Halte bei laufender Anzeige **nur die BOOT-Taste** gedrückt. Die Aktion startet **beim Loslassen**. Für die Systeminfo kannst du beispielsweise bis zwei zählen, für den API-Schlüssel bis fünf.

| BOOT gedrückt halten | Aktion beim Loslassen |
| --- | --- |
| Kurz drücken (ab 50 ms bis unter 1 Sekunde) | Öffnet die Hilfe für 30 Sekunden. Ein weiterer kurzer Druck schließt sie. |
| 1 bis unter 4 Sekunden | Öffnet die Systeminfo für 60 Sekunden. Dort siehst du IP-Adresse, WLAN, Home-Assistant-Verbindung, Laufzeit und Webserverstatus. Bei bestehender WLAN-Verbindung und gültiger Uhrzeit startet eine Updatesuche. Das Ergebnis steht unter **Updates**. |
| 4 bis unter 10 Sekunden | Zeigt den API-Schlüssel als QR-Code und Text für bis zu 30 Sekunden. Nach Ablauf der ersten zehn Minuten seit dem Start öffnet dieser Tastendruck die Hilfe. |
| **Ab 10 Sekunden** | **Setzt die Anzeige sofort auf Werkseinstellungen zurück.** WLAN-Zugang, Haltestelle, API-Schlüssel und weitere gespeicherte Einstellungen werden gelöscht. Die Anzeige startet neu und muss erneut eingerichtet werden. |

**Webmenü später öffnen**

Öffne im Heimnetz [haltestellenanzeige.local](http://haltestellenanzeige.local/) oder die IP-Adresse aus der Systeminfo. Ist das Webmenü bereits geschlossen, drücke kurz die separate **Reset-Taste**. Die Anzeige startet mit ihren gespeicherten Einstellungen neu und öffnet das Webmenü automatisch für zehn Minuten.

## Einstellungen

WLAN-Portal und Webmenü übernehmen automatisch den hellen oder dunklen Modus des Browsers. Beide Oberflächen werden direkt von der Anzeige geladen.

- **Fahrplan** · Linien bei **Nur Linien** oder **Ohne Linien** durch Kommas trennen. Leere Listen lassen alle Linien zu. Der Fußweg wird in Minuten angegeben.
- **Anzeige** · Helligkeit und Farbe ändern. **Präfix ausblenden** kürzt mit der Eingabe `Frankfurt (Main)` den Namen `Frankfurt (Main) Hauptbahnhof` auf `Hauptbahnhof`.
- **Nachtruhe** · Das Display manuell ausschalten oder Ruhezeiten einstellen. Gleiche Start- und Endstunden deaktivieren den Zeitplan.
- **Wartung** · WLAN-Signal, Firmwareversion und Update-Status prüfen. Die Anzeige sucht beim Start und danach täglich nach Updates und installiert sie automatisch.

## Firmware aktualisieren

Die Anzeige lädt veröffentlichte Firmware automatisch per WLAN. Über die Update-Entität **Firmware** in Home Assistant kannst du den Versionsstand sehen und verfügbare Updates installieren. WLAN, API-Schlüssel und Einstellungen bleiben dabei erhalten. Lass die Anzeige während der Installation bis zum Neustart am Strom.

Der [Firmware-Workflow](.github/workflows/firmware.yml) führt bei jedem Push auf `main` zuerst beide C++-Tests aus. Nur wenn beide bestehen, baut er die Firmware und veröffentlicht sie über GitHub Pages.

## Lokal bauen und testen

Die lokale Komponente [portal_dns_ipv4](firmware/components/portal_dns_ipv4/__init__.py) beschränkt den DNS-Server des Setup-Hotspots auf IPv4. ESPHome 2026.12.2 reserviert dort bei aktiviertem IPv6 zu wenig Platz für die Antwortadresse. Der Build passt dazu eine eigene Kopie des DNS-Servers an. Im Heimnetz bleibt IPv6 verfügbar.

Ändert ESPHome die betroffenen Codezeilen, bricht der Build mit einem Prüfhinweis ab. Sobald ESPHome die Antwortadresse selbst vollständig verarbeitet, können die Komponente und ihre Einträge in [anzeige.yaml](firmware/anzeige.yaml) entfallen. Zum Prüfen mit einer noch nicht eingerichteten Anzeige den WLAN-QR-Code scannen, das automatische Öffnen des Portals prüfen und das Heim-WLAN speichern. Nach erfolgreicher Verbindung erscheint der zweite QR-Code.

Mit Python und einem C++20-Compiler kannst du die Firmware und beide Tests ohne angeschlossene Anzeige prüfen. Führe die Befehle im Projektverzeichnis aus. Der ESPHome-Build stellt auch ArduinoJson für den VRR-Test bereit.

```sh
python3 -m venv .venv
.venv/bin/python -m pip install -r requirements.txt
.venv/bin/esphome compile firmware/anzeige.yaml

build=firmware/.esphome/build/haltestellenanzeige
c++ -std=c++20 tests/board_logic.cpp -o "$build/test_board" && "$build/test_board"
c++ -std=c++20 -I"$build/managed_components/bblanchon__arduinojson/src" tests/efa.cpp -o "$build/test_efa" && "$build/test_efa"
```
