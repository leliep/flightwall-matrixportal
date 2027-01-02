# FlightWall MatrixPortal

FlightWall zeigt Flugzeuge aus ADS-B-Daten auf einer LED-Matrix und im Browser.
Der ESP32-S3 übernimmt Auswahl, CPA-Berechnung, Routenauflösung, Radar,
Wetterdaten und Webbedienung selbstständig. Ein zusätzlicher FlightWall-Server
ist nicht erforderlich.

**Firmware: `3.6.1.152` · Dokumentation: 2. Januar 2027**

Drei Builds werden gemeinsam gepflegt:

| Hardware | Anzeige | PlatformIO-Environment |
|---|---|---|
| MatrixPortal S3, zwei verkettete 64×32-Panels | 128×32 Pixel und Webdisplay | `adafruit_matrixportal_esp32s3` |
| MatrixPortal S3, unterstütztes 128×64-Panel | 128×64 Pixel und Webdisplay | `adafruit_matrixportal_esp32s3_128x64` |
| ESP32-S3-DevKitC-1 N16R8 | Webdisplay, ohne LED-Matrix | `esp32s3_n16r8_headless` |

Ab `3.6.1.152` verwenden alle drei Ziele dieselbe Versionskennung ohne
`dual-target`. Der frühere Zusatz bezeichnete die zwei Hardwareplattformen;
die konkrete Hardwarevariante bleibt separat in Status, OTA und Release-Manifest
angegeben. Historische Kennungen und Git-Tags behalten ihre Namen.

Die Images sind **nicht austauschbar**. Beide Matrixgrößen verwenden vier Bit
Farbtiefe je Farbkanal (4096 RGB-Farben), einen vorbereiteten DMA-Transfer
und den optimierten 13-µs-Timerpfad. Die Bedienoberfläche ist auf Deutsch und Englisch verfügbar.

![FlightWall-Webdisplay mit Flugzeugtyp, Route und CPA](docs/images/flightwall-web-display-2026-11-16.png)

*Beispielaufnahmen aus dem Betrieb. Flugwerte sind Momentaufnahmen;
Anordnung und verfügbare Optionen können von der aktuellen Oberfläche abweichen.*

## Inhalt

- [Schnellstart](#schnellstart)
- [Hardware und Verkabelung](#hardware-und-verkabelung)
- [Flugzeugauswahl und Routen](#flugzeugauswahl-und-routen)
- [Matrixanzeige und Radar](#matrixanzeige-und-radar)
- [Wetter und MQTT](#wetter-und-mqtt)
- [Webbedienung und Profile](#webbedienung-und-profile)
- [Konfigurationsoptionen](#konfigurationsoptionen)
- [Installation und Updates](#installation-und-updates)
- [Lookup-Daten pflegen](#lookup-daten-pflegen)
- [Diagnose und Fehlersuche](#diagnose-und-fehlersuche)
- [Entwicklung und Projektstruktur](#entwicklung-und-projektstruktur)
- [Zugangsschutz und Grenzen](#zugangsschutz-und-grenzen)

Weitere Anleitungen:

- [Getting Started](GETTING_STARTED.md): Aufbau und Ersteinrichtung
- [PlatformIO](PLATFORMIO.md): Build, Tests und technische Einzelheiten
- [Changelog](CHANGELOG.md): Versionshistorie
- [GitHub Actions](https://github.com/leliep/flightwall-matrixportal/actions/workflows/build.yml): Builds aller drei Varianten
- [Releases](https://github.com/leliep/flightwall-matrixportal/releases): veröffentlichte Versionsstände

## Schnellstart

1. Passenden Controller und bei Matrixbetrieb ein unterstütztes Panel auswählen.
2. Repository laden und `include/secrets.h.example` nach `include/secrets.h` kopieren.
3. Eigene WLAN-Daten eintragen und den passenden Build per USB installieren.
4. `/config` öffnen, Standort, Blickrichtung, Radius und ADS-B-Quelle einstellen.
5. Unter `/status` Datenempfang und optionale Sensoren beziehungsweise MQTT prüfen.
6. `/display` als Browseranzeige öffnen oder die Matrixseiten konfigurieren.
7. Eine Konfigurationssicherung herunterladen und geschützt aufbewahren.

Details zu USB, WLAN-Einrichtung und optionalen Komponenten stehen in
[Getting Started](GETTING_STARTED.md). Gespeicherte Einstellungen bleiben bei
normalen Firmwareupdates erhalten.

<a id="hardware"></a>

## Hardware und Verkabelung

### Matrixcontroller

- MatrixPortal S3 mit kompatibler HUB75-Belegung
- entweder zwei horizontal verkettete 64×32-Panels mit **1/16-Scan**
- oder das unterstützte **128×64-HUB75E-Panel mit 1/32-Scan**
- ausreichend dimensioniertes, stabilisiertes **5-V-Netzteil** für die Panels
- passende Daten- und Stromkabel sowie gemeinsame Masse

![FlightWall mit zwei verketteten 64×32-Panels](IMG_4482.png)

Die 128×32-Variante wird so verbunden:

```text
MatrixPortal HUB75 → IN Panel 1
OUT Panel 1       → IN Panel 2
```

Beide Panels werden parallel vom Netzteil versorgt. Panelstrom nicht aus USB
beziehen; vor Änderungen an Kabeln oder Jumpern die Versorgung abschalten.
Indoor-Panels benötigen Schutz vor Tropf- und Kondenswasser. Die Software kann
Feuchtigkeitsschäden nicht ausgleichen.

Für 128×64 ist der Build auf das Panel **P2-1515-128X64-32S-S2 mit ICN2037BP**
abgestimmt. Es benötigt binäre ABCDE-Adressierung. Die **E-Leitung ist GPIO 21**;
bei E auf HUB75-Pin 8 muss der 8/16-Jumper des Controllers auf 8 stehen.
Pinbelegung und Kabeldurchgang insbesondere bei Nachbauten prüfen.
Andere Scanverfahren, insbesondere 1/8-Scan, sind kein direkt unterstützter Ersatz.

Die Firmware verwendet folgende GPIO-Zuordnung:

| Signal | 128×32 | 128×64 |
|---|---:|---:|
| R1 / G1 / B1 | 42 / 41 / 40 | 40 / 41 / 42 |
| R2 / G2 / B2 | 38 / 39 / 37 | 37 / 39 / 38 |
| A / B / C / D | 45 / 36 / 48 / 35 | 45 / 36 / 48 / 35 |
| E | nicht verwendet | 21 |
| CLK / LAT / OE | 2 / 47 / 14 | 2 / 47 / 14 |

Der Rot-Blau-Tausch im 128×64-Build gehört zur Anpassung an dieses Panel.
Er verändert weder den 128×32-Build noch die Farben des Webdisplays.

### Headless-Controller

Ein ESP32-S3-DevKitC-1-kompatibles Board mit **N16R8-Modul** arbeitet ohne
HUB75-Panel. USB versorgt das Board; die Anzeige läuft auf Smartphone,
Tablet oder Desktop unter `/display`. Die integrierte RGB-LED meldet den Status.

| Geschlossenes Gehäuse | Offener Aufbau |
|---|---|
| <img src="docs/images/flightwall-headless-case-2026-11-16.jpeg" alt="FlightWall-Headless-Controller im geschlossenen Gehäuse mit RESET-/BOOT-Tasten und sichtbarer Status-LED" width="320"> | <img src="docs/images/flightwall-headless-open-2026-11-16.jpeg" alt="Geöffneter FlightWall-Headless-Controller mit ESP32-S3-N16R8 und USB-Stromversorgung" width="320"> |

[Video der laufenden Matrixanzeige](IMG_4794.mov)

### Optionale Sensoren

| Sensor | Funktion | Anschlüsse und Erkennung |
|---|---|---|
| BH1750 | automatische Matrixhelligkeit | Matrix: SDA GPIO 3, SCL GPIO 9; Adressen `0x23` / `0x5C` |
| BME280 | Temperatur, Luftfeuchte, Luftdruck | Matrix: Suche an GPIO 3/9 und GPIO 16/17; Headless: SDA 16, SCL 17; Adressen `0x76` / `0x77` |
| LIS3DH auf der Controllerplatine | automatische 180°-Ausrichtung | nur Matrixvarianten; ohne erkannten Sensor bleibt die manuelle beziehungsweise zuletzt gültige Ausrichtung |

Sensoren und MQTT sind optional. Ein fehlender BH1750 führt zur gespeicherten
manuellen Helligkeit. Die interne ESP32-Temperatur dient der Diagnose und ist
keine Raumtemperaturmessung.

### RGB-Status-LED und Betriebspunkt

| Anzeige | Bedeutung |
|---|---|
| Orange beim Start | Firmware startet |
| Türkis blinkend | Einrichtungs-WLAN aktiv |
| Blau blinkend | WLAN-Verbindungsaufbau |
| Grün mit kurzem hellerem Herzschlag | Normalbetrieb |
| Orange blinkend | ADS-B-Daten fehlen oder sind veraltet |
| Violett | Firmwareupdate |
| Rot blinkend | Fehler |
| Rot schnell blinkend | Transpondernotfall |
| Kurzer gelber Impuls | manueller Webzugriff |

Die LED lässt sich ausschalten, schwach oder normal betreiben; Nachtruhe dimmt
sie zusätzlich. Automatische Statusabfragen erzeugen keine Aktivitätsimpulse.
Die tatsächliche NeoPixel-Belegung muss zum verwendeten Board passen.

Der **Betriebspunkt auf der Matrix** ist davon unabhängig. Er blinkt ganz unten
links ausschließlich bei sonst leerer Anzeige: weiß bei gültigen ADS-B-Daten,
rot bei Abruffehlern. Bei Nachtruhe oder ausgeschaltetem Display bleibt er aus.

## Flugzeugauswahl und Routen

### ADS-B-Quellen und Auswahl

Lokale Ersatzquellen werden nur übernommen, wenn ihre Antwort mindestens eine
frische Position im Radar-Erfassungsbereich des aktuellen Standorts enthält.
Diese Prüfung erfolgt vor Sportflugzeug-, Höhen- und Bodenfiltern. Ein leerer
lokaler Ersatzfeed gilt als nicht nachgewiesen geeignet; die bevorzugte Quelle
und die standortgebundenen adsb.fi-Abfragen dürfen gültig leer sein. Bei einem
Fehler ohne geeigneten Ersatz werden alte Ziele nur innerhalb der bestehenden
Alterungsgrenzen weitergeführt; es werden keine entfernten Daten als Erfolg
veröffentlicht.

Die **ADS-B-Quellendiagnose** auf `/status` und `adsb_sources` in `/api/status`
zeigen Abrufe, HTTP-/Transportstatus, geografische Prüfung und den letzten
Fehler jeder Quelle. Erfolge löschen diese Fehler nicht. Sie bleiben bis zum
Neustart oder nächsten Fehler derselben Quelle erhalten; Fehlerstandort und
Alter sind angegeben. Die Diagnose schreibt keine zusätzlichen Flashdaten.

Zur Wahl stehen zwei frei konfigurierbare lokale Quellen im readsb-/dump1090-
Format sowie die externe [adsb.fi-API](https://adsb.fi/). Lokale Empfänger werden
regulär alle fünf Sekunden abgefragt. Für adsb.fi stimmen sich bis zu acht
FlightWall-Controller im selben lokalen Netz automatisch über Zeitfenster ab:
zwei Sekunden Abstand zwischen den Fenstern, bei vier Controllern ein eigener
Takt von acht Sekunden. Die Abstimmung benötigt eine gültige Uhrzeit und
lokale UDP-Broadcasts auf Port 47753; unterschiedliche Standorte sind möglich.
Während der Abstimmung wartet die externe Abfrage, ohne einen Quellenfehler zu
erzeugen. Die Statusseite zeigt Gruppe, Zeitfenster und Wartezeit.

HTTP 429 pausiert weitere adsb.fi-Abfragen für 30, 60, 120, 240 und höchstens
300 Sekunden bei Wiederholung. Ein längeres gültiges `Retry-After` wird bis
maximal 24 Stunden berücksichtigt. Pausen werden im lokalen Netz geteilt;
erfolgreiche Abrufe nach Ablauf setzen die Wiederholungsstufe zurück. Lokale
Ersatzquellen bleiben unter dem geografischen Schutz verfügbar. Einzelne
Controller können ebenfalls pausieren und versetzt starten; über getrennte
LAN-Segmente ist keine gemeinsame Zeitfensterabstimmung garantiert.

Für adsb.fi wird die URL aus Standort und Radius
gebildet. Optionales Failover wechselt bei Fehlern auf eine andere konfigurierte
Quelle und prüft die bevorzugte Quelle regelmäßig erneut.

Die automatische Auswahl berücksichtigt:

- Entfernung und aktuellen Anzeigeradius; erkannte Specials dürfen im doppelten Radius liegen
- frische Positionsdaten
- optionalen Kleinflugzeug- und Höhenfilter
- höchste Priorität für Transpondernotfälle

Unter den geeigneten fliegenden Zielen wird das nächstgelegene gewählt.
Stehende Bodenziele werden nicht ausgewählt. Rollende Flugzeuge können
erscheinen, wenn kein geeignetes fliegendes Flugzeug im normalen Radius vorliegt.
Die Anzeige unterscheidet `steht`, `rollt` und `am Boden`.

Aus Position, Geschwindigkeit und Track werden **CPA** – die voraussichtlich
kleinste Entfernung – und die Zeit dorthin berechnet. In den letzten drei Minuten
vor dem CPA erscheint ein Countdown in Sekunden.

### Specials und Notfälle

Die Klassifizierung umfasst Military, German Airforce, Bundespolizei, Polizei,
Regierung, Hubschrauber, Luftschiff und A380. Sie verwendet ADS-B-Metadaten und
gezielte Rufzeichenregeln. Beispielsweise wird `VANTA02` als Luftwaffe erkannt,
`GRIFN05` als Military und `MILAN7M` als **FRU / Sécurité civile**, Special-Klasse
**Regierung**. Ein ähnlicher Wortanfang allein genügt nicht für diese Zuordnungen.
Kennzeichen-Callsigns wie `UPP1088` werden nicht als Airlinepräfix behandelt.
Die vollständigen Regeln stehen in [CallsignClassifier.hpp](include/CallsignClassifier.hpp)
und [AircraftProcessor.cpp](src/AircraftProcessor.cpp).

| Squawk | Anzeige | Bedeutung |
|---|---|---|
| `7700` | Emergency | allgemeiner Notfall |
| `7600` | Radio | Funkausfall |
| `7500` | Hijack | Entführung |

Notfälle umgehen Radius-, Höhen- und Kleinflugzeugfilter. Eine eigene Alarmseite
bleibt unabhängig von der normalen Seitenauswahl verfügbar. Bei mehreren Notfällen
wechselt die Auswahl alle zehn Sekunden; Matrix und Webdisplay verwenden dieselbe Auswahl.

### Flugverfolgung mit Flugphasen

Auf `/display`, `/config` und `/status` gibt es eine eigene **Flugverfolgung**.
Sie ist nach dem Start ausgeschaltet. Ein ADS-B-Rufzeichen wie `DLH123`
eingeben oder **Aktuellen Flug verfolgen** wählen; eine kommerzielle Flugnummer
wie `LH123` wird nicht automatisch in ein ADS-B-Rufzeichen übersetzt.
Als Dauer stehen 15 Minuten, 60 Minuten, 3 Stunden, 24 Stunden oder bis zum
Beenden zur Wahl. **Beenden**, ein Radar-Klick, Ablauf oder Neustart führen
zur normalen Auswahl zurück. Gespeicherte Einstellungen und Profile bleiben
unverändert; ein aktiver Transponder-Notfall hat Vorrang.

Das Ziel wird auch außerhalb des Suchradius ausgewählt. Fehlt es im frischen
Gebietsfeed, erfolgt ungefähr alle 30 Sekunden eine gezielte
[adsb.fi-Rufzeichenabfrage](https://github.com/adsbfi/opendata/blob/main/README.md).
Sie benutzt die gemeinsamen Zeitfenster und 429-Pausen und erzeugt keinen
unabhängigen Abfragetakt. Datenquelle und Fehler sind im Verfolgungsstatus sichtbar.
Nach 45 Sekunden ohne neue Position erscheint **Signal verloren**; eine nicht
gefundene Maschine bleibt **Warte auf Position**. Empfangslücken werden nicht
als Landung interpretiert. Das Rufzeichen wird nach dem ersten Fund an die
Transponderkennung gebunden; mehrere gleichzeitig gefundene Kennungen werden
als uneindeutig gemeldet.

Der erste Fund zeigt zunächst den sicheren Grundzustand, etwa **In der Luft**
oder **Rollt**. Mehrere aufeinanderfolgende Meldungen ergeben Steigflug,
Reiseflug oder Sinkflug. **Ist gestartet / Ist gelandet** erfordert einen
beobachteten Boden-Luft-Wechsel. **Startet vermutlich**, **Landeanflug vermutl.**
und **Landet vermutlich** bleiben ausdrücklich Schätzungen anhand von Bewegung,
Flughafennähe und Höhe. Es handelt sich nicht um bestätigte Betriebsdaten eines
Flughafens. Länder, britische Landesteile und Meeresgebiete werden offline aus
vereinfachten [Natural-Earth-Karten](https://www.naturalearthdata.com/about/terms-of-use/)
bestimmt und mit einer Näherungskennzeichnung angezeigt; Küsten und Grenzen
sind keine Navigationsdaten. Quelldateien und Herkunft stehen unter
`data/flight_regions.json` und `data/flight_regions.sources.json`.

Die Verfolgung zeigt **Entfernung**, **Richtung zum Flugzeug** (Peilung/Himmelsrichtung
und Winkel relativ zur eingestellten Blickrichtung) sowie **Flugrichtung über Grund**
(gemeldeter Kurs und Himmelsrichtung). Die Peilung wird aus der letzten frischen
Position und dem **aktiven Standortprofil** berechnet; ein Standort- oder
Blickrichtungswechsel benötigt keine neue ADS-B-Position. Der Flugkurs stammt
unabhängig davon aus `track`; bei fehlendem Kurs oder stehendem Bodenverkehr
bleibt er unbekannt. Bei Signalverlust werden alle Navigationswerte ausgeblendet.

Beide Matrixgrößen wechseln alle acht Sekunden zwischen **Suchseite** und
**Statusseite**. Auf **128×64** zeigt die Suchseite die Entfernung groß, daneben
einen deutlichen Richtungspfeil und darunter die relative Zielrichtung sowie den
kleineren Flugkurs. Die absolute Peilung bleibt im Web. Die Statusseite zeigt
Flugphase, verfügbares Ziel mit Code/Name, Region und groß dargestellte Höhe/Geschwindigkeit. **128×32** behält
seine beiden kompakten Verfolgungsseiten; auf der Statusseite wechseln Zielcode
und Region alle vier Sekunden, sofern ein Ziel verfügbar ist. Gradzeichen werden auf beiden Größen
als kleine Pixelringe gezeichnet; sie hängen nicht vom Zeichensatz ab.
Im Web steht das verfügbare Ziel in einer eigenen Zeile. Fehlende, verworfene oder
nicht eindeutig einem aktiven Streckenabschnitt zuordenbare Mehrstopp-Routen
erzeugen keine Zielangabe. Bei Signalverlust wird sie ausgeblendet.
Im Web stehen dieselben drei Navigationswerte im Bereich Flugverfolgung; im Webdisplay ist
der Flugkurs zusätzlich beim Flugverlauf beschriftet. Die bestehenden Layouts
bleiben bei ausgeschalteter Verfolgung erhalten. API: `GET /api/flight-tracking`, geschütztes `POST` mit
`action=start|current|stop`, `callsign`, `minutes=0..1440` und
`X-FlightWall-Tracking: 1`. `/api/status` und `/api/display` liefern dasselbe
Objekt unter `flight_tracking`. Tracking schreibt keine Einstellungen in NVS.

### Routen und Cache

Der optionale Hauptdienst ist `http://adsb.im/api/0/routeset`. Die Firmware
verwendet eine FlightWall-Clientkennung und sammelt bis zu acht Callsigns für
gemeinsame POST-Abfragen. Sammelzeit und Mindestabstand zwischen den Batches
betragen 30 Sekunden. Währenddessen steht die Route auf `pending`; Radar,
ADS-B-Verarbeitung, MQTT und Webbedienung laufen weiter.

Der optionale [ADSBDB](https://www.adsbdb.com/)-Fallback ergänzt fehlende Routen
über HTTPS. Antworten werden auf Callsign und Flugposition geprüft; führende
Nullen in Flugnummern werden beim Vergleich normalisiert. Unplausible Antworten
werden verworfen. Bei `unavailable` oder `rejected` erfolgt mit aktuellen
ADS-B-Daten frühestens nach 60 Sekunden ein erneuter Versuch.

Vollständige Multi-Hop-Routen werden angezeigt. Geschlossene Umläufe erscheinen
auf Kompaktseiten ohne doppeltes Endziel, etwa `DUS<>BUD`.
Flughafennamen und Koordinaten stammen aus eingebauten Tabellen und optionalen
Lookup-Ergänzungen; ein Laufzeitabruf von OurAirports ist nicht erforderlich.

| Cacheinhalt | Gültigkeit |
|---|---:|
| gefundene Primärroute | 6 Stunden |
| ADSBDB-Fallbackroute, nur RAM | bis zu 6 Stunden |
| keine gefundene Route | 1 Stunde |
| militärisches oder behördliches Einsatzrufzeichen | 30 Minuten |

RAM- und Flash-Routencache haben jeweils 32 Plätze. ADSBDB-Ergebnisse bleiben im
RAM. Kehrt ein Callsign nach längerer Unterbrechung zurück oder gehört es zu einem
anderen Flugzeug, wird der bestehende Eintrag vor einer neuen Abfrage entfernt.
Die Cacheverwaltung auf `/status` erlaubt Prüfen, gezieltes Löschen, erneutes
Abfragen und Leeren. Der manuelle Routentest arbeitet ohne Cache, verwendet den
**Controllerstandort als Prüfposition** und zeigt auch verworfene Antworten.

## Matrixanzeige und Radar

### Startanzeige und Flugzeugseiten

Nach erfolgreicher WLAN-Anmeldung zeigt die Matrix einmalig etwa sechs Sekunden
Softwareversion, Standort, Blickrichtung und optional IP-Adresse. Die IP-Zeile
ist abschaltbar. Display-Aus, Nachtruhe, Einrichtungsnetz und Notfälle werden berücksichtigt.

| Seite | Inhalt |
|---|---|
| Flugdaten | Callsign, Entfernung, Richtung, Höhe und Steig-/Sinkindikator |
| Airline und Route | Betreiber, Routencodes und Geschwindigkeit |
| CPA und Sondertyp | CPA, Bewegung, Klassifizierung und ausführlicher Flugzeugtyp |
| Flughafennamen | Codes und Namen einschließlich Zwischenstopps |
| Freitext | eigener Text mit einstellbarer Scrollgeschwindigkeit |
| Kompaktansicht | Typ, Kerndaten, Richtung, Route und CPA |
| Kompakt + Flughäfen | Kerndaten mit dynamischer Namenszeile |
| Radaransicht | Ziele, Auswahlradius, Blickrichtung und Radarspuren |

Seiten lassen sich einzeln wählen, mit Auf-/Ab-Tasten sortieren und auf 2–60 Sekunden
einstellen. Unbrauchbare oder leere Inhalte werden übersprungen. Typdetailzeilen
auf „CPA und Sondertyp“ und Flughafen-Namenszeilen verwenden bei Überlänge
einen Vorlauf mit schnellem Rücklauf; die Seitendauer wird dafür bei Bedarf
verlängert. Freitext hat eine eigene Geschwindigkeitswahl.

**128×32:** Die gewählten Flugzeugseiten rotieren über die gesamte Matrix.
Das Radar im Ruhezustand wird unabhängig von der Radarseite bei Flugverkehr gewählt.

**128×64:** Wahlweise großzügige Vollbildseiten mit automatisch dazwischen
angezeigtem Vollbildradar oder geteilte Ansicht mit Informationen oben und
Radar unten. In der Vollbildansicht muss die Radarseite für die Zwischenanzeigen
nicht zusätzlich angehakt werden. Steig-/Sinkindikatoren und Blickrichtungspfeil
haben reservierte Bereiche.

### Radar und Flugnummern

Der Kreis kennzeichnet den normalen Anzeigeradius; außerhalb liegende Ziele
bleiben im gleichen Maßstab bis zu den Displayrändern sichtbar. Die Blickrichtung
zeigt nach oben. Bis zu 64 Flugzeugpunkte werden dargestellt.

| Farbe | Grundbedeutung |
|---|---|
| Cyan | normales Flugzeug |
| Gelb | ausgewähltes oder gerade hervorgehobenes Ziel |
| Violett | Special |
| Orange | Bodenverkehr |
| Rot blinkend | Transpondernotfall |
| Grün im Zentrum | eigener Standort |

Notfall- und Auswahlmarkierungen haben Vorrang. Bodenverkehr einschließlich
seiner Spuren lässt sich nur für das Radar ausblenden; die reguläre Flugzeugauswahl
wird dadurch nicht verändert. Punktierte Spuren zeigen beobachtete Positionen
der letzten **60 Sekunden**. Sie sind abschaltbar, flüchtig und verwenden PSRAM.

**Radius im Radar anzeigen** blendet den eingestellten Suchradius klein und grau
rechts unten auf der LED-Matrix ein, z. B. `10 km` oder `10.5 km`. Bei der
128×64-Callsign-Fußzeile steht er darüber. Die Option ist zunächst aktiviert,
abschaltbar und Bestandteil der Einstellungsprofile; sie verändert weder
Radarmaßstab noch Auswahlradius. Notfallziele haben Vorrang.

Der Umlauf ist als **Punkt oder Strich** wählbar. Das Intervall zwischen den
Umlaufstarts beträgt 1–10 Sekunden; `0` schaltet den Umlauf aus. Ein Umlauf dauert
0,8–4,0 Sekunden. Ist seine Dauer länger als das Intervall, folgt der nächste
Umlauf ohne Pause. Start und Ende liegen auf dem 12-Uhr-Pixel.

Im alleinigen Ruhe-Radar ohne angezeigtes Flugzeug werden Callsigns wechselnd
hervorgehoben und mit ihren Zielen farblich verbunden:

- **128×32:** links bis zu vier Einträge, der Kreis steht rechts.
- **128×64:** wahlweise Fußzeile oder linke Liste mit bis zu sieben Einträgen
  und zwei Pixeln Abstand. Der Kreis bleibt klein; im Vollbild sind auch Ziele
  ober- und unterhalb des Kreises sichtbar.

<a id="weihnachts-ruheanzeige"></a>

Der optionale **Flugzeug-Finder** unter **Anzeige & Radar** zeigt nach einem
Radarklick acht Sekunden lang die relative Richtung, einen Richtungspfeil,
den ungefähren Höhenwinkel und den Countdown bis zur nächsten Annäherung.
Die eingestellte Blickrichtung und Standorthöhe sind seine Referenz.
128×32 wechselt zwischen Richtung und Messwerten, 128×64 zeigt alles gemeinsam.
Fehlende Höhenwerte werden ausgelassen. Danach kehrt die normale Anzeige
zurück. Die manuelle Auswahl endet wie bisher nach 60 Sekunden.
Der Finder ist standardmäßig aus und wird in Betriebsprofilen gespeichert.

Wetterwerte erhalten Trendpfeile, sobald genügend vergleichbare Messungen
vorliegen. Temperatur und Feuchte verwenden 15 Minuten, Luftdruck eine Stunde.
**↑** bedeutet steigend, **↓** fallend und **→** weitgehend stabil.
Geglättet wird über zwei Minuten, beim Druck über fünf Minuten.
Als Änderungsschwellen gelten 0,3 °C bzw. zwei Prozentpunkte pro 15 Minuten
und 0,5 hPa pro Stunde. Im Webdisplay und auf der Statusseite erscheint beim
Druck auch die Änderungsrate in hPa/h. Die Historie liegt im PSRAM und beginnt
nach Neustart, Quellenwechsel, Standortwechsel oder veralteten Daten neu.
Bis dahin erscheint der Messwert ohne Trendpfeil.

### Ruheanzeigen und Nachtruhe

Unter **Anzeige & Radar → Ruheanzeige** stehen Leer, Wetter, Radar, Matrix-Regen
und Weihnachten zur Wahl. Auf 128×64 kombiniert Wetter die obere Wetterhälfte
mit Radar unten; die Radarwahl verwendet die volle Höhe. Einstellungen aus
Betriebsprofilen können auch vorhandene Kombinationen wiederherstellen.
Die Ruheanzeige erscheint nur, wenn kein Flugzeug angezeigt wird.

Matrix-Regen ist ein grüner Zeichenregen über die gesamte Fläche. Weihnachten
zeigt einen seitlich angeordneten Baum, funkelnde Lichter und unregelmäßig
fallenden Schnee. Der Schnee sammelt sich am Boden, bis ein Schneeräumer ihn
von einer zufällig gewählten Seite hinausschiebt. Schlitten und Flugzeug fliegen
abwechselnd vorbei. Das größere Rentier galoppiert mit bewegten Beinen.
Flugzeug, Schlitten, Flugsaurier und Einhorn wählen für jeden Vorbeiflug eine
zufällige Richtung. In freien Lücken watschelt gelegentlich ein Pinguin durch den
Schnee, hält kurz an und winkt zweimal mit dem Flügel. Ein Schneemann taucht auf, blinzelt und hebt seinen Hut. Ein
Weihnachtswichtel fliegt auf einem Stern und hinterlässt goldene Funken.
Die Weihnachtseule landet im Baum, blinzelt und fliegt weiter. Ein blauer
Elefant stapft durch den Schnee. Auf 128×64 hält er kurz an und hebt den Rüssel.
Eine Giraffe hält beim Vorbeischreiten kurz an, dreht den Kopf und wackelt mit
den Ohren. Die Auftritte nutzen nacheinander die freien Zeitfenster. Flugsaurier
und Einhorn sind separat zuschaltbar und standardmäßig aus. Gelegentlich fällt
ein Geschenk aus dem Schlitten, hüpft zweimal und bleibt im Schnee liegen,
bis das Räumschild es erreicht und aus dem Bild schiebt.

Unter **Anzeige & Radar → Ruheanzeige → Flughafentafel** lässt sich ein
Flughafen für die Anzeige auswählen. Die Tafel verwendet passende, bereits
beobachtete Flüge aus dem Tagesjournal. Sie zeigt die letzte Beobachtungszeit,
das Rufzeichen und die Richtung zum Ziel bzw. vom Herkunftsflughafen.
128×32 wechselt zwischen einzelnen Flügen, 128×64 zeigt bis zu drei pro Seite.
Beim Wechsel klappen die geänderten Zeichen einzeln um.
Ohne passenden Eintrag erscheint eine Warteanzeige. Die Tafel ist
standardmäßig aus und gibt der regulären Flugzeuganzeige Vorrang.

Ein Kettenbagger fährt durch den Schnee, ein Pferd trabt vorbei, und ein
Hubschrauber landet mit einem Päckchen. Das Päckchen bleibt bis zur nächsten
Räumfahrt liegen. Der Hubschrauber ist seltener zu sehen. Ein Engel mit
Heiligenschein fliegt aus beiden Richtungen durchs Bild. Auf 128×64 schwebt
er über der Baumspitze, winkt und lässt goldene Funken fallen.

Unter **Anzeige & Radar → Figur zur Vorschau** lässt sich jede Weihnachtsfigur
einzeln auf der Matrix abspielen, auch bei deaktiviertem Weihnachtsmotiv.
Die Vorschau endet automatisch und speichert keine Einstellungen. Nachtruhe,
Display-Aus und Notfallanzeige haben Vorrang.

Die Nachtruhe schaltet die Matrix standardmäßig ganz aus. Mit „Niedrigste
Helligkeit“ läuft die gewählte Anzeige auf der kleinsten Helligkeitsstufe weiter.
Nach Ablauf übernimmt wieder die manuelle oder automatische Regelung.
Eine sonst leere Matrix zeigt nur den Betriebspunkt unten links; während
Nachtruhe oder Display-Aus blinkt auch dieser nicht.

### Helligkeit, Ausrichtung und nutzbare Breite

Die Matrix verwendet doppelte Bildpuffer und sieben Helligkeitsstufen.
BH1750-Automatik und Helligkeitsänderung über UP/DOWN lassen sich unabhängig
voneinander aktivieren. Sind die Taster deaktiviert, wird auch die gemeinsame
Tastengeste ignoriert.

**Automatisch / Normal / 180°** bestimmt die Ausrichtung. Automatisch nutzt den
LIS3DH und schaltet nach etwa zwei Sekunden stabiler Lage um. **Automatik
invertieren** gleicht eine entgegengesetzte Montage der Controllerplatine aus.
Bewegung, flache Lage oder ein fehlender Sensor behalten die zuletzt gültige
beziehungsweise manuelle Ausrichtung bei. Das Webdisplay wird nicht gedreht.

Die optionale **125-Pixel-Darstellung** lässt die drei rechten physischen
Panelspalten unbenutzt. Die Inhalte werden innerhalb der nutzbaren Breite neu
angeordnet; es werden nicht nur Texte am Rand abgeschnitten. Sie gilt für beide
Matrixhöhen und verändert das Webdisplay nicht.

## Wetter und MQTT

Die Wetter-Ruheanzeige verwendet lokale BME280-Werte und ergänzende MQTT-Daten.
Frische lokale Messwerte haben je Messgröße Vorrang. MQTT kann Temperatur,
Luftfeuchte und Druck auch ohne lokalen Wettersensor liefern; verfügbare
Teilwerte werden angezeigt. Headless verarbeitet dieselben Wetterwerte für
Status und API, hat aber keine lokale Matrix-Wetterseite.

Alle Topics sind konfigurierbar. Voreinstellungen erwarten einfache Zahlen
ohne Einheit oder JSON-Hülle:

| Messwert | Topic | Einheit |
|---|---|---|
| Temperatur | `zons/weather/outTemp_C` | °C |
| Luftfeuchte | `zons/weather/outHumidity` | % |
| Stationsdruck | `zons/weather/pressure_mbar` | hPa / mbar |
| Taupunkt | `zons/weather/dewpoint_C` | °C |
| Windrichtung | `zons/weather/windDir` | Grad oder unterstütztes Kompasskürzel |
| Windgeschwindigkeit | `zons/weather/windSpeed_kph` | km/h |
| Böen | `zons/weather/windGust_kph` | km/h |
| Regen | `zons/weather/rain24_cm` | cm; Anzeige wird in mm umgerechnet |

MQTT-Werte verfallen nach 15 Minuten ohne gültige Nachricht. Topicwechsel
verwerfen die alten Werte. Für die Druckumrechnung gilt beim BME280 die Höhe
des Controllers, bei MQTT die getrennt einstellbare Stationshöhe, standardmäßig
40 m NHN. Taupunktberechnungen mischen keine Temperatur-/Feuchtewerte verschiedener Messorte.

**Schimmelrisiko wird nur aus frischen lokalen BME280-Temperatur-/Feuchtewerten
bewertet.** Sobald Temperatur oder Luftfeuchte aus den MQTT-Außenwerten stammen,
steht das Risiko auf **N/A**. Eine reine MQTT-Druckergänzung verhindert die lokale
Bewertung nicht. Die lokale Bewertung berücksichtigt Feuchtestufen und deren
Dauer; sie ist eine Orientierungshilfe und keine bauphysikalische Messung.

Der MQTT-Hintergrundtest prüft DNS, TCP, Anmeldung, Abonnements und gültige
Nachrichten. Er kann Formularwerte ohne Speichern testen und veröffentlicht
keine Testnachrichten. MQTT läuft unabhängig von ADS-B- und Routenabfragen.

## Webbedienung und Profile

### Seiten und Adressen

| Pfad | Funktion |
|---|---|
| `/status` | automatisch aktualisierter Zustand und Diagnose |
| `/config` | Einstellungen, Profile und Tests |
| `/display` | responsive Flugzeuganzeige mit anklickbarem Radar |
| `/update` | Web-OTA |
| `/lookups` | Lookup-Ergänzungen verwalten |
| `/api/status` | Status als JSON |
| `/api/display` | Display- und Radardaten als JSON |
| `/api/settings-profiles` | Betriebsprofile und Speicherdiagnose |
| `/api/site-airports?lat=…&lon=…` | Flughafen-Vorlagen im Umkreis von 150 km |
| `/configuration.json` | Konfigurationssicherung einschließlich Profilen |
| `/lookups.json` | vorhandene Lookup-Ergänzungen |
| `/unknown-codes.json` | unbekannte Airport- und Airline-Codes |
| `/journal.json`, `/journal.csv` | Tagesjournal herunterladen |
| `/specials.json`, `/specials.csv` | Special-Chronik herunterladen |
| `/diagnostics/crash.json` | gespeicherte Absturzdiagnose herunterladen |

`/` leitet zum Status weiter. Die Standardnamen lauten `matrixportal.local`
beziehungsweise `flightwall-server.local`. Bei mehreren Geräten desselben
Builds oder fehlender mDNS-Unterstützung die IP-Adresse beziehungsweise einen
eigenen Router-DNS-Namen verwenden.

### Konfiguration bedienen

Die sieben Bereiche heißen **Übersicht**, **Standort & Flugauswahl**,
**Anzeige & Radar**, **Datenquellen & Routen**, **Wetter**, **Netzwerk & System**
und **Tests & Wartung**. Am Desktop erfolgt die Wahl links, auf dem Telefon über
„Bereich“. Eingaben bleiben beim Bereichswechsel erhalten.

**Änderungen speichern** in der unteren Leiste aktiviert die Formularwerte.
**Verwerfen** lädt nach Rückfrage die gespeicherten Werte neu. Bestätigungen
werden als eigene Seitendialoge angezeigt und funktionieren auch im
WLAN-Anmeldefenster. WLAN- und OTA-Zugangsänderungen benötigen einen Neustart;
sonstige Betriebsänderungen normalerweise nicht.

Verbindungstests speichern keine Einstellungen: Der **ADS-B-Test prüft die
bereits gespeicherte Quelle**. Neue Quellenadressen vorher speichern.
Routen- und MQTT-Test können die aktuellen Formularwerte verwenden.
Profilverwaltung, Lookup-Upload und Sicherungswiederherstellung sind eigene,
ausdrücklich ausgelöste Speicheraktionen.

![Beispiel der Konfigurationsseite](docs/images/flightwall-configuration-2026-11-16.png)

### Standortprofile

Bis zu **16 Standorte** enthalten Bezeichnung, Koordinaten, Höhe und Blickrichtung.
Die Gruppe **Großflughäfen · 1.000 km ab Zons** ergänzt 119 Vorlagen mit
IATA-Code und Luftlinienentfernung ab Zons. Flughäfen, die bereits in der
lokalen Gruppe stehen, sind dort auswählbar. Die Zons-Vorlagen enthalten
Koordinaten und Platzhöhe aus dem [OurAirports-Datensatz](https://ourairports.com/data/).

Die separate Gruppe **Weitere Flughäfen** enthält außerdem
[Dubai International (DXB)](https://ourairports.com/airports/OMDB/) und
[Abu Dhabi / Zayed International (AUH)](https://ourairports.com/airports/OMAA/).
Die Vorlagen übernehmen Flughafenkoordinaten und Platzhöhe (19 bzw. 27 m);
die bisherige Blickrichtung bleibt erhalten. Ist ein solcher Flughafen bereits
unter den lokalen Vorlagen verfügbar, wird er nicht doppelt angeboten.
Bestehende gespeicherte Standorte werden durch ein Update nicht verändert.

Flughafen-Vorlagen aus den vorhandenen Lookups stehen innerhalb von **150 km**
zur Verfügung und erzeugen eigene Profile. Sie sind kein vollständiges
Flugplatzverzeichnis; Höhe und Blickrichtung für den tatsächlichen Aufstellort prüfen.

**Änderungen übernehmen** aktualisiert zunächst das Formular; erst
**Änderungen speichern** speichert und aktiviert den Standort. Mindestens ein
Standort bleibt erhalten. Radius, Filter und Datenquellen gehören zu den
Controller-Einstellungen und sind keine Eigenschaften eines Standortprofils.

### Betriebsprofile und dauerhafte Speicherung

Bis zu **acht Einstellungsprofile pro Controller** speichern die angezeigten
Betriebswerte: Anzeige, Radar, Filter, Helligkeit, Nachtruhe, Sprache und den
aktuellen Standort. Matrixoptionen richten sich nach dem jeweiligen Build.

- **Als neues Profil speichern** sichert die Formularwerte, ohne den laufenden Betrieb umzustellen.
- **Profil laden** füllt das Formular; **Änderungen speichern** aktiviert die Werte.
- **Überschreiben**, **Umbenennen** und **Löschen** speichern die Profilliste unmittelbar.

WLAN-/OTA-/MQTT-Zugang, MQTT-Topics, ADS-B-Quelladressen und Quellenauswahl,
Routendienst-Adresse, die übrige Standortliste und Lookup-Ergänzungen werden
nicht durch Betriebsprofile ersetzt. Noch offene andere Formularänderungen
werden beim normalen Speichern ebenfalls übernommen. Profilnamen müssen
eindeutig sein; auch eine leere Liste ist erlaubt.

Die Profile liegen zur Laufzeit im **PSRAM** und dauerhaft in **zwei eigenen,
geprüften Dateien** des vorhandenen Dateisystems: FFat bei Matrix, LittleFS bei
Headless. Generation, Prüfsummen, Commit-Abschluss und Rücklesen bestimmen den
gültigen Stand. Neue Profile und Dateizeiger benötigen keinen Platz im NVS.

Vorhandene gültige NVS-Profile werden automatisch übernommen. Der alte Schlüssel
wird erst nach geprüfter Dateispeicherung entfernt. Bei fehlgeschlagener
Übernahme bleibt eine gültige Alt-Kopie verfügbar; es wird nicht automatisch
formatiert. Ist der Dateispeicher noch nicht eingerichtet, führt der Hinweis im
Profilbereich zur ausdrücklichen Einrichtung unter `/lookups`.

Die Konfigurationssicherung enthält beide Profilarten. Bei beschädigten
Profillisten lässt sich eine gültige Sicherung wiederherstellen. Vor einem
Downgrade zusätzlich eine aktuelle Sicherung herunterladen: Firmware, die den
Dateispeicher noch nicht unterstützt, kann die neuen Profildateien nicht lesen.
`storage_diagnostic` und `nvs_diagnostic.current` unter `/api/settings-profiles`
zeigen Übernahmezustand, Dateigeneration und NVS-Belegung. Serverfehler werden
im Profilbereich als Text angezeigt.

### Flugzeug per Webradar wählen

Ein Klick oder Tippen auf einen Radarpunkt fordert dieses Flugzeug zur Anzeige
an, auch auf der angeschlossenen Matrix. Nach **60 Sekunden ohne erneute Auswahl**
übernimmt wieder die Automatik. **Automatik fortsetzen** beendet die Auswahl
sofort; ein weiterer Klick startet die Frist neu. Fehlt das Ziel in einem
folgenden erfolgreichen ADS-B-Abruf, endet die Auswahl vorzeitig. Notfälle haben
Vorrang. Die Auswahl gilt für alle Browser desselben Controllers und wird nicht gespeichert.

### Tagesjournal und Special-Chronik

Das Tagesjournal enthält bis zu 256 angezeigte Flugzeuge; die Special-Chronik
bis zu 64 erkannte Sonderflugzeuge einschließlich Entfernung, CPA und
Auswahlbegründung. **Flight-/Callsign-Einträge verlinken auf FlightAware.**
Die Tagesstatistik zählt außerdem eindeutige Flugzeuge und Specials.
Journal, Chronik und Tagesstatistik sind flüchtig und werden bei Tageswechsel
oder Neustart zurückgesetzt. JSON-/CSV-Downloads sichern den aktuellen Bestand.

![Special-Chronik mit Fluglinks](docs/images/flightwall-special-chronicle-2026-11-16.png)

<a id="liste-der-konfigurationsoptionen"></a>

## Konfigurationsoptionen

**Alle** bezeichnet beide Matrixgrößen und Headless; **Matrix** beide physischen
Matrixvarianten. Nur passende Bedienelemente werden angeboten. Die Tabellen
beschreiben den aktuellen Funktionsumfang; einige Optionen sind unter „Erweitert“
oder in zusammengefassten Auswahlen angeordnet.

### Standort und Flugzeugauswahl

| Option | Auswahl / Eingabe | Variante |
|---|---|---|
| Standortprofil | Pulldown mit bis zu 16 eigenen Profilen | Alle |
| Flughafen-Vorlage | Lokale Flughäfen bis 150 km und Großflughäfen bis 1.000 km ab Zons, jeweils nach Entfernung sortiert; zusätzlich Dubai (DXB) und Abu Dhabi (AUH). Die Auswahl legt ein Standortprofil an. | Alle |
| Standort bearbeiten | Neuer Standort, Änderungen übernehmen, Standort löschen; mindestens ein Profil bleibt erhalten | Alle |
| Standortbezeichnung | Optional, bis zu 48 Unicode-Zeichen | Alle |
| Breitengrad | −90 bis +90°, Schritt 0,000001° | Alle |
| Längengrad | −180 bis +180°, Schritt 0,000001° | Alle |
| Standorthöhe über NHN | −500 bis 9000 m, Schritt 1 m; Flughafenhöhe für den tatsächlichen Aufstellort prüfen | Alle |
| Blickrichtung | 0–359°, Schritt 1°; 0° = Norden, 90° = Osten | Alle |
| Anzeigeradius | 1–100 km, Schritt 0,5 km; Specials können im doppelten Radius ausgewählt werden | Alle |
| Blickwinkel für „weit“ | 10–45°, Schritt 1°; Grenze des vertikalen Elevationswinkels | Alle |
| Sport- und Kleinflugzeuge ausblenden | Ein / aus; erkannte Specials werden dadurch nicht ausgeschlossen | Alle |
| Maximalhöhe | 1000–100000 ft, Schritt 500 ft; wirkt bei aktivem Höhenfilter | Alle |
| Flugzeuge oberhalb der Maximalhöhe ausblenden | Höhenfilter ein / aus; Transpondernotfälle haben weiterhin Vorrang | Alle |

### ADS-B und Routendaten

| Option | Auswahl / Eingabe | Variante |
|---|---|---|
| Aktive ADS-B-Quelle | Lokale Quelle 1, lokale Quelle 2 oder adsb.fi | Alle |
| ADS-B-Adresse Quelle 1 / 2 | HTTP-/HTTPS-Adresse, jeweils bis zu 180 Zeichen; Quelle 2 darf leer bleiben | Alle |
| Automatisches Failover | Bei Fehlern andere konfigurierte Quelle versuchen; bevorzugte Quelle jede Minute erneut prüfen; lokale Ersatzquellen nur mit geografischem Nachweis | Alle |
| Routen über adsb.im ergänzen | Ein / aus | Alle |
| ADSBDB bei fehlender Route verwenden | Ein / aus | Alle |
| Routen-Dienst | HTTP-/HTTPS-Adresse, bis zu 180 Zeichen; adsb.im-Adressen werden beim Abruf gemäß Dienstvorgaben behandelt | Alle |
| Test-Callsign | Bis zu 10 alphanumerische Zeichen; beim Seitenaufruf aktuelles Callsign, sonst `DLH123` | Alle |

### Radar

| Option | Auswahl / Eingabe | Variante |
|---|---|---|
| Radius im Radar anzeigen | Kleine graue Suchradiusanzeige rechts unten; Standard ein | Beide Matrixgrößen |
| Bodenverkehr im Radar ausblenden | Ein / aus, standardmäßig aus; verbirgt Bodenziele und ihre Spuren nur im Radar | Alle |
| Radarspuren | Ein / aus; beobachtete Positionen der letzten 60 Sekunden | Alle |
| Radar-Umlauf | Punkt oder Strich | Alle |
| Umlaufintervall | Aus (`0`) oder 1–10 Sekunden zwischen Umlaufstarts | Alle |
| Dauer eines Umlaufs | 0,8–4,0 Sekunden, Schritt 0,1 Sekunden; bei längerer Dauer als dem Intervall läuft der Umlauf ohne Pause | Alle |

Das Webradar bleibt unabhängig von aktivierten Matrixseiten verfügbar.
Ein Klick oder Tippen auf einen Flugzeugpunkt wählt ihn vorübergehend für
60 Sekunden aus. Erneute Auswahl startet die Frist neu; **Automatik fortsetzen**
beendet sie. Dies ist eine vorübergehende Bedienaktion, keine gespeicherte Option.

### Sprache, WLAN und Firmwarezugang

| Option | Auswahl / Eingabe | Variante |
|---|---|---|
| Sprache | Deutsch oder Englisch | Alle |
| WLAN-Name | SSID mit 1–32 Bytes; Netzwerkscan zur Auswahl verfügbar | Alle |
| Neues WLAN-Passwort | 8–63 Zeichen; leer lässt das gespeicherte Passwort unverändert | Alle |
| Offenes WLAN | Verbindung ohne WLAN-Passwort ausdrücklich aktivieren | Alle |
| Neues OTA-Passwort | 8–63 Zeichen; leer lässt das gespeicherte Passwort unverändert | Alle |
| OTA deaktivieren | Deaktiviert den passwortgeschützten Updatezugang | Alle |

WLAN- und OTA-Zugangsänderungen werden durch einen automatischen Neustart aktiv.
Ein normaler Wechsel von Standort, Radius oder Höhenfilter benötigt keinen Neustart.

### Wetter und MQTT

| Option | Auswahl / Eingabe | Variante |
|---|---|---|
| Windwarnung | Standard aus; Böen-Grenzwert 1–300 km/h, Anfangswert 60 km/h; zehn Minuten mit Verlängerung durch neue hohe Böen | Alle |
| MQTT-Wetter aktivieren | MQTT-Wetterdaten verwenden; lokale Wetter-Ruheanzeige nur beim Matrixcontroller | Alle |
| Mosquitto-Server | Hostname oder IP-Adresse, bis zu 96 Zeichen; MQTT ohne TLS | Alle |
| MQTT-Port | 1–65535 | Alle |
| MQTT-Benutzer | Bis zu 64 Zeichen | Alle |
| MQTT-Passwort | Bis zu 96 Zeichen; leer erhält das gespeicherte Passwort | Alle |
| Topic Windrichtung | Bis zu 128 Zeichen; Richtung in Grad oder unterstütztes Kompasskürzel | Alle |
| Topic Windgeschwindigkeit | Bis zu 128 Zeichen; Wert in km/h | Alle |
| Topic Windböen | Bis zu 128 Zeichen; Wert in km/h | Alle |
| MQTT-Klimatopics | Temperatur, Feuchte, Stationsdruck und Taupunkt; konkrete Topicnamen bis 128 Bytes | Alle |
| Höhe der MQTT-Wetterstation | −500 bis 9000 m NHN; Standard 40 m, unabhängig vom Controllerstandort | Alle |
| Topic Regen heute | Bis zu 128 Zeichen; Eingang in cm, Anzeige in mm | Alle |

BME280 und BH1750 werden automatisch erkannt; ihre I²C-Adressen werden nicht
über die Konfiguration eingegeben. Sensoren und MQTT sind optional.

### Matrixdarstellung, Helligkeit und Nachtruhe

| Option | Auswahl / Eingabe | Variante |
|---|---|---|
| Display eingeschaltet | Matrixausgabe ein / aus | Matrix |
| Ruheanzeige | Leer / Betriebspunkt, Wetter, Radar, Matrix-Regen oder Weihnachten; Animationen standardmäßig aus | Matrix |
| Flugsaurier im Weihnachtsmotiv | Ein / aus, standardmäßig aus; zusätzlicher Besucher mit Flügelschlag bei aktiver Weihnachtsanzeige | Beide Matrixgrößen |
| Fliegendes Einhorn | Standardmäßig aus. Galoppiert mit verblassender Regenbogenspur durch das Weihnachtsmotiv, sobald nach einer zufälligen Wartezeit von zwei bis fünf Minuten der Himmel frei ist. | Beide Matrixgrößen |
| Status-LED | Aus, schwach oder normal | Alle |
| Matrix während der Nachtruhe | Ganz aus (Standard) oder niedrigste Helligkeitsstufe | Beide Matrixgrößen |
| Nachtruhe / Nachtabsenkung | Ein / aus; Anfang und Ende als Uhrzeit, auch über Mitternacht; gleiche Zeiten deaktivieren die Nachtruhe | Alle |
| IP-Adresse beim Start anzeigen | Ein / aus; standardmäßig ein, Version, Standort und Blickrichtung bleiben Teil der Startanzeige | Matrix |
| Radar-Ruheanzeige (128×32) | Über Ruheanzeige wählen; unabhängig von der Radarseite bei Flugverkehr | Matrix 128×32 |
| Wetter/Radar-Ruheanzeige (128×64) | Wetter oben mit Radar unten oder Radar über die volle Höhe | Matrix 128×64 |
| Flugnummern im Vollbild-Ruheradar | Unten (Standard) oder links mit bis zu sieben Einträgen und zwei Pixel Abstand; nur ohne angezeigtes Flugzeug | Matrix 128×64 |
| Seitenprofil | Bisherige Seiten (Standard) oder vereinfacht: Beobachten, Fluginformationen, Radar; die bisherige Auswahl bleibt gespeichert | Matrix |
| 128×64-Anordnung | Vollbildseiten mit wechselndem Radar (Standard) oder geteilte Ansicht; nur beim 128×64-Build | Matrix 128×64 |
| Matrixausrichtung | Automatisch / Normal / 180°; automatische Erkennung über LIS3DH | Beide Matrixgrößen |
| Automatik invertieren | Ein / aus, standardmäßig aus; gleicht die Montage der Controllerplatine aus, wirkt nur bei Automatisch | Beide Matrixgrößen |
| Defekte rechte Spalten ausblenden | 125 statt 128 nutzbare Pixel; Inhalte werden entsprechend angeordnet | Matrix |
| Sanfte Übergänge | Ein / aus | Matrix |
| Anzeigeseiten | Jede der acht normalen Matrixseiten einzeln aktivieren oder deaktivieren | Matrix |
| Seitendauer | Je Seite 2–60 Sekunden; Lauftextseiten können für einen vollständigen Vor-/Rücklauf länger sichtbar bleiben | Matrix |
| Seitenreihenfolge | Auf-/Ab-Tasten in der Seitenliste | Matrix |
| Freitext | Bis zu 128 Zeichen; ein leeres Feld überspringt die Seite | Matrix |
| Freitext-Scrollgeschwindigkeit | Langsam, mittel oder schnell | Matrix |
| Helligkeit über Taster ändern | UP/DOWN und gemeinsame Tastengeste aktivieren / deaktivieren; Standard ein | Matrix |
| BH1750-Automatik | Automatische Matrixhelligkeit ein / aus | Matrix |
| Manuelle Helligkeitsstufe | 14, 29, 43, 57, 71, 86 oder 100 % | Matrix |
| Schwelle dunkel | 1–500 Lux, Schritt 1 Lux | Matrix |
| Schwelle hell | 50–50000 Lux, Schritt 10 Lux; muss über der Dunkelschwelle liegen | Matrix |

Die Nachtruhe dimmt beim Headless-Controller die Status-LED; eine lokale
LED-Matrix ist dort nicht vorhanden. Transpondernotfälle werden unabhängig von
der normalen Seitenauswahl angezeigt. Die 125-Pixel-Option ändert die Webanzeige nicht.

### Windwarnung

Unter **Konfiguration → Wetter → Windwarnung aktivieren** kann eine Warnung
für neue Böenmeldungen eingeschaltet werden. Standard ist **aus**, der anfängliche
Grenzwert beträgt **60 km/h** und ist zwischen 1 und 300 km/h einstellbar. Das ist
ein frei wählbarer Anwendungsgrenzwert. Verwendet wird das konfigurierte
Windböen-Topic, standardmäßig `zons/weather/windGust_kph`.

Eine gültige neue Böe am oder über dem Grenzwert hält die Warnung zehn Minuten
aktiv. Jede weitere entsprechende Meldung verlängert sie um zehn Minuten ab
dieser Meldung; niedrigere Werte beenden sie nicht vorzeitig. Die Matrix blendet
vier Sekunden alle zwanzig Sekunden eine Warnseite ein, auch im Ruhebild. Das
Webdisplay zeigt währenddessen ein Banner mit Höchstböe, aktueller Windrichtung,
Grenzwert und Restzeit. Die Matrix ergänzt die aktuelle Richtung als
Kompasskürzel; 128×64 und Web zeigen außerdem den Gradwert. „Aus SW“ bedeutet,
dass der Wind aus Südwesten kommt, nicht wohin er weht. Die Richtung gehört
zur aktuellen Beobachtung und nicht zwingend zur gespeicherten Höchstböe.
Nach mehr als 15 Minuten ohne gültigen Wert oder nach einer ungültigen letzten
Richtungsmeldung erscheint „Richtung unbekannt“. Die Böenwarnung bleibt aktiv;
Richtungsmeldungen verlängern ihre Haltezeit nicht.
Transpondernotfälle, ausgeschaltetes Display und die eingestellte Nachtruhe
behalten Vorrang. Normale Seiten pausieren während der Einblendung.

Gespeicherte Retained-Nachrichten nach einem MQTT-Verbindungsaufbau und als DUP
markierte Wiederholungen lösen keine Warnung aus. Reines Neuzeichnen oder das
wiederholte Lesen derselben Meldung verlängert nichts. Ungültige, negative oder
über 500 km/h liegende Werte werden für die Warnung verworfen. Das Topic muss
aktuelle Böen einer Messperiode liefern; ein wiederholt veröffentlichtes
Tagesmaximum würde die Warnung fortlaufend verlängern. Bei einem Verbindungsabbruch
läuft eine aktive Warnung regulär aus. Es werden keine Testwerte veröffentlicht.

Die Warnung kann MQTT unabhängig vom Empfang der übrigen Wetterdaten verwenden.
Dafür werden Böen- und Windrichtungs-Topic abonniert, standardmäßig
`zons/weather/windGust_kph` und `zons/weather/windDir`. Ein leeres
Windrichtungs-Topic verhindert die Böenwarnung nicht.
Wetter-Ruheanzeige und MQTT-Wetter-Einstellung bleiben separat. Aktivierung und
Grenzwert werden mit Konfigurationen und Betriebsprofilen gesichert. Änderungen
an Grenzwert, Aktivierung oder Quelle warten auf eine neue gültige Live-Meldung.

### Vorausschauendes Routenladen

Bei aktivierter Routenauflösung lädt FlightWall auf allen Varianten bereits Routen
für bis zu vier Flugzeuge, die bei unverändertem Kurs und Tempo innerhalb von
drei Minuten in den Anzeigebereich eintreten würden. Entscheidend ist der erste
Eintritt in den Radius, nicht die spätere CPA-Zeit. Sondertypen behalten ihren
doppelten Radius; Sportflugzeug- und Höhenfilter gelten ebenfalls. Bodenverkehr,
abfliegende Flugzeuge und veraltete Positionen werden nicht vorgeladen.

Die nächsten Eintritte haben Vorrang. Pro Datenzyklus wird höchstens ein
Vorladearbeitsschritt ausgeführt, nach der normalen Auswahl und deren Route.
adsb.im nutzt weiterhin Sammelabfragen mit mindestens 30 Sekunden Abstand;
abweichende Routendienste erhalten höchstens einen Vorladeversuch je 30 Sekunden.
Einzelne fehlgeschlagene Vorladungen werden frühestens nach einer Minute erneut
versucht. Bekannte Routen verwenden den bestehenden Cache und werden beim späteren
Gebrauch erneut auf Plausibilität geprüft. Die Radardarstellung und Journale
behalten ihren bisherigen Erfassungsbereich.

Die Vorhersage nutzt nur Flugzeuge, die die gewählte ADS-B-Quelle tatsächlich
liefert. Kursänderungen und Diensteausfälle können die Route weiterhin verzögern.
Unter `/api/status` stehen Vorlauf, aktuelle Kandidatenzahl und bisherige
Vorladearbeitsschritte (`route_prefetch_*`). Es gibt keine zusätzliche Einstellung;
bei ausgeschalteter Routenauflösung ist auch das Vorladen ausgeschaltet.

### Vereinfachtes Matrix-Seitenprofil

Unter **Konfiguration → Darstellung → Bei Flugzeuganzeige → Seitenprofil**
ist zusätzlich „Vereinfacht“ wählbar. Auf beiden Matrixgrößen nutzt es die gesamte
Fläche: zuerst Flugnummer und Typ, Entfernung, Höhe mit Steig-/Sinkindikator,
Blickrichtung und CPA; anschließend Airline, Typbeschreibung, Geschwindigkeit
und Route mit Flughafennamen; danach Radar mit markiertem ausgewähltem Flugzeug.
Solange keine Route vorliegt, zeigt die Informationsseite stattdessen
Entfernung/Höhe mit Steig-/Sinkindikator und einen Blickrichtungspfeil mit CPA
(128×64) beziehungsweise Entfernung und CPA (128×32). Ein unbekanntes Routenziel
wird dabei nicht behauptet. Eintreffende Routendaten starten ihren Textlauf neu;
eine bereits gültige Route desselben Flugzeugs bleibt während einer erneuten
Abfrage sichtbar.

Specials zeigen auf beiden Datenseiten ein fest platziertes Klassensymbol neben
der Flugnummer. Auf der Informationsseite steht zusätzlich die Klassenbezeichnung
bei der Airline; lange Texte laufen innerhalb ihres reservierten Bereichs.

Beobachten dauert acht Sekunden, bei einem CPA in höchstens 30 Sekunden zwölf
Sekunden. Fluginformationen bleiben mindestens sechs Sekunden sichtbar und
warten längere Textläufe ab; das Radar folgt für vier Sekunden.

Standard bleibt „Bisherige Seiten“. Deren Auswahl, Reihenfolge, Zeiten und
128×64-Anordnung bleiben beim Umschalten gespeichert. Ruheanzeige, Nachtruhe,
Notfallvorrang und der optionale Flugzeug-Finder bleiben erhalten. Die Wahl ist
auch Bestandteil der Betriebsprofile und der Konfigurationssicherung.


### Tests, Pflege und Sicherung

Diese Schaltflächen sind Bedienaktionen und keine zusätzlichen Anzeigeoptionen.

| Aktion | Wirkung | Variante |
|---|---|---|
| WLANs suchen | Verfügbare Netze zur Auswahl anzeigen | Alle |
| ADS-B-Verbindung testen | Abruf gespeicherter Quellen im Hintergrund; speichert keine Formulareinstellungen | Alle |
| Routendienst testen | Abfrage ohne Cache; zeigt auch verworfene Antworten und HTTP-Fehlertexte | Alle |
| MQTT-Verbindung testen | Hintergrundtest mit Formularwerten, auch bei deaktivierter Wetteranzeige; speichert keine Einstellungen | Alle |
| Notfallanzeige testen | 7500, 7600 oder 7700 mit 1–3 Testflugzeugen; höchstens zwei Minuten | Alle |
| Test beenden | Laufenden Notfalltest beenden | Alle |
| Displaytest | Matrix-Prüfbilder und Typensymbole starten oder beenden | Matrix |
| Lookup-Ergänzungen verwalten | JSON-Ergänzungen herunterladen oder separat hochladen, ohne Firmwarebau und Neustart | Alle |
| Einstellungsprofile | Bis zu acht Betriebsprofile; laden, separat aktivieren, überschreiben, umbenennen oder löschen | Alle |
| Konfiguration herunterladen | JSON-Sicherung einschließlich Einstellungs-/Standortprofilen und Zugangsdaten; geschützt aufbewahren | Alle |
| Sicherung wiederherstellen | Einstellungen aus JSON übernehmen; anschließend automatischer Neustart | Alle |
| Routen-Cache verwalten | Unter `/status` Einträge prüfen, erneut abfragen oder löschen; gesamten Cache leeren | Alle |
| Firmware-Update | Passendes Firmwareimage unter `/update` installieren | Alle |
| ESP neu starten | Neustart über die Statusseite | Alle |

## Installation und Updates

### Bauen und per USB installieren

Voraussetzungen sind Git und PlatformIO Core oder VS Code mit PlatformIO.
Ein USB-Datenkabel verwenden und den Anschluss bei mehreren Geräten ausdrücklich wählen.

```sh
git clone https://github.com/leliep/flightwall-matrixportal.git
cd flightwall-matrixportal
cp include/secrets.h.example include/secrets.h
```

`include/secrets.h` lokal mit den eigenen Zugangsdaten ausfüllen. Die Datei
wird von Git ignoriert und gehört weder in Commits noch in öffentliche Sicherungen.
Das optionale OTA-Passwort dient als Startwert und kann anschließend über die
Konfiguration gesetzt oder geändert werden. Öffentliche Builds enthalten keine
privaten Zugangsdaten.

```sh
pio run -e adafruit_matrixportal_esp32s3
pio run -e adafruit_matrixportal_esp32s3_128x64
pio run -e esp32s3_n16r8_headless
```

Für den USB-Upload nur die passende Variante auswählen, beispielsweise:

```sh
pio device list
pio run -e adafruit_matrixportal_esp32s3 -t upload --upload-port /dev/cu.usbmodem101
pio device monitor -b 115200
```

Beim ersten Flashen kann die BOOT-/RESET-Sequenz des Boards erforderlich sein.
Der Bootloader-Port kann vom Port im laufenden Betrieb abweichen. Ein normaler
Upload mit unveränderter Partitionierung erhält Einstellungen und Daten;
ein vollständiges Flash-Erase löscht sie. Details stehen in [PlatformIO](PLATFORMIO.md).

### WLAN einrichten oder ändern

Kann das gespeicherte WLAN nicht erreicht werden, startet ein gerätespezifisches
**`FlightWall-Setup-…`**. Zugangsinformationen stehen auf der Matrix beziehungsweise
im seriellen Monitor. Im Einrichtungsnetz `http://192.168.4.1/` öffnen und die
WLAN-Daten unter `/config` speichern. Bei Bedarf die Adresse im normalen Browser
öffnen. SSID kann per **WLANs suchen** oder manuell eingegeben werden; ein leeres
Passwortfeld erhält das gespeicherte Passwort. Ein offenes WLAN muss ausdrücklich
gewählt werden.

![Matrix im WLAN-Einrichtungsmodus](IMG_4788.jpeg)

Der Scan läuft im Hintergrund auch im AP+STA-Modus. Nach erfolgreicher Verbindung
wird das Setup-Netz abgeschaltet. `/status` zeigt Funkmodus, AP-Zustand, Setup-SSID,
AP-IP/MAC und Scanfehler. Wiederverbindungen ändern die gespeicherten WLAN-Daten nicht.

### Firmwareimages und OTA

Die aktuellen Builds des gewünschten Commits stehen im
[GitHub-Workflow](https://github.com/leliep/flightwall-matrixportal/actions/workflows/build.yml)
unter **Artifacts**:

| Artefakt | Variante |
|---|---|
| `flightwall-matrixportal-s3` | 128×32 |
| `flightwall-matrixportal-s3-128x64` | 128×64 |
| `flightwall-esp32s3-n16r8-headless` | Headless |

Jedes enthält `firmware.bin` und das zugehörige `firmware.elf`. Lokal liegen
sie unter `.pio/build/<environment>/`. Nicht jeder Stand von `main` ist als
Release veröffentlicht; beim Download immer Version und Hardwarevariante prüfen.
Eine vorhandene Release-Datei ist nicht automatisch der aktuelle Entwicklungsstand.

**Web-OTA:** Unter `/update` mit Benutzer `admin` und dem konfigurierten
OTA-Passwort anmelden, das passende `firmware.bin` wählen und installieren.
Versorgung während des Updates nicht trennen. Danach Version, Erreichbarkeit,
Einstellungen, Profile, Lookups und Code-Listen prüfen.

![Web-OTA mit Anzeige der Hardwarevariante](docs/images/flightwall-firmware-update-2026-11-16.png)

**PlatformIO-OTA:** Passendes `_ota`-Environment verwenden. Das Passwort wird
über `MATRIXPORTAL_OTA_PASSWORD` in der Umgebung bereitgestellt, nicht in der
Befehlszeile oder im Repository:

```sh
pio run -e adafruit_matrixportal_esp32s3_ota -t upload --upload-port matrixportal.local
```

Für 128×64 lautet das Environment `adafruit_matrixportal_esp32s3_128x64_ota`,
für Headless `esp32s3_n16r8_headless_ota`. Bei mehreren gleichnamigen Geräten
eine eindeutige IP-Adresse verwenden.

Vor geplanten Softwareänderungen, OTA oder Neustarts die unbekannten Codes
aller beteiligten Controller erfassen. Neue bestätigte Codes in die Lookup-Quellen
übernehmen, bei Flughäfen auch Koordinaten und verfügbare Höhen. Anschließend
die C++-Tabellen mit den vorhandenen Generatoren neu erzeugen und validieren.
Profile, Konfiguration und vorhandene Lookup-Ergänzungen vorher sichern und erhalten.

<a id="übersetzungstabellen-pflegen"></a>

## Lookup-Daten pflegen

### Ergänzungen ohne Firmwarebau

Die Firmware enthält Flughafen- und Airline-Tabellen. Unter `/lookups` können
gemeinsame **JSON-Ergänzungen** unabhängig von der Firmware hochgeladen werden.
Sie haben Vorrang vor den eingebauten Werten. Es gibt keinen automatischen
Download; dieselbe gemeinsame Datei wird auf jedem Controller separat installiert.

1. Vorhandene Ergänzungen herunterladen und beim Zusammenführen erhalten.
2. Neue Daten prüfen, eine gültige gemeinsame Datei auswählen und hochladen.
3. Lookup-Version und unbekannte Codes auf jedem Gerät kontrollieren.

Ein Upload ersetzt den gesamten Ergänzungsbestand, benötigt aber keinen
Neustart. Leere Arrays entfernen die Ergänzungen. Die gespeicherten Codes
bleiben weiterhin aus dem eingebauten Grundbestand auflösbar, soweit dort vorhanden.
Neue Namen werden beim nächsten Verarbeitungsdurchlauf aufgelöst;
bereits geschriebene Journalzeilen werden nicht nachträglich umgeschrieben.

Format und Beispiel stehen in
[lookup_extensions.example.json](data/lookup_extensions.example.json):

```json
{
  "format": "flightwall-lookups-v1",
  "version": "example-1",
  "airports": [
    {"code": "DUS", "name": "Düsseldorf", "latitude": 51.2895,
     "longitude": 6.76678, "elevation_ft": 147}
  ],
  "airlines": [{"code": "DLH", "name": "Lufthansa"}]
}
```

Alle vier Hauptfelder sind erforderlich. Airport-Codes haben 3–4,
Airline-Codes 2–4 Großbuchstaben oder Ziffern. Namen sind gültiges UTF-8 ohne
Steuerzeichen, höchstens 28 Zeichen bei Airports und 64 bei Airlines.
Flughäfen benötigen Koordinaten und `elevation_ft` als ganze Zahl oder `null`.
Maximal 64 KiB und je 256 Einträge; Codes dürfen pro Tabelle nicht doppelt vorkommen.

Ergänzungen und Einstellungsprofile teilen sich den vorhandenen Dateispeicher,
verwenden aber getrennte Dateien. Ein lesbares Dateisystem wird bei der
Einrichtung erhalten. **Bei einem nicht lesbaren Datenträger kann die ausdrücklich
ausgelöste Einrichtung Lookup- und Profildateien löschen.** Deshalb vorhandene
Daten sichern und einen Mountfehler nicht ungeprüft durch Formatieren behandeln.
Der reguläre Upload formatiert nichts; NVS-Einstellungen und OTA-Slots bleiben erhalten.

### Unbekannte Codes recherchieren und zusammenführen

[research_lookup_extensions.py](tools/research_lookup_extensions.py) liest die
Code-Listen und Ergänzungen aller angegebenen Controller. Fehlende Namen und
Koordinaten werden aus lokalen Quellen sowie [OurAirports](https://ourairports.com/data/)
und der [FAA-Tabelle](https://www.faa.gov/air_traffic/publications/atpubs/cnt_html/chap3_section_3.html)
ergänzt. Bestehende Ergänzungen bleiben erhalten. Für jedes Gerät dessen Adresse
explizit angeben, beispielsweise:

```sh
python3 tools/research_lookup_extensions.py \
  --controller http://matrix-a.local \
  --controller http://matrix-b.local \
  --controller http://matrix-c.local \
  --controller http://headless.local \
  --version local-review \
  --output work/lookup-extensions.json \
  --report work/lookup-review.json
```

Die Namen sind Platzhalter. Passwörter werden verdeckt abgefragt. Das Werkzeug
führt ausschließlich lesende Controllerzugriffe aus und lädt nichts hoch.
Es benötigt Python 3.9 oder neuer ohne zusätzliche Python-Pakete.

Der JSON-/Markdown-Bericht nennt Quellen, Konflikte, erhaltene und neue Einträge.
Nur bei **`status: ready` und Rückgabecode 0** wird eine neue Upload-Datei
freigegeben. Bei `blocked` bleibt eine schon vorhandene Ausgabedatei unverändert
und gehört nicht zum neuen Lauf. Nicht erreichbare Geräte, Listenüberläufe,
Konflikte oder ungeklärte Zuordnungen müssen vor dem Upload geklärt werden.
Einsatzrufzeichen sind nicht automatisch Airline-Codes; keine Betreiberzuordnung raten.

### Eingebauten Grundbestand pflegen

Maßgeblich sind [Airportnamen](data/airport_names.de.json),
[Airportkoordinaten](data/airport_coordinates.json),
[Airlines](data/airline_names.de.json) und
[Flugzeugtypen](data/aircraft_type_names.json).
Generierte C++-Dateien nicht von Hand bearbeiten:

```sh
python3 tools/generate_airport_names.py
python3 tools/generate_airport_coordinates.py
python3 tools/generate_airline_names.py
python3 tools/generate_aircraft_type_names.py
python3 tools/validate_airport_names.py
python3 tools/validate_airport_coordinates.py
python3 tools/validate_airline_names.py
python3 tools/validate_aircraft_type_names.py
```

Danach alle drei Firmwarevarianten bauen und prüfen. Für reine Ergänzungen
zur Laufzeit reicht stattdessen der JSON-Upload. Eingebaute neue Codes erfordern
keinen zusätzlichen Ergänzungsupload; vorhandene externe Ergänzungen behalten Vorrang.

## Diagnose und Fehlersuche

![Anonymisierte Beispielaufnahme der Statusseite](docs/images/flightwall-status-2026-11-16.jpeg)

### Status, Routentest und Speicher

`/status` und `/api/status` zeigen unter anderem WLAN/AP, aktive ADS-B-Quelle,
aktuelles Flugzeug, Auswahlgrund, Route, MQTT, Sensoren, Laufzeit sowie Speicher-
und Stackreserven. Die Statusansicht aktualisiert ihre Daten, ohne geöffnete
Diagnosebereiche zu schließen.

Radarspuren, Journal-/Cachetexte, die Statistik-/Journaltabellen und große
Status-/JSON-Puffer verwenden **PSRAM**. Interner RAM und insbesondere sein
größter freier zusammenhängender Block bleiben für TLS und Framework wichtig.
PSRAM-Allokationsfehler werden sichtbar gemeldet; es gibt für diese Puffer
keinen internen Ersatzspeicher.

Die Routen-Verbindungsdiagnose unterscheidet HTTP- und TLS-Fehler und zeigt
freien internen RAM sowie den größten Block vor Vorbereitung, vor/nach der
Anfrage und nach Freigabe der HTTP-/TLS-/JSON-Ressourcen. Cachetreffer erzeugen
keine neue Messung. Die Werte nach Rückkehr sind keine Messung mitten im
TLS-Handshake und belegen allein kein Speicherleck.

Der Routentest zeigt Anbieter, Callsign, gelieferte Route, Ablehnungsgrund und
Antworttext. Callsign- und Positionsfehler werden getrennt gemeldet. Die
gezeigte Antwort kann auch dann untersucht werden, wenn die Route verworfen
wird; HTML aus Fehlerantworten wird nicht ausgeführt.

WLAN-Suche, MQTT-Hintergrundtest und Netzwerkstatus liefern eigene
Fehlerphasen und Codes. Die serielle Ausgabe erfolgt bei 115200 Baud mit CRLF.
Bei anhaltenden Transportfehlern kann die Firmware die WLAN-Verbindung neu
aufbauen, auch wenn sie noch als verbunden gemeldet wird. Gespeicherte Daten
werden dabei nicht geändert.

<a id="dauerhafte-absturzdiagnose"></a>

### Gespeicherte Absturzdiagnose

Der letzte erfasste Absturz bleibt über normale Neustarts und OTA hinweg
abrufbar. Die Statusseite zeigt Resetgrund und gespeicherten Absturz getrennt.
Der geschützte Download `/diagnostics/crash.json` enthält den Diagnosekontext
und die ELF-Prüfsumme, keine Passwörter oder kopierten Stackinhalte.

Zum Auflösen der Adressen die JSON-Datei und das **exakt zum installierten Build
gehörende** `firmware.elf` verwenden:

```sh
python3 tools/decode_crash.py flightwall-crash.json --elf firmware.elf
```

Ein abweichendes ELF wird anhand der Prüfsumme abgelehnt. Ein Reset ohne
Panic-Aufzeichnung und eine nicht dauerhaft gesicherte Diagnose werden
entsprechend gekennzeichnet. Die Diagnose ersetzt keinen vollständigen Hardwaretest.

### Häufige Probleme

| Symptom | Prüfung |
|---|---|
| Gerät nicht per Namen erreichbar | IP-Adresse aus Router, Startanzeige oder serieller Diagnose verwenden |
| Keine Flugzeuge | aktive Quelle testen; Zeitstempel, Standort, Radius und Filter prüfen |
| Fehlende oder verworfene Route | Routentest mit Prüfposition und Antwort ansehen; Cacheeintrag gezielt neu abfragen |
| Matrix dunkel | Display-Aus, Nachtruhe, Ruheanzeige, Helligkeit, 5-V-Versorgung und HUB75-Richtung prüfen |
| Einzelne orange Radarpunkte | Bodenverkehr prüfen; optional im Radar ausblenden |
| Wetterseite fehlt | Ruheanzeige und BME280-/MQTT-Werte prüfen |
| Schimmelrisiko N/A | bei MQTT-Außenwerten vorgesehen; lokale Temperatur-/Feuchtequelle prüfen |
| Profil lässt sich nicht speichern | konkreten Servertext und `storage_diagnostic` unter `/api/settings-profiles` ansehen; vorhandene Sicherung erhalten |
| Profile nicht lesbar | gültige Konfigurationssicherung wiederherstellen; nicht automatisch formatieren |
| WLAN-Suche scheitert | Phase und Treiberfehler unter `wifi_scan` ansehen; gegebenenfalls SSID manuell eingeben |
| Webserver träge | WLAN-Signal, gleichzeitige Browser und Speicher-/Stackdiagnose prüfen |
| OTA schlägt fehl | richtige Hardwarevariante, Passwort, Image und Netzwerkzugriff prüfen |

## Entwicklung und Projektstruktur

Für einen zeitweiligen Farbtiefenvergleich am großen Panel gibt es eine
[eigenständige Diagnoseanwendung](docs/COLOR_DIAGNOSTIC.md). Sie ist kein
reguläres FlightWall-Update und verwendet gespeicherte Einstellungen nur lesend.
Die [Timing-Diagnose](docs/MATRIX_TIMING.md) liefert in beiden regulären
Matrix-Builds Messwerte für Bitplanes, Timer und DMA.

Änderungen am aktuellen `main` vornehmen, Zugangsdaten aus Git heraushalten und
alle drei Varianten gemeinsam prüfen. Die vollständige Prüf- und Buildreihenfolge
steht im [GitHub-Workflow](.github/workflows/build.yml); lokale Abläufe stehen in
[PLATFORMIO.md](PLATFORMIO.md). Passende Prüfungen umfassen insbesondere:

```sh
python3 tools/test_builtin_lookup_integration.py
python3 tools/test_callsign_classifier.py
python3 tools/test_settings_profile_storage.py
python3 tools/test_lookup_overrides.py
```

Die neue Profilspeicherung wird mit vollem NVS, Übernahme bestehender Profile,
Teil-Schreibabbrüchen, Prüfsummenfehlern, leeren Listen und Wiederherstellung
gegen fehlerinjizierte Dateisystem-/NVS-Treiber geprüft. Dies ersetzt keinen
physischen Stromausfalltest am Gerät.

| Pfad | Inhalt |
|---|---|
| `src/main.cpp` | Matrix, Webserver, Sensorik, Konfiguration und Laufzeitlogik |
| `src/AdsbClient.cpp` | ADS-B-Abruf und JSON-Parsing |
| `include/AdsbPacing.hpp`, `src/AdsbPeerPacing.cpp` | LAN-Zeitfenster und gemeinsame HTTP-429-Pausen |
| `src/AircraftProcessor.cpp` | Filter, Auswahl, CPA und Klassifizierung |
| `include/CallsignClassifier.hpp` | gezielte Betreiber-/Einsatzrufzeichenregeln |
| `src/RouteClient.cpp` | Routendienste und RAM-/NVS-Routencache |
| `src/MqttSession.cpp` | MQTT-Protokoll und Wetterdatenvalidierung |
| `src/WebDisplay.cpp` | responsive Browseranzeige |
| `src/ConfigUi.cpp` | gegliederte Konfigurationsoberfläche |
| `src/SettingsProfiles.cpp`, `src/SettingsProfileStorage.cpp` | Betriebsprofile, Dateispeicher und Übernahme |
| `src/SiteProfiles.cpp` | Standortprofile |
| `src/LookupOverrides.cpp`, `src/LookupStorage.cpp` | Lookup-Ergänzungen und Speicherung |
| `src/StatusLed.cpp` | gemeinsame RGB-Statuslogik |
| `data/`, `tools/` | Lookup-Quellen, Generatoren und Prüfwerkzeuge |
| `include/secrets.h.example` | Vorlage für lokale Zugangsdaten |
| `platformio.ini` | Build- und Upload-Umgebungen |
| `docs/images/` | Beispielaufnahmen von Hardware und Weboberfläche |

Die frühere Entwicklung und einzelne Fehlerkorrekturen sind im
[Changelog](CHANGELOG.md) dokumentiert.

## Zugangsschutz und Grenzen

- Für ein vertrauenswürdiges lokales Netz gedacht: Status, normales
  Konfigurationsformular und einige Bedienendpunkte besitzen keine eigene Anmeldung.
- Web-OTA und Lookup-Verwaltung verwenden Benutzer `admin` und das OTA-Passwort.
  Konfigurationsdownload und Profilverwaltung verwenden dieses Passwort, wenn es
  eingerichtet ist. Lookup-Schreibaktionen und Absturzdownload verlangen einen
  eingerichteten Zugang. Keine Portfreigabe ins Internet verwenden.
- Konfigurationssicherungen enthalten Zugangsdaten unverschlüsselt und müssen
  geschützt aufbewahrt werden. Lookup-Dateien und Betriebsprofile enthalten keine Passwörter.
- Das Einrichtungs-WLAN dient der vorübergehenden Einrichtung. Die zugehörigen
  Zugangsinformationen nicht als Schutz für einen dauerhaften Netzbetrieb behandeln.
- Externe ADS-B- und Routendienste erhalten die für ihre Abfragen benötigten
  Positions-/Callsigndaten. adsb.im wird per unverschlüsseltem HTTP angesprochen;
  ADSBDB verwendet HTTPS. Die Firmware validiert bei ihren HTTPS-Verbindungen
  derzeit keine Serverzertifikate. MQTT verwendet TCP ohne TLS.
- Routen, Betreiber und Flugpositionen hängen von der Qualität der Quelldaten ab.
  CPA und Routenplausibilität sind berechnete Hilfen, keine Flugsicherungsinformationen.
- Wetter- und Schimmelbewertung ersetzen keine kalibrierten Messgeräte oder
  bauphysikalische Begutachtung.

## Lizenz

MIT – siehe [LICENSE](LICENSE).
