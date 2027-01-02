# PlatformIO und VS Code

Stand: **Firmware `3.6.1.152` · 2. Januar 2027**.
Für Hardwareaufbau und erste Einrichtung siehe [Getting Started](GETTING_STARTED.md),
für alle Optionen die [README](README.md#liste-der-konfigurationsoptionen).

## Drei Firmwareziele

| Hardware | Build-Environment | OTA-Environment |
|---|---|---|
| MatrixPortal S3, 128×32 (2 × 64×32, 1/16-Scan) | `adafruit_matrixportal_esp32s3` | `adafruit_matrixportal_esp32s3_ota` |
| MatrixPortal S3, 128×64 (HUB75E, binärer 1/32-Scan) | `adafruit_matrixportal_esp32s3_128x64` | `adafruit_matrixportal_esp32s3_128x64_ota` |
| ESP32-S3 DevKitC-1 N16R8, Headless | `esp32s3_n16r8_headless` | `esp32s3_n16r8_headless_ota` |

Alle drei Ziele verwenden seit `3.6.1.152` eine gemeinsame Versionskennung
ohne `dual-target`. Die Hardwarevariante bleibt über Build-Environment,
`device_variant` und Release-Manifest eindeutig. Release-Tags heißen künftig
beispielsweise `v3.6.1.152`; bestehende Tags bleiben unverändert.

Das Standardziel von `pio run` ist **128×32**. Für 128×64 oder Headless das
Environment ausdrücklich angeben. Die Images sind nicht austauschbar.
128×64 braucht die E-Leitung auf GPIO 21; die Verdrahtung und den 8/16-Jumper
anhand der [Hardwarebeschreibung](README.md#hardware) prüfen. Der eigene
128×64-Build enthält den Rot-Blau-Tausch des getesteten Panels.

## Build und USB-Upload

1. Projektordner in VS Code mit PlatformIO öffnen.
2. `include/secrets.h.example` nach `include/secrets.h` kopieren.
3. Erstmalige WLAN-Daten und bei Bedarf ein OTA-Passwort eintragen.
4. Das zur Hardware passende Environment für Build und Upload auswählen.

Alle drei Varianten gemeinsam bauen:

```bash
pio run -e adafruit_matrixportal_esp32s3 \
        -e adafruit_matrixportal_esp32s3_128x64 \
        -e esp32s3_n16r8_headless
```

Beispiel für einen USB-Upload auf einen 128×64-Matrixcontroller:

```bash
pio device list
pio run -e adafruit_matrixportal_esp32s3_128x64 -t upload \
  --upload-port /dev/cu.usbmodem101
```

Den Beispielport durch den tatsächlichen Geräteport ersetzen. Für andere
Hardware das Environment aus der Tabelle verwenden. Ein regulärer Upload
behält NVS-Konfiguration und Lookup-Ergänzungen; ein vollständiges Löschen
entfernt diese Daten. Vor Installation Sicherungen anlegen und die unbekannten
Codes aller Controller prüfen und vervollständigen. Bei einer fabrikneuen
Platine können BOOT/RESET und ein wechselnder Bootloader-Port relevant sein.

Die drei Dateien liegen unter:

```text
.pio/build/adafruit_matrixportal_esp32s3/firmware.bin
.pio/build/adafruit_matrixportal_esp32s3_128x64/firmware.bin
.pio/build/esp32s3_n16r8_headless/firmware.bin
```

Der serielle Monitor verwendet 115200 Baud:

```bash
pio device monitor -b 115200
```

## Laufzeitarchitektur und Speicher

- Arduino `loop()` auf Core 1 bedient bei Matrixvarianten Display, Taster und
  Sensorik. Headless initialisiert weder Protomatter/HUB75 noch Matrixseiten,
  Helligkeitstaster oder BH1750; ein BME280 ist über GPIO 16/17 möglich.
- Auf Core 0 arbeiten getrennte FreeRTOS-Tasks für Daten/WLAN/ADS-B/Routen,
  HTTP/Web-OTA und MQTT einschließlich MQTT-Hintergrundtest.
- Die Daten- und Web-Tasks haben jeweils 12 KiB, der MQTT-Task 8 KiB Stack.
  Geschützte Snapshots übergeben Flugzeug-, Radar- und Wetterdaten; externe
  Abfragen halten die gemeinsame Datensperre nicht über ihre Wartezeit.
- Radarspuren, Journal-/Cachetexte, die vier Statistik-/Journaltabellen und
  temporäre Status-/JSON-Puffer verwenden PSRAM. HUB75 und TLS benötigen
  weiterhin interne Speicherreserven. Die Statusseite zeigt freien internen
  RAM, größten freien Block, Stackreserven und TLS-Messungen nach Freigabe.

Die Matrix arbeitet ab .149 mit 4 Bit je Farbkanal (4096 RGB-Farben) und
sieben Helligkeitsstufen. Vorbereitete DMA-Transfers und eine Mindestperiode
von 13 µs erhöhen die Refresh-Rate; Pixeltakt und DMA-Sicherheitszeiten
bleiben erhalten. Die Timing-Diagnose ist in beiden Matrix-Builds enthalten.
128×64 hat gegenüber 128×32 einen höheren Bedarf für Canvas und Ansteuerung;
dafür gibt es ein separates Buildziel. Drehung und Animationen verwenden
keinen zusätzlichen vollständigen Bildpuffer.

## Weboberfläche und Anzeigen

Matrixcontroller: `http://matrixportal.local/config`, Headless:
`http://flightwall-server.local/config`; bei mehreren Geräten die individuelle
IP-Adresse verwenden. `/status` enthält Diagnose und Tests, `/display` das
responsive Webdisplay mit anklickbarem Radar. Eine manuelle Flugzeugwahl endet
nach 60 Sekunden ohne weitere Aktion.

Die Konfiguration umfasst ADS-B-Quellen, Filter, Routenauflösung, bis zu 16
Standortprofile, bis zu acht separate Einstellungsprofile, Wetter/MQTT und die acht sortierbaren Matrixseiten. Ein
separater FlightMatrixServer ist nicht erforderlich. Lange Namen laufen
vorwärts, pausieren und kehren schneller zum Anfang zurück.

128×64 bietet Vollbildseiten mit wechselndem Radar oder eine geteilte Ansicht.
Für 128×32 ist die Radar-Ruheanzeige unabhängig von der Radarseite wählbar;
sie zeigt ab `.99` links vier Callsigns und rechts das Radar bei gleichem Maßstab.
Weitere Optionen: Punkt-/Strichumlauf mit 0,8–4 Sekunden Dauer, Bodenfilter,
60-Sekunden-Spuren, Ausrichtungswahl Automatisch/Normal/180° mit invertierbarer
LIS3DH-Automatik, 125 nutzbare Spalten und abschaltbare
Helligkeitstaster. Matrix-Regen und Weihnachtsanzeige sind standardmäßig aus.
Weihnachten enthält wachsenden, unregelmäßig verteilten Schnee und einen
Schneeräumer mit Doppelblitzen und zufälliger Startseite. Details und
Prioritäten stehen in der [README](README.md#weihnachts-ruheanzeige).

Fehlende BME280-Werte können durch MQTT-Außenklima ergänzt werden. Bei
MQTT-Temperatur oder -Feuchte bleibt das Schimmelrisiko **N/A**. Die Höhe der
MQTT-Wetterstation ist getrennt von der Controller-Standorthöhe einstellbar.

## Konfiguration und Lookups sichern

Vor Upload/OTA die geschützte Konfigurationsdatei und die aktuelle
Lookup-Ergänzungsdatei herunterladen. Konfigurationssicherungen enthalten
Zugangsdaten und sind privat aufzubewahren. Lookup-Ergänzungen können über
`/config` ohne Firmwarebau oder Neustart aktualisiert werden. Der Upload
ersetzt die Ergänzungsdatei; vorhandene Einträge vorher zusammenführen.
Das Recherchewerkzeug, Quellen, Konfliktprüfung und Generatoren sind in der
[README](README.md#übersetzungstabellen-pflegen) beschrieben.

## OTA

OTA setzt ein gespeichertes Passwort mit mindestens acht Zeichen voraus;
es kann aus `include/secrets.h` stammen oder unter `/config` gesetzt werden.
Web-OTA erfolgt über `/update` mit Benutzer `admin` und dem OTA-Passwort.
Die Seite zeigt Hardwarevariante, prüft das Image und kontrolliert nach dem
Neustart die Version. Immer die passende BIN-Datei aus der Tabelle verwenden.

PlatformIO-OTA, hier für 128×64:

```bash
export MATRIXPORTAL_OTA_PASSWORD='ein-langes-ota-passwort'
pio run -e adafruit_matrixportal_esp32s3_128x64_ota -t upload \
  --upload-port 192.0.2.10
```

Die Beispieladresse durch die tatsächliche Controller-IP ersetzen. Alternativ
nutzen die OTA-Environments `matrixportal.local` beziehungsweise bei Headless
`flightwall-server.local`. Das Passwort kommt aus der Umgebungsvariable.

Die VS-Code-Aufgabe **FlightWall: Git-Update + OTA** führt zuerst
`git pull --ff-only origin main` aus und fragt das Passwort verdeckt ab.
**Diese vorhandene Aufgabe verwendet ausschließlich das 128×32-OTA-Ziel.**
Für 128×64 und Headless das passende Environment ausdrücklich aufrufen.

## GitHub-Workflow und Tests

[PlatformIO Build](.github/workflows/build.yml) prüft Pushes und Pull Requests.
Der Ablauf ist:

1. Testgruppen ohne installierte Panelbibliotheken ausführen.
2. 128×32 bauen; dadurch werden die festgelegten Bibliotheken installiert.
3. `tools/test_idle_radar_labels.py` mit der echten Adafruit-GFX-Schrift prüfen.
4. 128×64 bauen, weitere PSRAM-/TLS-/Netzwerk-/MQTT-Tests ausführen und
   Headless bauen.
5. Stackrahmen und PSRAM-Tabellenspeicherung aller drei ELF-Dateien prüfen;
   drei getrennte Firmware-Artefakte bereitstellen.

Der Radar-Test muss nach dem ersten Build laufen. PlatformIO kann den
Bibliotheksordner als `Adafruit GFX Library@1.12.6` benennen, wenn zusätzlich
eine andere transitive Version installiert wird. Der Test wählt deshalb
anhand von `library.properties` die in `platformio.ini` festgelegte Version
und verwendet keinen fest angenommenen Ordnernamen.

Lokal nach den Builds beispielsweise:

```bash
python3 tools/test_idle_radar_labels.py
python3 tools/test_auto_orientation.py
python3 tools/test_christmas_idle.py
python3 tools/check_network_stack.py
python3 tools/check_statistics_storage.py
```

Die vollständige aktuelle Testliste steht im Workflow; die Webtests benötigen
Node.js 22. Actions-Artefakte heißen `flightwall-matrixportal-s3`,
`flightwall-matrixportal-s3-128x64` und `flightwall-esp32s3-n16r8-headless`.
Der Tag-Release-Job veröffentlicht derzeit nur 128×32 und Headless; das
128×64-Image ist über Actions oder lokalen Build erhältlich.

## Datenschutz

`include/secrets.h` ist ignoriert und darf nicht eingecheckt werden. Der
GitHub-Build kopiert ausschließlich die Platzhaltervorlage
`include/secrets.h.example`; private Konfigurationen und Sicherungen gehören
nicht ins Repository. Firmwareimages und Sicherungen nicht mit Zugangsdaten
in öffentliche Fehlerberichte aufnehmen.

## Gespeicherte Abstürze auswerten

Ab `.102` enthalten die drei Actions-Buildartefakte neben `firmware.bin` auch
`firmware.elf`. Für einen über `/diagnostics/crash.json` geladenen Bericht
muss genau das ELF des abgestürzten Builds verwendet werden:

```sh
python3 tools/decode_crash.py flightwall-crash.json --elf firmware.elf
```

Der SHA-256-Abgleich verhindert die Auswertung mit einem fremden ELF.
`tools/test_crash_diagnostics.py` simuliert Panic, Neustart und fehlerhafte
NVS-Schreibvorgänge am Host; `tools/check_crash_diagnostics.py` prüft nach allen
drei Builds die tatsächliche SDK-Verknüpfung, IRAM-Aufrufkette, RTC-Größe und
Firmware-/ELF-Zusammengehörigkeit. Es gibt keinen HTTP-Endpunkt zum Auslösen
eines Absturzes. Details und Grenzen stehen in der
[README](README.md#dauerhafte-absturzdiagnose).

Die Anbindung richtet sich nach dem gepinnten ESP-IDF-4.4-SDK:
[Espressif Panic-Handler](https://github.com/espressif/esp-idf/blob/v4.4.7/components/esp_system/panic.c)
und [Xtensa-Backtrace](https://github.com/espressif/esp-idf/blob/v4.4.7/components/esp_system/port/arch/xtensa/debug_helpers.c).
Bei einem Framework-Upgrade muss die Link-/IRAM-Prüfung erneut bestehen.

## DNS- und NTP-Absicherung ab .103

Die Buildflags enthalten zusätzlich
`--wrap=_ZN16WiFiGenericClass10hostByNameEPKcR9IPAddress`. Damit nutzen auch die
unveränderten HTTP-/TLS-Bibliotheken den threadsicheren IPv4-Resolver in
`SafeNetwork.cpp`. `tools/check_safe_network.py` prüft nach allen drei Builds,
dass die Aufrufer den Wrapper erreichen, der unsichere Arduino-Resolver und
`configTzTime` entfernt sind und DNS/NTP tatsächlich an den TCP/IP-Thread
weitergereicht werden. Bei einem Frameworkwechsel muss diese Prüfung bestehen.

`tools/test_safe_network.py` prüft den echten Anwendungscode gegen einen
simulierten TCP/IP-Thread mit parallelen HTTP-, HTTPS- und MQTT-Auflösungen,
Fehlern, Speicherfreigabe und asynchroner NTP-Einrichtung. Die bestehenden
Crash-, Stack- und Speicherprüfungen bleiben aktiv.

## Einstellungsprofile ab .104

`SettingsProfiles` verwendet den PSRAM-Allocator, eine vollständige Allowlist der
Betriebsfelder und maximal acht Einträge. API und Konfigurationsbackup enthalten
selbstbeschreibende Objekte; NVS speichert Feldnamen einmal mit kompakten Zeilen
im Schlüssel `setProfiles` (höchstens 8 KiB). Dezimalwerte bleiben Strings und
behalten ihre Genauigkeit. Keine Partitionsänderung, kein automatisches Formatieren.

`GET /api/settings-profiles` und `POST /api/settings-profiles` verwenden bei
konfiguriertem OTA-Kennwort dessen HTTP-Anmeldung. Schreibzugriffe erfordern
zusätzlich `X-FlightWall-Profiles: 1`. Ungültige, unvollständige oder zum Build
unpassende Profile werden verworfen. Ein Speichervorgang aktiviert keine
Betriebswerte: Laden füllt das Formular, `/save` übernimmt die geprüften Werte
über den bestehenden Weg. Netzwerk- und Zugangsfelder sind ausgeschlossen.
Alte Konfigurationssicherungen ohne Profile erhalten den vorhandenen Bestand.

Prüfungen mit installierten PIO-Abhängigkeiten:

```sh
python3 tools/test_settings_profiles.py
python3 tools/test_settings_profiles.py --fixtures /tmp/flightwall-profile-fixtures
python3 tools/test_settings_profiles_browser.py /tmp/flightwall-profile-fixtures
```

Der letzte Aufruf benötigt lokal Google Chrome und prüft beide tatsächlichen
Profil-Editoren gemeinsam; er greift auf keinen Controller zu.

## Konfigurationsoberfläche ab .105

`ConfigUi.cpp` liefert CSS und JavaScript aus Flash. Die Oberfläche gruppiert
bestehende Formularelemente in sieben Bereiche; vorhandene Feldnamen und
Sicherungsformate bleiben erhalten. Alle Werte bleiben im selben Formular,
auch wenn ihr Bereich eingeklappt ist. Ohne JavaScript steht das vollständige
Formular zur Verfügung. Der Umbau legt keinen zusätzlichen Matrixpuffer an.

`POST /save` liefert mit `X-FlightWall-Config: 1` eine JSON-Bestätigung mit
`ok` und `restart`; alte Clients behalten ihre bisherigen Weiterleitungen.
Der ADS-B-Test verwendet gespeicherte Quellen und ruft `applyWebSettings()`
nicht mehr auf. Testergebnisse werden in einem Sandbox-Iframe angezeigt;
Polling erfolgt im Elternfenster. Zugangsdaten werden nicht im Browserspeicher
abgelegt. Nur der Bestätigungshinweis nach erfolgreichem Speichern nutzt
`sessionStorage`.

`tools/test_config_ui.py` kompiliert echte Assets und den Save-Handler und prüft
JavaScript-Syntax; `tools/test_background_jobs.py` prüft den nicht speichernden
ADS-B-Test. Der lokale Browsertest benötigt anonymisierte `/config`-HTML-Dateien
für die drei Builds (`0-32.html`, `1-32.html`, `1-64.html`) und Profilmetadaten:

```sh
python3 tools/test_settings_profiles.py --fixtures /tmp/profile-fixtures
python3 tools/test_config_ui_browser.py /tmp/config-form-fixtures --profile-fixtures /tmp/profile-fixtures --screenshots /tmp/config-preview
```

Der Browser-Helfer `tools/config_ui_browser.mjs` benötigt Node 22 und lokales
Google Chrome. Er startet eine isolierte Browserinstanz, emuliert die tatsächlichen
Viewport-Maße und verwendet ausschließlich lokale Testseiten mit simulierten
Antworten. Die Tests schreiben nichts auf Controller.


### Dialog- und Speicherrundlauf ab .106

Die Ruheauswahl übernimmt ihre Werte bereits beim nativen `input`-Ereignis,
bevor die allgemeine Formularaktualisierung läuft. `change` bleibt ebenfalls
unterstützt. Zugangsdaten werden vor dem ersten Schreiben geprüft.

`tools/test_config_roundtrip.py` kompiliert `applyWebSettings()`,
`configurationJson()` und den tatsächlichen NVS-Ladeabschnitt aus `setup()`.
Nur NVS, RTOS und Hardware sind isolierte Testgrenzen. Alle drei Varianten
laufen mit AddressSanitizer/UndefinedBehaviorSanitizer im Workflow, nach der
Installation von ArduinoJson durch den Matrix-Build.

Für einen zusätzlichen lokalen Browser-Speicherrundlauf mit den oben genannten
anonymisierten Formularen und Profilmetadaten:

```sh
mkdir -p /tmp/config-backends
python3 tools/test_config_roundtrip.py --matrix 0 --height 32 --output /tmp/config-backends/backend-0-32
python3 tools/test_config_roundtrip.py --matrix 1 --height 32 --output /tmp/config-backends/backend-1-32
python3 tools/test_config_roundtrip.py --matrix 1 --height 64 --output /tmp/config-backends/backend-1-64
python3 tools/test_config_save_browser.py /tmp/config-form-fixtures --profile-fixtures /tmp/profile-fixtures --backends /tmp/config-backends
```

Dieser Test sendet reale Formular-POSTs an einen lokalen Testserver, ruft die
echte C++-Speicherlogik auf und prüft das erneute Laden sowie Verwerfen.
Er ersetzt weder OTA noch die abschließende Geräteprüfung.
Weitere Abdeckung und Grenzen stehen im [Prüfbericht](docs/config-dialog-audit-2026-12-14.md).


### Setup und Browser-Autofill ab .107

Die Zugriffsfelder werden mit ihren vom Server gelieferten HTML-Vorgaben
verglichen. Automatisch ausgefüllte aktuelle Werte sind keine gespeicherte
Konfiguration. Der Speicherknopf bleibt außer während einer laufenden Anfrage
bedienbar, auch wenn der Browser kein `input`-/`change`-Ereignis gesendet hat.
Eingeschränkte History-APIs in WLAN-Anmeldefenstern werden abgefangen.

Zusätzlicher lokaler Regressionstest (keine Controllerzugriffe):

```sh
python3 tools/test_config_setup_browser.py /tmp/config-form-fixtures --profile-fixtures /tmp/profile-fixtures
```

Er prüft unveränderte Formulare, Autofill vor und nach Initialisierung, manuelle
WLAN-Eingaben und verweigerte History-Zugriffe auf allen drei Formularvarianten
in Desktop- und Handyansicht. Die Speicheranfrage und die Neustart-Rückfrage
werden dabei tatsächlich durch den Anwendungscode ausgelöst; die Antwort
wird isoliert simuliert.


### Eigene Bestätigungen ab .108

Die Konfigurationsseite verwendet `flightwallConfirm()` mit sichtbaren
HTML-Schaltflächen für OK und Abbruch. Sie hängt damit nicht vom nativen
`window.confirm()` ab, das ein Captive-WLAN-Browser unterdrücken kann.
Dies gilt auch für Verwerfen, Standort-/Betriebsprofilaktionen und Restore.
Die Dialoge führen den Fokus, unterstützen Escape/Tab und erlauben jeweils
nur eine ausstehende Bestätigung. Sie speichern erst nach ausdrücklichem OK.
Der Setup-Browsertest sperrt native Bestätigungen vollständig und betätigt
die tatsächlichen HTML-Schaltflächen einschließlich Abbruch und Wiederholen.


## Militärische Missionsrufzeichen ab .109

Die gemeinsame `CallsignClassifier.hpp` erkennt vollständige taktische
Codewörter mit numerisch beginnender alphanumerischer Missionskennung.
`VANTA02` wird als Luftwaffe (`GAF`), `GRIFN05`/`GRIFN29` als allgemeine
Militärmission erkannt. Zivile `VAN123`/`GRI123` und längere andere Wörter
wie `VANTAGE1` bleiben davon getrennt. Bestehende Standardpräfixe bleiben erhalten.

`resolvedAirlineCode()` verhindert, dass eine bekannte Militärmission ohne
zivilen Betreiber über die Routenantwort wieder einen falschen ICAO-Code
übernimmt. Die gemeinsame Erkennung bestimmt zugleich die Special-Klasse
und die vorhandene kurze Routen-Cache-Laufzeit. Gespeicherte Cachedateien
werden dafür weder gelöscht noch umgeschrieben.

`tools/test_callsign_classifier.py` prüft die tatsächliche Special-Erkennung,
Airline-Anzeige, Unknown-Code-Sammlung und Cache-Laufzeit in allen drei
Varianten, einschließlich ziviler Gegenbeispiele und irreführender
Routenantworten. Die Lookup-Integration prüft außerdem die neuen Einträge
LKO, IDR und DJT gegen die kompilierten Tabellen und den Quellenbericht.

## Sécurité-civile-Einsatzrufzeichen ab .111

`isSecuriteCivileCallsign()` erkennt `MILAN` mit einer numerisch beginnenden
alphanumerischen Missionskennung. `MILAN7M` wird auf `FRU` aufgelöst, als
Regierung klassifiziert und mit dem recherchierten Betreiber angezeigt.
Die Zuordnung hat Vorrang vor abweichenden ADS-B-/Routenbetreibern und
pauschalen Military-Datenbankflags. `MIL`, `MILAN` ohne Kennung und längere
andere Wörter wie `MILANO1` werden nicht erfasst. Der Routen-Cache verwendet
für diese Einsatzrufzeichen dieselbe kurze Laufzeit wie für andere Specials.

## NVS-Diagnose der Einstellungsprofile in .112

Die authentifizierte Schnittstelle `/api/settings-profiles` enthält neben
Profilen und Feldliste ein Objekt `nvs_diagnostic`. `current` zeigt die aktuelle
NVS-Belegung; `last_write` enthält seit dem letzten Start den letzten
NVS-Profil-Schreibversuch: Schritt, originalen ESP-IDF-Fehlernamen und Fehlercode,
bisherige und angeforderte Bytezahl sowie NVS-Statistiken vor/nach dem Versuch.
`previous_read_attempted` und `previous_read_error_code` zeigen, ob die
bisherige Größe tatsächlich gelesen werden konnte; unbekannte Größen werden
nicht als null Bytes ausgegeben. Bei fehlgeschlagener Statistik werden keine Belegungszahlen
vorgegeben, sondern deren Fehler zurückgegeben. Die Zahlen sind NVS-Einträge,
keine Bytes; freie Einträge beweisen wegen der Seitenaufteilung nicht, dass
ein bestimmter Blob geschrieben werden kann.

Die originale Fehlerursache von `nvs_open`, `nvs_get_blob_size`, `nvs_set_blob`
oder `nvs_commit` wird im HTTP-503-Text und im Profilbereich angezeigt.
Ein Timeout am bestehenden Preferences-Mutex und PSRAM-Probleme behalten
eigene Fehlermeldungen. Die Diagnose wird weder in NVS gespeichert noch durch
GET-Abfragen zurückgesetzt. Namespace `flightwall`, Schlüssel `setProfiles`,
Profildatenformat und Konfigurations-/Lookup-Daten bleiben unverändert.

## Dateispeicher für Einstellungsprofile ab .113

`SettingsProfileStorage` speichert die kompakte, weiterhin auf 8192 Byte begrenzte
Profilliste in `/flightwall-profiles-0.bin` und `/flightwall-profiles-1.bin`.
Matrixvarianten verwenden den bereits vorhandenen FFat-Datenträger, Headless
verwendet LittleFS. Partitionen, Lookup-Dateien, Standortliste und übrige
Konfigurationsschlüssel bleiben erhalten. Es gibt keinen NVS-Dateizeiger und
keinen Rückfall auf das Schreiben großer NVS-Blobs.

Jeder Stand enthält Generation, Längen, Header-/Daten-Prüfsummen und einen
separaten Commit-Abschluss. Der neue Stand wird im anderen Slot geschrieben,
vor dem Abschluss vollständig zurückgelesen und nach Unmount/Remount erneut
geprüft. Beim Start zählt der neueste vollständig gültige Datensatz einschließlich
Profilvalidierung. Ein Schreibabbruch darf einen alten oder vollständig neuen
Stand hinterlassen; unvollständige Kandidaten werden ignoriert. Diese Prüfung
ersetzt keinen physischen Stromausfalltest am realen Datenträger.

Beim ersten Start werden vorhandene NVS-Profile validiert und in den
Dateispeicher übernommen. Erst nach geprüfter Speicherung wird ausschließlich
`flightwall/setProfiles` gelöscht und committed. Ein Aufräumfehler macht bereits
geprüfte Dateiprofile nicht unbrauchbar; er bleibt in der Diagnose sichtbar.
Kann der Datenträger nicht gemountet oder die Migration nicht beendet werden,
bleiben gültige NVS-Profile lesbar. Das Dateisystem wird nie automatisch formatiert. Bei einem neuen, noch nicht
eingerichteten Datenträger erfolgt die ausdrückliche Einrichtung über
`/lookups`; nach erfolgreicher Einrichtung wird die Profilübernahme erneut
versucht und die Konfigurationsseite kann ohne Neustart neu geöffnet werden.
Sind beide Dateistände beschädigt, werden sie nicht automatisch mit einer
möglicherweise älteren NVS-Kopie überschrieben. Eine explizite Konfigurations-
wiederherstellung aus einer gültigen Sicherung kann die Dateistände reparieren.
Auch eine leere Profilliste wird als gültiger Stand gespeichert, damit gelöschte
Profile nach einem Neustart nicht wieder aus einer Alt-Kopie auftauchen.

`/api/settings-profiles` enthält `storage_diagnostic` mit Backend, Bereitschaft,
letztem Speicherschritt, Generation, Slot, Bytezahl, Übernahmestatus und
NVS-Aufräumergebnis samt ESP-IDF-Fehlern. `nvs_diagnostic.current` zeigt weiterhin
die aktuelle NVS-Belegung. Serverfehler werden wie in `.112` als Text angezeigt.
Die Oberfläche und das Konfigurations-Sicherungsformat bleiben kompatibel.
Ältere Firmware bis `.112` liest die neuen Dateien nicht; vor einem Downgrade
müssen die Profile deshalb zusätzlich als Konfigurationssicherung vorliegen.

Die Speicherregression `python3 tools/test_settings_profile_storage.py` kompiliert
Produktionsmodell und -speicher gegen fehlerinjizierte NVS-/Dateisystemtreiber
für alle drei Varianten. Sie prüft Migration bei vollem NVS, Rücklesen,
Teil-Schreibabbrüche an jeder Byteposition, beschädigte Datensätze,
maximale Profile, leere Liste, Aufräumfehler und den Erhalt anderer Dateien.
