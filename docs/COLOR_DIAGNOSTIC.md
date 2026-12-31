# Farbtiefentest auf .188 (128×64)

Eigenständige, temporäre Anwendung `FlightWall-ColorDiag-1.0`, unabhängig von
FlightWall .148. Die anderen Controller werden nicht aktualisiert.

## Bauen

```sh
pio run -e matrixportal_color_diagnostic_128x64
python3 tools/test_color_diagnostic.py
```

Das Environment übersetzt ausschließlich `src/MatrixColorDiagnostic.cpp`.
Die Datei bleibt in den drei regulären FlightWall-Builds durch einen Compile-Guard
inaktiv. Board, Partitionierung und Protomatter-Revision entsprechen dem regulären
128×64-Build. Es wird nur die Anwendungs-OTA-Partition beschrieben.

## Bedienung

Unter `http://192.168.10.188/` stehen Bitplanes (3–6), zwölf Testbilder,
Helligkeit und 180°-Drehung zur Wahl. Änderungen benötigen den bisherigen
OTA-Benutzer `admin` und das bestehende Passwort. Ein Bitplane-Wechsel startet
nur die Diagnoseanwendung neu; andere Bildwechsel erfolgen ohne Neustart.

Alle Testoptionen liegen ausschließlich im RAM beziehungsweise im mit Prüfsumme
versehenen RTC-RAM. Nach Einschalten, Watchdog oder Absturz startet die Diagnose
mit drei Bitplanes. Auf .188 wird zunächst die aktuell wirksame 180°-Ausrichtung
verwendet; während des Tests gibt es keine automatische Lageerkennung.

Die gespeicherten WLAN- und OTA-Zugangsdaten werden lesend aus `flightwall`
übernommen. Die gespeicherten FlightWall-Einstellungen, Profile und Lookups
werden nicht geschrieben, migriert, formatiert oder gelöscht. Die Diagnose
verwendet keine ADS-B-, Routen-, MQTT- oder NTP-Abfragen.

Bei länger ausbleibender WLAN-Verbindung startet ein Rettungsnetz
`FlightWall-ColorTest-188`, geschützt mit dem bestehenden OTA-Passwort.
Bei wiederhergestellter WLAN-Verbindung wird es abgeschaltet.

## Testbilder und Grenzen

- RGB-Verläufe, Graustufen, dunkle Graustufen, RGB-Felder und Bewegung.
- Rohwert-Rampen 0–255 auf insgesamt acht Zeilen. Nur diese kleinen Rampen
  ignorieren die Helligkeitseinstellung; übrige Bilder verwenden sie.
- Schwarz, Rot, Grün, Blau, Weiß und Schachbrett als manuelle Einzelbilder.
- Automatik: die ersten sechs Muster wechseln alle acht Sekunden.

Protomatter akzeptiert maximal sechs Bitplanes. Die Arduino-Grafiken verwenden
RGB565: maximal 32 Rot-, 64 Grün- und 32 Blaustufen, insgesamt 65.536 Farben.
Sechs Bitplanes bedeuten hier keine vollständigen 18 oder 24 Bit RGB.
Die Helligkeitsskalierung reduziert die verfügbaren Eingangsstufen zusätzlich.

Die Testsoftware übernimmt die bewährte große Matrix-Pinbelegung:
RGB = 40/41/42/37/39/38; A–E = 45/36/48/35/21;
CLK/LAT/OE = 2/47/14. Protomatter läuft mit fest eingestelltem
17,78-MHz-Pixeltakt. Dies ist der konfigurierte Wert, keine Oszilloskopmessung.
Der öffentliche Treiber bietet hierfür keinen Laufzeit-Schalter.

## Messung

`/api/diagnostic` und `/api/status` liefern Refresh-Messungen aus dem echten
Protomatter-Framezähler (einmal pro Sekunde, getrennt von den Render-FPS),
interne/DMA-Speicherreserven, PSRAM, Allokationsfehler, HTTP-Anfragen,
WLAN-Signal, WLAN-Ausfälle und Laufzeit. Min/Max/Mittelwerte gelten seit dem
jeweiligen Start; ein Bitplane-Wechsel beginnt eine neue Messreihe.

Die Ausgaben erfolgen mit CRLF über Serial. `/api/log` hält zusätzlich die
letzten Diagnosezeilen zum authentifizierten Abruf bereit. Ohne angeschlossenes
USB-Kabel ist nur dieser Webabruf technisch geprüft.

Die eigenständige Anwendung hat wesentlich mehr Speicher frei als FlightWall.
Ein erfolgreicher Test beweist noch keine ausreichende TLS-/WLAN-Reserve der
vollständigen Anwendung bei derselben Farbtiefe. Flimmern, Farbtreue und
Geisterpixel müssen zusätzlich am realen Panel beurteilt werden.

## Rückkehr

Vor dem Test werden die vollständige Konfiguration, Einstellungsprofile,
Lookup-Ergänzungen und das geprüfte große .148-Anwendungsimage gesichert.
Die privaten Sicherungen unter `work/color-diagnostic-188/` können Zugangsdaten
enthalten und gehören nicht ins Repository.

Über das Updateformular der Diagnosewebseite kann das gesicherte
`matrixportal_s3_128x64-3.6.1-dual-target.148.bin` zurückgespielt werden.
Danach Konfiguration, Profile und Lookups gegen die Sicherung vergleichen.
Ein Wiederherstellen der Einstellungen ist normalerweise nicht nötig, weil sie
während des Tests erhalten bleiben. Das ursprüngliche vollständige
Konfigurations-Exportformat steht für eine manuelle Wiederherstellung bereit.

## Messung am 29. Dezember 2026

| Bitplanes | Mittlerer Refresh |
|---:|---:|
| 3 | 195.63 Hz |
| 4 | 104.06 Hz |
| 5 | 53.11 Hz |
| 6 | 27.07 Hz |

Je ungefähr 35 Sekunden mit HTTP-Abrufen, keine gemeldeten Allokationsfehler oder
WLAN-Abbrüche. Nur die Drei-Bitplane-Basis erfüllt hier das 150-Hz-Ziel.
Vier Bitplanes bleiben zum visuellen Vergleich aktiv. Der höhere Speicherbedarf
beträgt in dieser Konfiguration 8.192 interne Bytes pro zusätzlichem Bitplane.
Der Rückweg zu .148 wurde einschließlich Vergleich der Konfiguration, Profile
und Lookups erfolgreich geprüft. Kein Langzeit- oder Flimmerfreiheitsnachweis.

## Vollständiger FlightWall-Versuch mit vier Bitplanes

`pio run -e flightwall_128x64_four_bitplane_test` erzeugt die eigenständige
Buildvariante `3.6.1-dual-target.148-b4-test` für das große Matrixpanel.
Die regulären drei Builds bleiben bei .148 und drei Bitplanes.
`python3 tools/test_bitplane_builds.py` prüft diese Trennung sowie die Begrenzung
auf 128×64. Der Release-Workflow verwendet weiterhin die kanonische reguläre
Versionsdeklaration statt des zusätzlichen Testsuffixes.

Auf .188 wurde die vollständige Anwendung am 29. Dezember 2026 fünf Minuten
mit ADS-B, Routen, MQTT und Webbedienung geprüft: 91–100 Hz, interner
RAM-Tiefstwert 64.564 Bytes, keine WLAN-Neuverbindung oder Neustarts.
TLS-Abfragen einschließlich Freigabe liefen erfolgreich. Einzelne
Webantworten benötigten bis zu rund 4,5 Sekunden. Dies ist ein Kurztest und
kein Langzeit- oder Flimmerfreiheitsnachweis. Konfigurationen, Profile und
Lookups bleiben unverändert. Nur .188 erhielt diese Testversion.

Die anschließende [Timing-Diagnose](MATRIX_TIMING.md) erfasst die internen
Bitplane-, Timer- und DMA-Zeiten im vollständigen Vier-Bitplane-Build.
