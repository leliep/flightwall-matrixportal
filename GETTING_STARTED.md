# FlightWall – Getting Started

Diese Anleitung beschreibt die grundlegende Einrichtung von FlightWall in der
Firmwareversion `3.6.1-dual-target.113` (Stand: 15. Dezember 2026). Sie führt
vom Hardwareaufbau bis zur ersten Flugzeuganzeige und erklärt auch die
optionalen Komponenten.

FlightWall arbeitet eigenständig auf dem ESP32-S3. Ein Raspberry Pi oder
FlightMatrixServer wird nicht benötigt. Die Firmware steht als MatrixPortal-
Variante mit HUB75-Anzeige und als Headless-Variante für ein ESP32-S3-N16R8-
DevKit ohne LED-Matrix zur Verfügung. Erforderlich ist lediglich eine
erreichbare ADS-B-Datenquelle im lokalen Netz oder die öffentliche
adsb.fi-Schnittstelle.

## 1. Was wird benötigt?

### Pflichtausstattung

Für die Matrixvariante:

| Komponente | Anforderung |
|---|---|
| Controller | Adafruit MatrixPortal S3 |
| LED-Matrix | zwei 64×32-HUB75-Panels mit 1/16-Scan oder ein unterstütztes 128×64-HUB75E-Panel mit 1/32-Scan |
| Gesamtanzeige | 128×32 Pixel aus zwei horizontal verketteten Panels oder 128×64 Pixel mit eigenem Build |
| Stromversorgung | stabilisiertes 5-V-Netzteil mit ausreichender Stromreserve |
| Datenkabel | passende HUB75-Verbindung; 128×64 benötigt zusätzlich die E-Adressleitung |
| Einrichtung | USB-C-Datenkabel und Rechner mit PlatformIO |
| Netzwerk | 2,4-GHz-WLAN mit Zugriff auf eine ADS-B-Quelle oder das Internet |

Für die Headless-Variante genügen ein ESP32-S3-DevKitC-1 mit N16R8-Modul,
USB-C-Datenkabel und WLAN. Die Flugzeuganzeige erfolgt unter
`http://flightwall-server.local/display`; LED-Matrix, HUB75-Kabel und
Panelnetzteil entfallen.

Das LED-Netzteil muss zur tatsächlichen Stromaufnahme der Panels passen. Eine
großzügige Reserve ist sinnvoll. Die Panels dürfen nicht über den
USB-Anschluss des MatrixPortal versorgt werden.

### Optionale Komponenten und Dienste

| Komponente | Nutzen | Ohne diese Komponente |
|---|---|---|
| BH1750 | automatische Helligkeitsregelung | manuelle Helligkeit bleibt verfügbar |
| BME280 | Raumtemperatur, Feuchte, Luftdruck und Schimmelindikator | keine lokalen Klimawerte |
| MQTT-Broker | Außenklima als Ersatz fehlender BME280-Werte sowie Wind, Böen und Regen | ohne MQTT bleiben verfügbare lokale BME280-Werte |
| zweite lokale ADS-B-Quelle | schneller Wechsel zwischen zwei Empfängern | eine Quelle genügt vollständig |
| adsb.fi | ADS-B-Empfang ohne eigenen Empfänger | lokale Quelle kann allein verwendet werden |
| adsb.im/ADSBDB | Route, Airline sowie Start und Ziel | Flugzeugdaten funktionieren ohne Route |
| OTA-Passwort | spätere Updates über WLAN | Updates erfolgen weiterhin per USB |
| Smartphone/Browser | Konfiguration, Status und Web-Display | Matrix arbeitet selbstständig weiter |

## 2. Matrix anschließen

### 128×32: zwei Panels

Die beiden 64×32-Panels werden von links nach rechts verkettet:

```text
MatrixPortal HUB75 ──> IN Panel 1
OUT Panel 1 ─────────> IN Panel 2
```

Beide Panels werden direkt und parallel aus dem separaten 5-V-Netzteil
versorgt. MatrixPortal, Netzteil und Panels benötigen eine gemeinsame Masse.

Vor dem Einschalten prüfen:

1. Das Datenkabel steckt am ersten Panel in **IN**, nicht in **OUT**.
2. Das zweite Kabel führt von **OUT** des ersten zu **IN** des zweiten Panels.
3. Plus und Minus der 5-V-Versorgung sind nicht vertauscht.
4. Es liegen keine 12 V oder eine andere höhere Spannung an.
5. Kabel werden nur bei ausgeschalteter Panelversorgung umgesteckt.

### 128×64: ein HUB75E-Panel

Für 128×64 gibt es einen eigenen Build für binäre ABCDE-Adressierung mit
1/32-Scan. Das Panel wird direkt an seinen **IN**-Anschluss angeschlossen und
separat mit 5 V versorgt. Es benötigt die fünfte Adressleitung **E auf GPIO 21**.
Beim unterstützten Aufbau liegt E auf HUB75-Pin 8; den **8/16-Jumper auf 8**
einstellen und die Verbindung stromlos prüfen. Bei Nachbauten die tatsächliche
Verdrahtung kontrollieren. Die Größe allein garantiert keine Kompatibilität.

Der 128×64-Build enthält den Rot-Blau-Tausch des getesteten Panels; das
128×32-Image enthält diesen Tausch nicht. Details zum getesteten Panel und
zur Verkabelung stehen in der [README](README.md#hardware).

## 3. Firmware erstmals installieren

### PlatformIO vorbereiten

Benötigt werden:

- Git
- Visual Studio Code mit PlatformIO-Erweiterung oder PlatformIO Core
- ein USB-C-Kabel, das Daten übertragen kann

Repository laden und die lokale Zugangsdaten-Datei anlegen:

```bash
git clone https://github.com/leliep/flightwall-matrixportal.git
cd flightwall-matrixportal
cp include/secrets.h.example include/secrets.h
```

In `include/secrets.h` die erstmaligen WLAN-Daten eintragen:

```cpp
constexpr char WIFI_SSID[] = "mein-wlan";
constexpr char WIFI_PASSWORD[] = "mein-wlan-passwort";

#define OTA_PASSWORD "mein-sicheres-ota-passwort"
#define MQTT_PASSWORD ""
```

Hinweise:

- Das OTA-Passwort ist optional, muss bei Verwendung aber mindestens acht
  Zeichen lang sein. Es kann später auch in der Webkonfiguration gesetzt,
  geändert oder deaktiviert werden.
- Das MQTT-Passwort ist nur erforderlich, wenn ein geschützter MQTT-Broker
  verwendet wird.
- `include/secrets.h` wird von Git ignoriert und darf nicht veröffentlicht
  werden.
- WLAN-Zugangsdaten lassen sich später über die Webseite ändern und bleiben
  bei Firmwareupdates erhalten.

128×32-MatrixPortal-Firmware bauen und per USB übertragen:

```bash
pio run -e adafruit_matrixportal_esp32s3
pio run -e adafruit_matrixportal_esp32s3 -t upload
```

128×64-MatrixPortal-Firmware bauen und übertragen:

```bash
pio run -e adafruit_matrixportal_esp32s3_128x64
pio run -e adafruit_matrixportal_esp32s3_128x64 -t upload
```

Headless-Firmware für das ESP32-S3-N16R8-Board bauen und übertragen:

```bash
pio run -e esp32s3_n16r8_headless
pio run -e esp32s3_n16r8_headless -t upload
```

Wenn mehrere USB-Geräte angeschlossen sind, den Port zuerst anzeigen und beim
Upload ausdrücklich angeben (hier als Beispiel unter macOS):

```bash
pio device list
pio run -e esp32s3_n16r8_headless -t upload \
  --upload-port /dev/cu.usbmodem101
```

Der normale Upload behält bereits gespeicherte WLAN- und
Anwendungseinstellungen. Ein zuvor verwendetes Board startet deshalb nach dem
Flashen gegebenenfalls sofort mit seiner alten Konfiguration. Ein vollständiges
Löschen ist nur für eine bewusst fabrikneue Einrichtung erforderlich und
entfernt alle gespeicherten Einstellungen.

Bei Problemen liefert der serielle Monitor weitere Informationen:

```bash
pio device monitor -b 115200
```

## 4. WLAN-Ersteinrichtung

Sind die in `secrets.h` eingetragenen WLAN-Daten erreichbar, verbindet sich
der Controller automatisch. Die Konfiguration ist anschließend normalerweise
unter folgender Adresse erreichbar:

```text
http://matrixportal.local/
```

Beim Headless-Server lautet die Adresse entsprechend
`http://flightwall-server.local/config`.

Funktioniert der Name im eigenen Netz nicht, kann die im Router oder seriellen
Monitor angezeigte IP-Adresse verwendet werden.

### Einrichtungsnetz als Rückfallweg

Kann keine Verbindung zum gespeicherten WLAN hergestellt werden, öffnet der
Controller sein eigenes WLAN. Die Matrix zeigt dessen Namen, Passwort und die
Konfigurationsadresse an.

| Einstellung | Wert |
|---|---|
| WLAN-Name | `FlightWall-Setup-…` |
| Passwort | `flightwall` |
| Adresse | `http://192.168.4.1/` |

Mit diesem WLAN verbinden, die Adresse öffnen und unter **WLAN-Zugang** das
gewünschte Heimnetz eintragen. Nach dem Speichern startet der Controller neu
und verbindet sich mit dem neuen WLAN.

Mit **WLANs suchen** lässt sich eine nach Empfangsstärke sortierte Liste der
erkannten Netze öffnen. Die Auswahl übernimmt die SSID in das weiterhin frei
editierbare Eingabefeld. Versteckte WLANs können direkt eingetragen werden.

## 5. Grundkonfiguration

Nach dem ersten erfolgreichen Aufruf der Konfigurationsseite sollten die
folgenden Bereiche in dieser Reihenfolge geprüft werden.

### Sprache

Deutsch oder Englisch auswählen. Die Einstellung gilt für Matrix,
Konfigurationsseite, Status, Diagnose und Web-Display.

### Konfiguration bedienen

Ab `.105` hat `/config` eine Bereichsnavigation: am Desktop links, auf dem
Telefon als Auswahl oben. Standort, Anzeige, Datenquellen, Wetter und Netzwerk
sind getrennt. Eingaben bleiben beim Wechsel erhalten. **Änderungen speichern**
in der unteren Leiste aktiviert sie, **Verwerfen** lädt nach Rückfrage die
zuletzt gespeicherten Werte neu. Fehler öffnen den betroffenen Bereich.
Ab `.107` bleibt Speichern auch ohne erkanntes Änderungsereignis möglich,
etwa bei automatisch ausgefüllten WLAN-Daten im Einrichtungsmodus.
Ab `.108` erscheinen notwendige Rückfragen direkt innerhalb der Webseite
mit **OK** und **Abbruch**, auch im Captive-WLAN-Anmeldefenster.
Ab `.106` bleibt die Ruheauswahl auch bei der nativen Browser-Ereignisfolge
korrekt erhalten. Ungültige WLAN-/OTA-Zugangsdaten und nicht unterstützte
Dienstadressformate weisen den Speicherversuch vor jeder Übernahme zurück.

Unter **Anzeige & Radar** sind Flugzeugseiten und Ruheanzeige getrennt.
**Tests & Wartung** enthält Verbindungstests und Sicherungen. Tests speichern
keine Einstellungen; ADS-B prüft die bereits gespeicherten Quellen. Routen-
und MQTT-Tests können die Formularwerte verwenden. Netzwerk-/OTA-Änderungen
werden vor dem nötigen Neustart ausdrücklich angekündigt.

### Einstellungsprofile

Unter `/config` können bis zu acht benannte Einstellungsprofile angelegt werden.
**Als neues Profil speichern** sichert die aktuellen Formularwerte. Ein Profil
im Pulldown auswählen, **Profil laden** und danach **Änderungen speichern**
aktiviert die geladenen Werte ohne Neustart. Überschreiben, Umbenennen und Löschen
speichern die Profilliste unmittelbar. Profile gehören zur Konfigurationssicherung.

Ab `.113` werden Profile im vorhandenen Dateispeicher abgelegt und belegen
keinen großen NVS-Einstellungsblock mehr. Bisherige NVS-Profile werden automatisch
übernommen; die alte Kopie wird erst nach geprüfter Speicherung entfernt.
Bei einem neuen, noch nicht eingerichteten Dateispeicher weist der Profilbereich
auf die ausdrückliche Einrichtung unter `/lookups` hin. Ein bereits lesbares
Dateisystem wird dabei erhalten. Vor einem Downgrade auf ältere Firmware eine
aktuelle Konfigurationssicherung mit den Profilen herunterladen.

Anzeige, Radar, Filter, Helligkeit, Nachtruhe und aktueller Standort werden erfasst;
die aktuelle Standortauswahl wird beim Aktivieren aktualisiert. Andere Standorte,
WLAN, OTA, MQTT, Quelladressen und Lookup-Ergänzungen bleiben außerhalb der Profile.
Bereits ungespeicherte Änderungen an diesen Formularfeldern werden beim normalen
Speichern weiterhin übernommen. Profile gelten für den jeweiligen Controller und Build.

### Standort und Ausrichtung

Unter `/config` lassen sich bis zu **16 Standortprofile** mit Bezeichnung,
Koordinaten, Höhe und Blickrichtung anlegen und per Pulldown auswählen.
Flughafen-Vorlagen aus den vorhandenen Lookups werden im Umkreis von **150 km**
angeboten. Sie sind Ausgangspunkte, kein vollständiges Flugplatzverzeichnis;
Höhe und Blickrichtung für den tatsächlichen Aufstellort prüfen.
**Änderungen übernehmen** aktualisiert das Profil im Formular, erst
**Änderungen speichern** speichert und aktiviert die Auswahl. Jeder
Controller behält seine eigenen Standorte. Die Bezeichnung erscheint auch im
Webdisplay sowie in den Titeln von Status und Konfiguration.

Eintragen beziehungsweise kontrollieren:

- Breitengrad des Aufstellorts
- Längengrad des Aufstellorts
- Höhe über Normalnull in Metern
- Blickrichtung der Matrix in Grad, wobei Norden `0°` entspricht
- gewünschter normaler Anzeigeradius in Kilometern

Die Standortdaten werden für Entfernung, Blickrichtung, vertikalen Blickwinkel,
CPA, adsb.fi-Abfragen und die Luftdruckkorrektur benötigt. Die mitgelieferten
Standardwerte gehören zum ursprünglichen Aufbau und sollten an einem anderen
Standort geändert werden.

### ADS-B-Quelle

Es stehen drei Quellen zur Auswahl:

1. erste frei konfigurierbare lokale Quelle
2. zweite frei konfigurierbare lokale Quelle
3. öffentliche adsb.fi-Quelle

Für einen lokalen readsb-/dump1090-Empfänger wird dessen `aircraft.json`
eingetragen, beispielsweise:

```text
http://mein-adsb-empfaenger/data/aircraft.json
```

Port und Pfad hängen von der Installation des Empfängers ab. Die gewünschte
Quelle als **aktiv** auswählen und den **ADS-B-Verbindungstest** ausführen.
Empfangene Flugzeuge und geeignete Kandidaten sollten danach im Status
erscheinen.

Bei adsb.fi erzeugt FlightWall die konkrete URL automatisch aus Standort und
Radius. Dafür benötigt der Controller Internetzugang.

### Filter

Für den Einstieg empfiehlt sich:

- Sport- und Kleinflugzeugfilter zunächst ausgeschaltet lassen, wenn die
  korrekte Datenverarbeitung kontrolliert werden soll.
- Maximalhöhenfilter zunächst ausschalten oder großzügig einstellen.
- Nach erfolgreichem Test beide Filter nach Wunsch aktivieren.

Transpondernotfälle mit `7500`, `7600` oder `7700` umgehen Radius und Filter
immer. Erkannte Special Types werden innerhalb des doppelten normalen Radius
bevorzugt berücksichtigt.

Sind mehrere Transpondernotfälle gleichzeitig vorhanden, wechselt die zentrale
Auswahl ungefähr alle zehn Sekunden. Matrix und Web-Display zeigen dadurch
dieselbe wechselnde Auswahl; die Rotation funktioniert auch auf einem
Headless-Controller.

### Matrixseiten

Die acht Flugzeugseiten können einzeln aktiviert, sortiert und mit einer
Anzeigedauer versehen werden. Für einen ersten Test genügen beispielsweise:

- Kompaktansicht
- Radaransicht
- Airline und Route
- CPA und Sondertyp

Danach können Flughafennamen, Freitext und weitere Ansichten ergänzt werden.
Der Radar-Kreis entspricht unverzerrt dem konfigurierten Auswahlradius. Die
maßstabstreue Umgebung wird links und rechts bis zum Matrixrand fortgesetzt.
Auf 128×32 gibt es eine eigene, standardmäßig aktivierte **Radar-Ruheanzeige**,
unabhängig von der Radarseite während der Flugzeuganzeige. Ab `.99` zeigt sie
links bis zu vier Callsigns, rechts den nach rechts versetzten Radar-Kreis in
unveränderter Größe. Alle drei Sekunden werden ein Ziel und sein Callsign
hervorgehoben; lange Namen werden gekürzt und längere Listen blättern weiter.
Für ein leeres
Display ohne Flugzeug Wetter, Radar-Ruheanzeige und andere Ruheanimationen
abschalten; dann bleibt nur das Betriebs-Pixel links unten. Während Nachtruhe
blinkt es nicht.

Auf 128×64 sind großzügige Vollbildseiten mit wechselndem Radar oder eine
geteilte Ansicht wählbar. Im Leerlauf kann das Radar ausgeschaltet, automatisch
in der unteren Hälfte mit Wetter darüber oder über die volle Höhe angezeigt
werden. Ist bei automatischer Wahl Wetter abgewählt, verwendet das Radar die
volle Höhe. Dort zeigt eine Callsign-Zeile sichtbare Ziele außerhalb des
Suchradius und hebt alle drei Sekunden ein Ziel hervor.

Der Radar-Umlauf ist als **Punkt oder Strich** wählbar. Das Intervall reicht
von 0 bis 10 Sekunden; `0` schaltet den Umlauf aus. Seine Dauer ist getrennt
von **0,8 bis 4 Sekunden** in 0,1-Sekunden-Schritten einstellbar. Optional
lassen sich Bodenverkehr ausblenden und punktierte 60-Sekunden-Spuren anzeigen.
Auf der Headless-Variante zeigt das responsive Webdisplay denselben
Radar-Ausschnitt in kompakter Form unterhalb der aktuellen Flugzeugdaten.
Mit dem integrierten Matrixtest lassen sich Farben, Pixel, Linien, Schriften
und Special-Symbole unabhängig von einem realen Flugzeug kontrollieren.

Unter **Matrixausrichtung** kann **Automatisch / Normal / 180°** gewählt werden.
Die Automatik verwendet den LIS3DH der Platine und ist für eine umgekehrte
Platinenmontage invertierbar. Sie schaltet nach etwa zwei Sekunden stabiler
Lage um; bei flacher Lage, Bewegung oder fehlendem Sensor bleibt die letzte
gültige Drehung erhalten. Ohne vorherige gültige Lage gilt die bisherige
manuelle Einstellung. Bestehende Einstellungen bleiben beim Update erhalten.
Die Statusseite zeigt Sensorerkennung und tatsächliche Drehung.

Weitere Matrixoptionen sind eine auf **125 nutzbare
Spalten** angepasste Darstellung bei defektem rechten Rand und eine
Startanzeige mit Version, Standort, Blickrichtung und optionaler IP-Adresse. Matrix-Regen
und Weihnachts-Ruheanzeige sind standardmäßig aus. Weihnachten bietet Baum,
unregelmäßig wachsenden Schnee, Schlitten und Flugzeug sowie optional einen
Flugsaurier. Nach etwa drei Minuten aktiver Weihnachtsanzeige räumt ein
Schneeräumer mit gelben Doppelblitzen von zufällig links oder rechts.
Fluganzeigen und Nachtruhe haben Vorrang und pausieren den Schneeaufbau.

### Helligkeit und Nachtruhe

Ohne BH1750 wird eine feste Helligkeit eingestellt. Zusätzlich können
Nachtruhe, Ein-/Ausschaltzeit und sanfte Seitenübergänge konfiguriert werden.

Die Option **Helligkeit über Taster ändern** ist standardmäßig aktiviert.
Ist sie ausgeschaltet, bleiben Webbedienung und BH1750-Regelung nutzbar.
Bei aktiver Option haben die Tasten am MatrixPortal folgende Funktion:

- **UP:** manueller Modus und heller
- **DOWN:** manueller Modus und dunkler
- **UP + DOWN:** Helligkeitsautomatik aktivieren

## 6. Optionale Routenauflösung

Die Flugzeuganzeige benötigt keinen Routendienst. Wenn **Routen ergänzen**
aktiviert ist, fragt FlightWall zuerst den konfigurierten Primärdienst ab –
standardmäßig adsb.im. Wird dort keine Route gefunden, kann ADSBDB als
kostenloser Fallback verwendet werden.

Der Fallback:

- benötigt kein Konto und keinen API-Schlüssel,
- wird nur bei fehlender Primärroute abgefragt,
- prüft Callsign, Position, Höhe und Flugbewegung auf Plausibilität,
- hält seine Ergebnisse höchstens sechs Stunden im RAM,
- schreibt ADSBDB-Routen nicht in den permanenten Cache.

Auch Ergebnisse des Primärdienstes werden geprüft und höchstens sechs Stunden
verwendet. Unplausible Routen bleiben leer, anstatt eine wahrscheinlich
falsche Verbindung anzuzeigen. Die Flughafenkoordinaten stammen aus dem
gemeinfreien OurAirports-Datensatz und sind bereits in der Firmware enthalten.

Mit **Routendienst testen** kann ein Callsign direkt geprüft werden. Die
Statusseite zeigt anschließend auch die verwendete Routenquelle.

## 7. Optionaler BH1750

Der BH1750 regelt die Matrixhelligkeit anhand des Umgebungslichts. Im aktuellen
Aufbau wird er am zusätzlichen I²C-Bus angeschlossen:

| BH1750 | MatrixPortal S3 |
|---|---|
| VIN | 3,3 V |
| GND | GND |
| SDA | A1 / GPIO 3 |
| SCL | A2 / GPIO 9 |

Die Adressen `0x23` und `0x5C` werden automatisch erkannt. Nach dem Anschluss:

1. Controller neu starten.
2. Im Status prüfen, ob Luxwerte erscheinen.
3. Unter **Helligkeit** die Lux-Schwellen und zugehörigen Stufen einstellen.
4. Die Automatik auf der Webseite oder mit **UP + DOWN** aktivieren.

Fehlt der Sensor oder fällt er aus, verwendet FlightWall weiterhin die
gespeicherte manuelle Helligkeit.

## 8. Optionaler BME280

Der BME280 ergänzt lokale Klimadaten:

- Umgebungstemperatur in °C
- relative Luftfeuchte
- auf Meereshöhe umgerechneter Luftdruck
- Taupunkt und Schimmelindikator

Er wird automatisch unter `0x76` und `0x77` gesucht. Unterstützt werden:

- derselbe I²C-Bus GPIO 3/9 wie beim BH1750 oder
- der STEMMA-QT-Bus GPIO 16/17

Bei einer losen Breakout-Platine 3,3 V verwenden, sofern deren Hersteller
nicht ausdrücklich eine eigene 5-V-taugliche Spannungsregelung angibt. BH1750
und BME280 können gemeinsam am I²C-Bus betrieben werden, solange ihre Adressen
nicht kollidieren.

Nach dem Anschluss im Status kontrollieren, ob Temperatur, Feuchte,
Stationsdruck und reduzierter Luftdruck plausible Werte liefern. Für die
Umrechnung auf Meereshöhe muss die konfigurierte Standorthöhe stimmen.

Die Option **Wetterdaten anzeigen, wenn kein Flugzeug in der Nähe ist** schaltet
die gesamte Wetterseite ein oder aus. Ohne MQTT zeigt sie nur die verfügbaren
BME280-Werte.

## 9. Optionale MQTT-Wetterdaten

Über einen Mosquitto-kompatiblen Broker können beide Varianten auch ohne
BME280 Wetterwerte beziehen. Unter `/config` Broker, Port, gegebenenfalls
Benutzer/Passwort und die benötigten Topics einstellen. Nicht benötigte
Topics können leer bleiben. **MQTT-Verbindung testen** startet einen
passwortgeschützten Hintergrundtest. Dafür muss ein OTA-Passwort mit mindestens
acht Zeichen gespeichert sein; die Anmeldung erfolgt als `admin` mit diesem
Passwort.

| Messwert | Beispiel beziehungsweise voreingestelltes Topic | Einheit |
|---|---|---|
| Außentemperatur | `zons/weather/outTemp_C` | °C |
| Außenfeuchte | `zons/weather/outHumidity` | % relative Feuchte |
| Stationsdruck | `zons/weather/pressure_mbar` | hPa/mbar |
| Außentaupunkt | `zons/weather/dewpoint_C` | °C |
| Windrichtung | `wetter/windrichtung` (Beispiel) | Grad oder kurze Himmelsrichtung |
| Windgeschwindigkeit | `wetter/wind_kmh` (Beispiel) | km/h |
| Böengeschwindigkeit | `wetter/boeen_kmh` (Beispiel) | km/h |
| Regen heute | `wetter/regen_heute_cm` (Beispiel) | cm, für die Anzeige in mm umgerechnet |

Die Payload enthält eine einzelne Zahl ohne Einheit oder JSON-Hülle;
Temperatur und Taupunkt dürfen negativ sein. MQTT-Werte verfallen nach
15 Minuten ohne gültige Nachricht. Frische lokale BME280-Werte haben pro
Messwert Vorrang. Die Wetterseite kann bereits verfügbare Teilwerte anzeigen.

Die **Stationshöhe der MQTT-Wetterstation** ist unabhängig vom Controller-
Standort einzustellen (Voreinstellung 40 m). Sie dient ausschließlich zur
Meereshöhenkorrektur des MQTT-Stationsdrucks; der BME280 verwendet die lokale
Standorthöhe. Für Taupunktberechnungen werden keine unterschiedlichen
Messorte gemischt.

**Sobald Temperatur oder Feuchte aus MQTT stammen, ist das Schimmelrisiko
N/A.** Diese Werte gelten als Außenklima. Nur ein frisches lokales BME280-
Temperatur-/Feuchtepaar wird für die Schimmelbewertung verwendet.

Die Wetter-Ruheanzeige muss eingeschaltet sein. Auf 128×64 zusätzlich die
automatische/untere Radar-Ruheansicht wählen, um Wetter oben und Radar unten
zu sehen; eine ausdrücklich gewählte Vollbild-Radaransicht ersetzt Wetter.
MQTT-Empfang und Statuswerte laufen unabhängig vom Anzeige-Schalter weiter.
Bei MQTT-Ausfall bleiben ADS-B und die übrigen Funktionen nutzbar.

## 10. Weboberfläche und Web-Display

Die wichtigsten Adressen sind:

| Adresse | Funktion |
|---|---|
| `http://matrixportal.local/` | Weiterleitung zur Statusseite |
| `http://matrixportal.local/status` | automatisch aktualisierter Status und Diagnose |
| `http://matrixportal.local/config` | Konfiguration ohne automatische Aktualisierung |
| `http://matrixportal.local/display` | FlightWall-Web-Display für iPhone, Tablet und Desktop |
| `http://matrixportal.local/api/display` | aktuelle Anzeigedaten als JSON |
| `http://matrixportal.local/api/status` | vollständige Diagnose als JSON |
| `http://matrixportal.local/unknown-codes.json` | unbekannte Airport-/Airline-Codes herunterladen |
| `http://matrixportal.local/journal.json` | heutiges Flugzeugjournal als JSON herunterladen |
| `http://matrixportal.local/journal.csv` | heutiges Flugzeugjournal als CSV herunterladen |
| `http://matrixportal.local/specials.json` | heutige Special-Chronik als JSON herunterladen |
| `http://matrixportal.local/specials.csv` | heutige Special-Chronik als CSV herunterladen |
| `http://matrixportal.local/update` | Web-OTA, sofern aktiviert |

Das Web-Display ist optional. Es zeigt dieselben aktuellen Flugdaten in einem
responsiven Browserlayout; die LED-Matrix funktioniert unabhängig davon.
Ein Klick auf ein Flugzeug im Webradar wählt es für die Anzeige aus. Nach
60 Sekunden ohne weitere Aktion kehrt die normale Auswahl zurück.
Die Konfigurationsseite zeigt die aktuelle IP-Adresse bereits im WLAN-Bereich.
Im Netzwerkstatus stehen zusätzlich Hostname, tatsächlich verbundenes und
gespeichertes WLAN, Signalqualität, Gateway, Subnetz, DNS, Kanal und
MAC-Adresse. Dieselben Angaben sind auch in `/api/status` verfügbar.
Bei mehreren Headless-Controllern mit identischem mDNS-Namen sollte jeweils die
IP-Adresse aus dem Router verwendet werden.

Die Statusseite enthält außerdem eine flüchtige Tagesstatistik. Sie zählt bis
zu 4096 eindeutige, frische Flugzeuge und gliedert bis zu 256 Specials nach
Art. Gesamtzahl, Special-Anteil, Erfassungsbeginn und Kapazitätsgrenzen werden
angezeigt. Der Reset erfolgt bei lokalem Datumswechsel und bei jedem Neustart.
Zusätzlich führt die Software ein flüchtiges Journal mit bis zu 256 tatsächlich
angezeigten Flugzeugen einschließlich Zeit, Route, Klassifizierung,
Minimalentfernung und Minimal-CPA. Die Statusseite zeigt die neuesten 64
Einträge; JSON- und CSV-Download enthalten das vollständige Journal. Es wird
zusammen mit der Tagesstatistik gelöscht.
Die zusätzliche Special-Chronik erfasst alle erkannten Sonderflugzeuge – auch
wenn ein anderes Flugzeug ausgewählt wurde. Status, Webdisplay und Downloads
zeigen außerdem die Begründung für die aktuelle Flugzeugauswahl.

ADS-B-Meldungen mit eindeutigem Bodenstatus werden als **steht** (bis 3 km/h),
**rollt** oder bei fehlender Geschwindigkeit als **am Boden** gekennzeichnet.
Stehende Flugzeuge verdrängen keine Überflüge. Rollende Flugzeuge werden nur
ausgewählt, wenn im konfigurierten Radius kein geeignetes fliegendes Flugzeug
vorhanden ist.

### Lookup-Ergänzungen ohne Firmwareupdate

Unter `/config` können die vorhandenen Lookup-Ergänzungen als JSON gesichert
und aktualisierte Ergänzungen manuell hochgeladen werden. Die gemeinsame
Datei enthält Airportnamen mit Koordinaten und optionaler Höhe sowie
Airlinenamen. Ein Upload ersetzt die Ergänzungsdatei: vorhandene Einträge
zuerst zusammenführen, statt sie versehentlich zu verlieren. Kein Neustart
oder Firmwarebau ist nötig. Anschließend Lookup-Version und unbekannte Codes
auf jedem Controller kontrollieren.

Das Hilfsmittel `tools/research_lookup_extensions.py` liest die angegebenen
Controller, erhält vorhandene Ergänzungen und erstellt Datei plus Prüfbericht
mit Quellen und Konflikten. Es lädt nichts hoch. Aufruf und Dateiformat stehen
in der [README](README.md#übersetzungstabellen-pflegen).

## 11. OTA optional aktivieren

Das erste Image muss per USB installiert werden. Für spätere Updates kann ein
mindestens acht Zeichen langes `OTA_PASSWORD` in `include/secrets.h` gesetzt
oder unter **Firmware-Updates** in der Webkonfiguration gespeichert werden.

Der GitHub-Workflow erzeugt drei getrennte Actions-Artefakte:

| Hardware | Actions-Artefakt | lokaler BIN-Pfad |
|---|---|---|
| Matrix 128×32 | `flightwall-matrixportal-s3` | `.pio/build/adafruit_matrixportal_esp32s3/firmware.bin` |
| Matrix 128×64 | `flightwall-matrixportal-s3-128x64` | `.pio/build/adafruit_matrixportal_esp32s3_128x64/firmware.bin` |
| Headless N16R8 | `flightwall-esp32s3-n16r8-headless` | `.pio/build/esp32s3_n16r8_headless/firmware.bin` |

Unter **Actions → erfolgreicher PlatformIO-Build → Artifacts** das passende
ZIP laden. Die drei Images dürfen nicht vertauscht werden. Getaggte
**Releases** enthalten derzeit nur 128×32 und Headless samt `SHA256SUMS.txt`;
für 128×64 das eigene Actions-Artefakt oder den lokalen Build verwenden.
`main` kann neuer als das letzte Release sein.
Öffentliche GitHub-Builds enthalten absichtlich kein privates Startpasswort;
nach der ersten USB-Installation wird es deshalb einmal im Browser gesetzt.

### Update über die Webseite

1. Das zur Hardware passende Image aus der Tabelle laden oder mit dem richtigen Environment bauen.
2. `http://matrixportal.local/update` öffnen.
3. Mit Benutzer `admin` und dem OTA-Passwort anmelden.
4. Das passende Release-Image oder die lokal gebaute `firmware.bin` auswählen.
5. Upload und automatischen Neustart abwarten.

### Update direkt mit PlatformIO

```bash
export MATRIXPORTAL_OTA_PASSWORD='mein-sicheres-ota-passwort'
pio run -e adafruit_matrixportal_esp32s3_ota -t upload
```

Vor jedem Neustart oder OTA die Listen **Unbekannte Airports** und
**Unbekannte Airlines** auf allen Controllern prüfen und mit **Codes herunterladen (.json)**
sichern. Neue Codes vor dem Neustart in Lookup-Ergänzungen oder den generierten
Firmware-Grundbestand übernehmen; Airports benötigen auch Koordinaten.
Konfiguration und vorhandene Lookups vorher separat herunterladen. Die Datei enthält beide Listen und mögliche Überlaufzähler; der
Download löscht keine Codes. Die Beobachtungen befinden sich nur im flüchtigen
Speicher und gehen beim Neustart verloren.

## 12. Erster Funktionstest

Eine erfolgreiche Grundeinrichtung ist an folgenden Punkten erkennbar:

- Matrix startet ohne dauerhaftes Fehlerbild.
- WLAN-Status zeigt **verbunden**.
- Konfigurationsseite ist über Namen oder IP-Adresse erreichbar.
- ADS-B-Verbindungstest ist erfolgreich.
- Status zeigt empfangene Flugzeuge und – abhängig von Radius und Filtern –
  geeignete Kandidaten.
- Bei einem Flugzeug im Radius erscheinen Callsign und Flugdaten auf der
  Matrix.
- Der Routentest liefert entweder eine Route oder die klare Meldung, dass für
  dieses Callsign keine Route gefunden wurde.
- Der Matrixtest zeigt Farben, Linien, Text und Symbole ohne auffällige
  Störpixel.

## 13. Häufige Probleme

### Konfigurationsseite nicht erreichbar

- IP-Adresse im Router nachsehen.
- `http://matrixportal.local/config` und die numerische IP-Adresse mit `/config` testen.
- Prüfen, ob das Einrichtungsnetz `FlightWall-Setup-…` aktiv ist.
- Bei weiterhin laufender Matrix nicht sofort mehrfach zurücksetzen; zunächst
  offene Browserclients schließen und erneut versuchen.

### ADS-B verbunden, aber kein Flugzeug sichtbar

- Anzeigeradius vergrößern.
- Kleinflugzeug- und Maximalhöhenfilter vorübergehend ausschalten.
- Standortkoordinaten prüfen.
- Im Status **Empfangen / Kandidaten** vergleichen.
- Kontrollieren, ob die aktive ADS-B-Quelle die gewünschte ist.

### Falsche Richtung oder falsche Angabe „weit/oben“

- Blickrichtung der Matrix kontrollieren.
- Standortkoordinaten und Höhe über Normalnull korrigieren.
- Grenzwert für den vertikalen Blickwinkel prüfen.

### BME280 oder BH1750 fehlt im Status

- Versorgungsspannung und gemeinsame Masse prüfen.
- SDA und SCL nicht vertauschen.
- Sensoradresse prüfen.
- Controller nach dem Verkabeln neu starten.

### Flackern, falsche Farben oder Störpixel

- stabiles 5-V-Netzteil und kurze, sichere Stromleitungen verwenden,
- Masseverbindung kontrollieren,
- HUB75-Kabel und IN/OUT-Richtung prüfen,
- Helligkeit reduzieren,
- integrierten Matrixtest ausführen.

## 14. Abschluss-Checkliste

- [ ] Passende Panelvariante und Firmware gewählt; Panel(s) separat mit 5 V versorgt
- [ ] Bei 128×64: 1/32-Scan, E-Leitung und Jumper geprüft
- [ ] Firmware erfolgreich per USB installiert
- [ ] WLAN verbunden und Konfigurationsseite erreichbar
- [ ] Standort, Höhe und Blickrichtung angepasst
- [ ] ADS-B-Quelle ausgewählt und getestet
- [ ] Radius und Filter sinnvoll eingestellt
- [ ] gewünschte Matrixseiten aktiviert und sortiert
- [ ] Helligkeit und gegebenenfalls Nachtruhe eingestellt
- [ ] optionale Sensoren im Status erkannt
- [ ] optionales MQTT auf aktuelle Werte geprüft
- [ ] OTA-Passwort sicher gesetzt oder OTA bewusst deaktiviert
- [ ] Matrix- und Routentest ausgeführt

Weitere technische Details, Diagnosemöglichkeiten und Pflegehinweise enthält
die [vollständige README](README.md).
