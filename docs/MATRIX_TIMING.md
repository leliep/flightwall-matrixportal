# Matrix-Timing-Diagnose auf .188

Temporärer Vier-Bitplane-Build `3.6.1-dual-target.148-b4-timing1` für das
128×64-Panel. Er verändert keine gespeicherten Einstellungen und stimmt die
Treiberzeiten nicht ab. Die normale FlightWall-Funktion bleibt enthalten.

## Build und Prüfungen

```sh
pio pkg install -e flightwall_128x64_timing_diagnostic
pio run -e flightwall_128x64_timing_diagnostic
python3 tools/test_matrix_timing.py
python3 tools/test_bitplane_builds.py
python3 tools/check_matrix_timing.py
```

Das zusätzliche Buildprofil besitzt seine eigene Protomatter-Kopie.
`tools/prepare_protomatter_timing.py` setzt vor dem Übersetzen reproduzierbare
Messpunkte in genau die festgelegte Bibliotheksrevision. Unbekannte
Ausgangsquellen werden anhand ihrer SHA-256-Prüfsummen abgelehnt. Die
Treiberkopien der regulären Builds und des vorherigen Vier-Bitplane-Builds
werden nicht verändert.

Pixeltakt, Zeilenpausen, DMA-Warte-/Nachlaufzeiten, Gewichtung 1/2/4/8,
Mindestperiode und Anpassungsformel der Bitplane-0-Periode bleiben erhalten.

## Abruf

- `http://192.168.10.188/matrix-timing`: Tabelle aller Messgrößen.
- `http://192.168.10.188/api/matrix-timing`: vollständige JSON-Messwerte.
- Die Statusseite verlinkt auf die Timing-Seite.
- Alle 30 Sekunden erscheinen vier zusammenfassende Zeilen über Serial (CRLF).

Die Seite und API sind ausschließlich lesend. Die Werte laufen seit dem
Start auf; ein Helligkeitswechsel setzt sie nicht zurück. Die angegebene
Helligkeit ist der aktuelle Wert zum Abrufzeitpunkt.

## Erfassung und Speicher

Jeder 127. Treiber-Interrupt wird detailliert erfasst. Der Abstand ist
absichtlich nicht durch vier oder 128 teilbar, damit alle vier Bitplanes
und alle 32 Zeilenpaare erfasst werden. Der Abschluss einer Stichprobe wird
beim nächsten Interrupt nach dem Abschalten von OE verbucht.

Zeitstempel stammen aus dem CPU-Zykluszähler (240 MHz). Timerwerte werden
separat mit 40 MHz umgerechnet. Im Interrupt gibt es keine Speicherallokation,
Fließkommarechnung, Webzugriffe oder Textausgabe. Sammler und Messcode liegen
in internem DRAM beziehungsweise IRAM. Der Sammler benötigt 1.832 Bytes,
der temporäre Datensatz 80 Bytes, zuzüglich weniger Verwaltungsbytes.

Zwei getrennte PSRAM-Snapshots dienen Webausgabe und serieller Zusammenfassung.
Ein Sequenzzähler mit Speicherbarrieren sichert konsistente Kopien, ohne den
Interrupt für die Ausgabe anzuhalten. Nach acht erfolglosen Kopierversuchen
meldet die API HTTP 503; sie wartet nicht unbegrenzt. Der 32-Bit-Zyklusüberlauf
ist berücksichtigt. Pausen über einer Sekunde werden als verworfene
Stichproben gezählt. Der Sammler wird nur durch einen Neustart zurückgesetzt.

## Messgrößen pro Bitplane

Jede Messgröße liefert Anzahl sowie Minimum, Mittel und Maximum in Mikrosekunden:

| Feld | Bedeutung |
|---|---|
| `irq_interval` | Vom Handler-Eintritt bis zum nächsten Handler-Eintritt |
| `oe_on_window` | Software-Zeitpunkt der OE-Freigabe bis zum nächsten Interrupt-Eintritt |
| `handler` | Handler-Eintritt bis Ende der Messpunkte, ohne äußeren Arduino-ISR-Wrapper |
| `timer_stop_call`, `timer_start_call` | Dauer der bestehenden Timer-Funktionsaufrufe |
| `blank_after_stop_to_start` | Pause nach Rückkehr von Timer Stop bis vor Timer Start; einschließlich Adresswechsel und Stichprobenvorbereitung |
| `timer_return_to_oe` | Rückkehr von Timer Start bis zum Messpunkt nach OE-Freigabe |
| `dma_prepare_to_start` | Vorbereitung der Folge-Bitplane bis zum Setzen des LCD-DMA-Startbits |
| `gdma_start_call` | Dauer des bestehenden GDMA-Startaufrufs |
| `dma_start_to_completion_observed` | Vom Startbit-Messpunkt bis zum beobachteten Ende der Übertragung |
| `dma_post_guard` | Bestehende Nachlaufpause einschließlich Messpunkt-Aufwand |
| `timer_return_to_dma_start` | Rückkehr von Timer Start bis zum LCD-DMA-Start |
| `bit_zero_before`, `bit_zero_after` | Interne Bitplane-0-Periode vor/nach der bestehenden Regelung |
| `minimum_bit_zero` | Bestehende Untergrenze der Bitplane-0-Periode |
| `estimated_bit_zero` | Bestehende ESP32-S3-Schätzung aus `dmaSetupTime` und Übertragungszeit |
| `timer_counter_when_stopped` | Tatsächlicher Timer-Zähler nach dem bestehenden Stop-Aufruf; keine isolierte Messung der Interrupt-Latenz |
| `requested_timer_period` | Tatsächlich angeforderte Periode: Bitplane-0-Periode × Gewicht |
| `sample_setup_work` | Zusätzlicher Aufwand für die Vorbereitung dieser Stichprobe |

Die DMA-Messpunkte betreffen die während der aktuellen Ausgabe geladene
Folge-Bitplane. Zuordnung und Timergewicht beziehen sich auf die aktuell
angezeigte Bitplane. Dadurch gehören Interrupt-Abstand und OE-Fenster zur
richtigen Ausgabephase.

## Grenzen der Messung

Auch diese sparsame Instrumentierung beeinflusst Laufzeiten. Zusätzlich zur
Stichprobe gibt es wenige Zähler-/Zeitstempeloperationen je Interrupt. Gemessene
Intervalle enthalten Messaufwand; die Werte sind keine unveränderte Referenzmessung.
Die Vorher-/Nachher-Refresh-Rate wird deshalb zusätzlich verglichen.

CPU-Zeitstempel ersetzen keine Oszilloskopmessung der GPIO-Flanken. Das OE-Fenster
beschreibt die globale Freigabe und nicht den optischen Puls eines einzelnen
Pixels. Die DMA-Fertig-Erkennung erfolgt nach dem bestehenden `timerRead()`;
dessen Ausführungszeit liegt teilweise innerhalb der Übertragung. Die Ausgabe
benennt daher ausdrücklich eine beobachtete Fertigstellung, keine separat
isolierte Busübertragungszeit.

## Rückweg und Datenerhalt

Vor OTA wurden aktuelle Konfiguration, Profile und Lookups aller vier Geräte
lesend gesichert. Nur .188 erhält das Diagnoseimage. Das zuvor geprüfte
Vier-Bitplane-Image samt passender ELF-Datei bleibt unter
`work/flightwall-timing-188/` verfügbar. Die privaten Sicherungen können
Zugangsdaten enthalten und gehören nicht ins Repository.

Die Rückkehr erfolgt über das normale Anwendungs-OTA, ohne Einstellungen
zurückzusetzen. Das Drei-Bitplane-.148-Image bleibt ebenfalls aus dem vorherigen
Versuch verfügbar. Es wird kein Bootloader und keine neue Partitionstabelle
installiert.

## Isolierter Timer-Versuch auf .188

`flightwall_128x64_timer_fast1` erzeugt `.148-b4-timerfast1` mit vier
Bitplanes und derselben Stichprobendiagnose. Nur diese Umgebung erhält eine
geprüfte private Kopie des Timer-Patches; reguläre Builds bleiben unverändert.
Der Patch ist auf den vorhandenen ESP32-S3 mit ESP-IDF 4.4.7 und Timer 0 der
Gruppe 0 begrenzt. Arduino übernimmt weiterhin Reservierung und ISR-Anmeldung.
Während des Scans werden Stop, Zählerzugriff und Neuarmierung über die
LL-Funktionen ausgeführt. Vor dem Start werden Alarm und Zähler angehalten,
alte Interrupts quittiert, der Zähler auf null gesetzt und der neue Alarm
programmiert. Ein eigener kurzer kritischer Abschnitt schützt die Operationen;
darin werden keine SDK-Timerfunktionen mit deren zusätzlicher Sperre aufgerufen.

Die Basisperiode wird vor der Verwendung und nach der gleitenden Schätzung auf
mindestens 18 µs begrenzt, damit die unveränderte DMA-Verarbeitung nach dem
Timerstart Zeit hat. Alle vier Gewichte bleiben 1:2:4:8. Dies ist eine vorsichtige
Startgrenze für den Versuch und keine gemessene absolute Hardwaregrenze.
Der Hardware-Mindestwert bleibt 12,2 µs. Pixeltakt (17,7778 MHz), DMA-Aufbau,
Warteschleife, beide 1-µs-Sicherheitszeiten und die Zeilenadress-Pausen bleiben
unverändert. Die Zählerreferenz der DMA-Zeitschätzung beginnt nun bei null.

`/api/matrix-timing` meldet zusätzlich `timer_path`, `callback_guard_us`,
`timer_starts` und `alarms_due_before_callback_return`. Letzterer zählt Alarme,
die bereits am Ende des laufenden Callbacks anstehen; er misst weder jeden
Interrupt-Latenzfall noch optisches Flimmern. Der bisherige Diagnose-Build bleibt
als Rückfallimage gesichert. Eine höhere gemessene Bildrate ersetzt die
Sichtprüfung besonders bei niedrigster Helligkeit nicht.

Erste Laufzeitprüfung des Timer-Versuchs bei unveränderten 14 % Helligkeit:
31 Messpunkte über rund drei Minuten, 99–100 Hz gegenüber zuvor rund 94 Hz aus
den mittleren IRQ-Abständen. Timerstart im Mittel 2,24 µs statt 6,25 µs.
Die gemessene DMA-Fertig-Erkennung blieb bei rund 7,8 µs. Kein verworfenes
Timing-Sample, kein zusätzlicher Neustart und keine WLAN-Neuverbindung;
MQTT verbunden. HTTPS-Routentests lieferten HTTP 200 / TLS 0 (eine Testantwort
wurde anschließend wegen der Flugposition verworfen). Interner RAM-Tiefstwert
61.612 Bytes, Netzwerk-Stackreserve mindestens 4.332 Bytes.

Bei rund 3,3 % der Timerstarts stand der nächste Alarm schon vor Callback-Ende
an. Der Timerpfad ist schneller, die unveränderte Verarbeitung nach dem Start
bleibt jedoch ein Engpass. Der Versuch belegt deshalb keine Flimmerfreiheit.
Die zuvor beobachteten zu kurzen P3-Intervalle traten in diesen Stichproben nicht
auf (kleinster gemessener P3-Abstand rund 150 µs). Konfiguration, Profile und
Lookups auf allen vier Controllern wurden abschließend verglichen; die drei
anderen Controller blieben auf der regulären .148 ohne Neustart durch die Arbeit.

## DMA-Vorbereitung vor dem Timerstart – erster isolierter Schritt

`flightwall_128x64_dma_prepare1` baut `.148-b4-dmaprep1` ausschließlich für den
128×64-Vier-Bitplane-Versuch auf .188. Der vorherige `timerfast1`-Build bleibt
als eigene Umgebung und Rückfallimage erhalten.

Nach dem Latch und der Zeilen-/Bitplane-Fortschaltung einschließlich eines
möglichen Bildpufferwechsels berechnet der Handler die nächste Datenadresse.
Mit weiterhin abgeschalteter Ausgabe werden LCD-Datenparameter, FIFO und
DMA-Deskriptor vorbereitet, `gdma_start()` ausgeführt und dessen bisherige
1-µs-Vorlaufpause abgewartet. Erst danach starten PWM-Timer und LED-Ausgabe;
`LCD_START` löst anschließend den Pixeltransfer aus. Der vollständige Transfer
und die bisherige 1-µs-Nachlaufpause werden weiterhin vor dem nächsten Latch
abgewartet. Der GDMA-Start benutzt unverändert die SDK-Funktion; die Umstellung
auf einen vollständig internen Startpfad ist ein weiterer, separater Schritt.

Unverändert bleiben der Pixeltakt, beide DMA-Sicherheitszeiten, Dummy-Phasen,
FIFO-Reset, Zeilenadress-Pausen, vier Bitplanes mit Gewichten 1:2:4:8 sowie die
Mindestperiode von 18 µs. Die DMA-Zeitschätzung beginnt weiter beim Timerstart;
die jetzt vorgezogene Vorbereitung wird dadurch nicht mehr zur Schätzung der
nach dem Timerstart verbleibenden Arbeit gezählt. Der Hardware-Mindestwert
bleibt bei 12,2 µs.

Die API kennzeichnet diesen Build mit `dma_preparation_before_timer: true`.
`timer_return_to_dma_start` misst weiterhin nur die Zeit nach der Rückkehr aus
dem Timerstart bis zum Transferstart. `dma_prepare_to_start` reicht dagegen
jetzt über den Timerstart hinweg und enthält dessen Aufwand; die Diagnoseseite
weist darauf hin. Die Mittelwertdifferenz aus `dma_prepare_to_start`,
`timer_start_call` und `timer_return_to_dma_start` ergibt näherungsweise die
vorgezogene Vorbereitungszeit bis zum Timerstart-Aufruf. Einzelne Minima oder
Maxima dieser Felder dürfen dafür nicht voneinander abgezogen werden.

Der Hosttest führt den tatsächlich erzeugten Scan- und DMA-Code mit einem
beobachtbaren LCD-Modell aus: 260 Bitplanes, alle 32 Zeilenpaare, zwei
Bildpufferwechsel, Quelladressen, PWM-Gewichte, Vorbereitung ohne Pixeltransfer
und Transferende vor dem nächsten Latch. Er ersetzt keine Messung der realen
Hardware. Weitere Prüfungen decken Image-/ELF-Bindung, Stack-/Speicherablage,
Netzwerktasks und die Abgrenzung zu den unveränderten regulären Builds ab.
Die bestehende indirekt aufgerufene SDK-Funktion `gdma_start()` liegt weiterhin
im Flash und wird im Prüfbericht ausdrücklich ausgewiesen; eine reine Prüfung
der direkt angesprungenen Funktionen belegt keine vollständig IRAM-sichere
Aufrufkette.

Diese erste Stufe schafft Zeitreserve nach dem Timerstart. Bei unveränderter
18-µs-Grenze verlängert sie zunächst die Dunkelpause und kann die Bildrate etwas
senken. Eine Verbesserung der Refresh-Rate erfordert danach eine separat
vermessene Verkürzung der Basisperiode; auch die mittlere Helligkeit muss dabei
kontrolliert werden. Der Build wurde anschließend ausschließlich auf .188
übertragen. Unmittelbar nach OTA entsprachen Konfiguration, Profile und Lookups
vollständig der frischen Sicherung. Die anderen Controller blieben unverändert.

Die erste dreiminütige Laufzeitprüfung bei weiterhin 14 % Helligkeit und 18 µs
Mindestperiode ergab:

| Messgröße | timerfast1 | dmaprep1 |
| --- | ---: | ---: |
| Timer-Rückkehr bis DMA-Start (Mittel) | 6,42 µs | 2,12 µs |
| Timer-Rückkehr bis DMA-Nachlaufende (Mittel) | 15,37 µs | 11,06 µs |
| DMA bis Fertig-Erkennung (Mittel) | 7,80 µs | 7,80 µs |
| DMA-Nachlaufpause einschließlich Messaufwand | 1,146 µs | 1,146 µs |
| Vor Callback-Ende fällige Alarme | 3,25 % in frischer Referenzmessung | 1 bei rund 2,58 Millionen Starts |
| Gemeldete Refresh-Rate | 99–100 Hz | 94–95 Hz |

Die Vorverlegung hat rund 4,3 µs Arbeit aus der laufenden PWM-Periode entfernt.
Die verbleibende Zeitknappheit ist damit deutlich reduziert. Die zusätzliche
Dunkelpause erklärt die zunächst niedrigere Refresh-Rate bei unveränderter
Mindestperiode. Ein anschließender Versuch mit kürzerer Mindestperiode steht
noch aus; dieser Vergleich beinhaltet keine solche Verkürzung und keinen
beschleunigten GDMA-Start. WLAN und MQTT blieben verbunden; nach dem
OTA-Neustart trat kein zusätzlicher Neustart auf. Profile und Lookups blieben
auch bei der Abschlusskontrolle identisch. Die erst während der Messung
geänderten Werte (Radius 30 km, manuelle Helligkeitsstufe 3) wurden vom Nutzer
als eigene Änderungen bestätigt. Nach dessen weiteren Helligkeitstests wurde
die inzwischen auf 0 stehende manuelle Stufe entsprechend seiner Vorgabe wieder
auf 3 gesetzt; die vorgefundene ausgeschaltete Automatik und alle übrigen
Einstellungen, Profile und Lookups blieben dabei erhalten, ohne Neustart.
Die tatsächliche Helligkeit blieb während der ursprünglichen Timing-Messung
über alle Messpunkte bei 14 %. Der Nutzer bestätigte anschließend eine
fehlerfreie Darstellung in allen von ihm getesteten Helligkeitsstufen.


## 16-µs-Versuch auf .188

`flightwall_128x64_dma_prepare16` erzeugt `.148-b4-dmaprep16`. Nur diese Umgebung
setzt `FLIGHTWALL_S3_TIMER_16US`; alle bisherigen Testumgebungen behalten 18 µs.
Die 16-µs-Option erfordert den bereits vorgezogenen DMA-Vorbereitungspfad.
Der gemeinsame Header leitet die Timer-Ticks aus der gewählten Mikrosekunden-
Grenze ab: 640 statt 720 Ticks bei 40 MHz. Die API meldet denselben Wert über
`callback_guard_us`; die vier PWM-Gewichte bleiben unverändert.

Die erzeugten drei Protomatter-Treiberquellen sind bytegleich mit dem
18-µs-Build. Pixeltakt, GDMA-Start, FIFO-/Dummy-Konfiguration, Transferabschluss,
DMA-Sicherheitszeiten und Zeilenadress-Pausen bleiben unverändert. Geprüft
wurden beide Perioden im Scan-Modell, Build-Abgrenzung, Timing-Serializer,
IRAM-/Speicherablage, Netzwerktasks und Image-/ELF-Zuordnung. Die tatsächlich
angeforderten Mindestperioden 16/32/64/128 µs wurden nach OTA auf .188 überprüft.

Die frische Referenzmessung mit 18 µs und die anschließende dreiminütige
16-µs-Messung liefen bei unveränderten 57 % Helligkeit (manuelle Stufe 3):

| Messgröße | 18 µs | 16 µs |
| --- | ---: | ---: |
| Refresh-Rate | 94–95 Hz | 103–105 Hz, Median 104 Hz |
| Vor Callback-Ende fällige Alarme | 0 bei 522.848 Starts im 43-s-Referenzfenster | 84 bei 2.694.974 Starts seit OTA, ca. 0,0031 % |
| DMA bis Fertig-Erkennung | ca. 7,80 µs | ca. 7,80 µs |
| DMA-Nachlaufpause einschließlich Messaufwand | ca. 1,15 µs | ca. 1,15 µs |

Die erwartete Verkürzung beträgt 960 µs pro Bild (32 Zeilenpaare, Summe der
Bitplane-Gewichte 15, jeweils 2 µs weniger Basiszeit). Die Bildrate steigt
entsprechend um rund 10 %. Die Alarmereignisse sind sehr selten, aber häufiger
als mit 18 µs; die Messungen enthalten weiterhin den Aufwand der aktiven
Timing-Diagnose. Die unterschiedlich langen Beobachtungsfenster sind bei der
Bewertung der Ereigniszahlen zu beachten. Der Nutzer bestätigte eine
fehlerfreie Darstellung bei der aktuellen Helligkeit; eine gesonderte
Sichtprüfung dieses Builds bei niedrigster Helligkeit ist damit nicht belegt.

Während der Kontrolle blieben WLAN und MQTT verbunden, ohne zusätzlichen
Neustart. Der interne RAM-Tiefstwert betrug 61.452 Bytes; die Netzwerk-
Stackreserve mindestens 4.332 Bytes. Konfiguration, Profile und Lookups auf .188
blieben identisch zur unmittelbar vor OTA erstellten Sicherung; Radius 30 km
und manuelle Helligkeitsstufe 3 blieben erhalten. Die anderen drei Controller
wurden nur lesend geprüft und blieben unverändert. Das gesicherte 18-µs-Image
mit passendem ELF bleibt als Rückfallversion verfügbar.


## 15-µs-Versuch auf .188

`flightwall_128x64_dma_prepare15` erzeugt `.148-b4-dmaprep15` mit
`FLIGHTWALL_S3_TIMER_15US`. Die Umgebung erbt direkt vom 18-µs-Vorbereitungsbuild,
damit die 16-µs-Option nicht gleichzeitig gesetzt ist. Ein gleichzeitiges
Aktivieren beider Optionen wird beim Kompilieren abgewiesen. Die Mindestperiode
beträgt 600 Ticks bei 40 MHz; die API meldet `callback_guard_us: 15`.
Tatsächlich angeforderte Mindestperioden von 15/30/60/120 µs wurden überprüft.

Die drei erzeugten Treiberdateien sind bytegleich mit denen des 16-µs-Builds.
Pixeltakt, GDMA-Start, Vorbereitung vor dem Timer, Dummy-Phasen, FIFO-Reset,
Transferabschluss, DMA-Sicherheitszeiten und Zeilenadress-Pausen bleiben
unverändert. Modelltests für 15 und 16 µs, Versionsabgrenzung, Timing-Serializer,
IRAM-/Speicherablage, Netzwerktasks und Image-/ELF-Bindung wurden erfolgreich
geprüft. Vor OTA wurden Konfigurationen, Profile und Lookups aller vier
Controller sowie das passende 16-µs-Rückfallimage mit ELF gesichert.

Die frische 16-µs-Referenz und die anschließende dreiminütige 15-µs-Kontrolle
liefen bei unveränderter manueller Stufe 3 (57 %):

| Messgröße | 16 µs | 15 µs |
| --- | ---: | ---: |
| Refresh-Rate | 104–105 Hz | 109–110 Hz, Median 110 Hz |
| Vor Callback-Ende fällige Alarme | 22 bei 576.910 Starts im 43-s-Referenzfenster, ca. 0,0038 % | 366 bei 2.754.044 Starts seit OTA, ca. 0,0133 % |
| DMA bis Fertig-Erkennung | ca. 7,80 µs | ca. 7,80 µs |
| DMA-Nachlaufpause einschließlich Messaufwand | ca. 1,15 µs | ca. 1,15 µs |

Die erwartete Verkürzung beträgt 480 µs pro Bild (32 Zeilenpaare, Summe der
Bitplane-Gewichte 15, jeweils 1 µs weniger Basiszeit). Der Refresh-Gewinn liegt
bei rund 5 %. Die Alarmereignisse bleiben selten, treten aber häufiger auf
als mit 16 µs; die Zeitreserve ist kleiner. Die unterschiedlich langen
Beobachtungsfenster und der Aufwand der aktiven Timing-Diagnose sind bei der
Bewertung zu berücksichtigen. Der Nutzer bestätigte eine fehlerfreie
Darstellung bei der aktuellen Helligkeit.

WLAN und MQTT blieben während der Messung verbunden, ohne zusätzlichen Neustart.
Der interne RAM-Tiefstwert betrug 61.824 Bytes; die Netzwerk-Stackreserve
mindestens 4.332 Bytes. Konfiguration, Profile und Lookups waren nach dem Test
identisch zur unmittelbaren Sicherung vor OTA. Die anderen Controller blieben
unverändert. Erst nach Abschluss der Vergleichsmessung wurde .188 auf separaten
Nutzerwunsch auf die niedrigste feste Helligkeit (manuelle Stufe 0, 14 %) gesetzt.
Radius 30 km, alle anderen Einstellungen, Profile und Lookups blieben dabei
erhalten; es gab dafür keinen weiteren Neustart. Dieser Helligkeitswechsel ist
nicht Teil der oben verglichenen Timing-Daten. Eine Sichtprüfung des
15-µs-Builds bei 14 % steht noch aus.


## 14-µs-Versuch auf .188

`flightwall_128x64_dma_prepare14` erzeugt `.148-b4-dmaprep14` mit
`FLIGHTWALL_S3_TIMER_14US`. Die Umgebung erbt direkt vom Vorbereitungsbuild;
die 14-/15-/16-µs-Optionen sind gegenseitig ausgeschlossen und setzen alle die
vorgezogene DMA-Vorbereitung voraus. Die Mindestperiode beträgt 560 Ticks bei
40 MHz; API und reale Messung bestätigen 14/28/56/112 µs.

Die drei erzeugten Treiberdateien sind bytegleich mit denen des 15-µs-Builds.
Pixeltakt, GDMA-Start, Vorbereitung vor dem Timer, Dummy-Phasen, FIFO-Reset,
Transferabschluss, DMA-Sicherheitszeiten und Zeilenadress-Pausen bleiben
unverändert. Modelltests für 14 und 15 µs, Versionsabgrenzung, Timing-Serializer,
IRAM-/Speicherablage, Netzwerktasks und Image-/ELF-Bindung wurden erfolgreich
geprüft. Vor OTA wurden Konfigurationen, Profile und Lookups aller vier
Controller sowie das passende 15-µs-Rückfallimage mit ELF gesichert.

Die frische 15-µs-Referenz und die anschließende dreiminütige 14-µs-Kontrolle
liefen bei unveränderter niedrigster Helligkeit (manuelle Stufe 0, 14 %):

| Messgröße | 15 µs | 14 µs |
| --- | ---: | ---: |
| Refresh-Rate | 109–110 Hz | 115–116 Hz, Median 116 Hz |
| Vor Callback-Ende fällige Alarme | 68 bei 608.613 Starts im 43-s-Referenzfenster, ca. 0,0112 % | 942 bei 2.915.096 Starts seit OTA, ca. 0,0323 % |
| DMA bis Fertig-Erkennung | ca. 7,80 µs | ca. 7,80 µs |
| DMA-Nachlaufpause einschließlich Messaufwand | ca. 1,15 µs | ca. 1,15 µs |

Die erwartete Verkürzung beträgt 480 µs pro Bild. Der Refresh-Gewinn liegt
bei rund 5–6 %. Die Alarmereignisse sind weiterhin selten, aber etwa dreimal
so häufig wie im frischen 15-µs-Referenzfenster. Die unterschiedlich langen
Beobachtungsfenster und der Aufwand der aktiven Timing-Diagnose sind bei der
Bewertung zu berücksichtigen. Der Nutzer bestätigte eine fehlerfreie
Darstellung bei niedrigster Helligkeit, das Flimmern wirke jedoch ähnlich
wie bei 15 µs. Der messbare Refresh-Gewinn bedeutet somit keinen bestätigten
wahrnehmbaren Flimmergewinn.

WLAN und MQTT blieben während der Messung verbunden, ohne zusätzlichen Neustart.
Der interne RAM-Tiefstwert betrug 61.736 Bytes; die Netzwerk-Stackreserve
mindestens 4.332 Bytes. Konfiguration, Profile und Lookups waren nach dem Test
identisch zur unmittelbaren Sicherung vor OTA. Radius 30 km, manuelle Stufe 0
und ausgeschaltete Helligkeitsautomatik bleiben erhalten. Die anderen drei
Controller wurden nur lesend geprüft und blieben unverändert. Auf .188 bleibt
der angeforderte 14-µs-Testbuild aktiv; die gesicherte 15-µs-Version ist als
Rückfallversion verfügbar.


## 13-µs-Versuch auf .188

`flightwall_128x64_dma_prepare13` erzeugt `.148-b4-dmaprep13` mit
`FLIGHTWALL_S3_TIMER_13US`. Die Umgebung erbt direkt vom Vorbereitungsbuild;
die 13-/14-/15-/16-µs-Optionen sind gegenseitig ausgeschlossen und setzen alle
die vorgezogene DMA-Vorbereitung voraus. Die Mindestperiode beträgt 520 Ticks
bei 40 MHz; API und reale Messung bestätigen 13/26/52/104 µs. Die vorhandene
Hardware-Untergrenze bleibt unverändert bei 488 Ticks bzw. 12,2 µs.

Die drei erzeugten Treiberdateien sind bytegleich mit denen des 14-µs-Builds.
Pixeltakt, GDMA-Start, Vorbereitung vor dem Timer, Dummy-Phasen, FIFO-Reset,
Transferabschluss, DMA-Sicherheitszeiten und Zeilenadress-Pausen bleiben
unverändert. Modelltests für 13 und 14 µs, Versionsabgrenzung, Timing-Serializer,
IRAM-/Speicherablage, Netzwerktasks und Image-/ELF-Bindung wurden erfolgreich
geprüft. Vor OTA wurden Konfigurationen, Profile und Lookups aller vier
Controller sowie das passende 14-µs-Rückfallimage mit ELF gesichert.

Vor diesem Versuch hatte der Nutzer die Helligkeit zwischenzeitlich auf
manuelle Stufe 6 (100 %) und den Radius auf 18 km geändert. Diese aktuellen
Werte wurden erhalten. Die frische 14-µs-Referenz und die anschließende
dreiminütige 13-µs-Kontrolle liefen beide bei unveränderten 100 % Helligkeit:

| Messgröße | 14 µs | 13 µs |
| --- | ---: | ---: |
| Refresh-Rate | 116 Hz | 122–124 Hz, Median 123 Hz |
| Vor Callback-Ende fällige Alarme | 166 bei 625.302 Starts im 42-s-Referenzfenster, ca. 0,0265 % | 5.918 bei 3.213.765 Starts seit OTA, ca. 0,1841 % |
| DMA bis Fertig-Erkennung | ca. 7,80 µs | ca. 7,80 µs |
| DMA-Nachlaufpause einschließlich Messaufwand | ca. 1,15 µs | ca. 1,15 µs |

Die erwartete Verkürzung beträgt 480 µs pro Bild. Der Refresh-Gewinn liegt
bei rund 6 %. Die Alarmereignisse sind deutlich häufiger als mit 14 µs; die
Zeitreserve ist entsprechend kleiner. Die unterschiedlich langen
Beobachtungsfenster und der Aufwand der aktiven Timing-Diagnose sind bei der
Bewertung zu berücksichtigen. Aus den vorhandenen Zählern allein lässt sich
nicht bestimmen, welcher Anteil auf die Stichprobenerfassung zurückgeht.
Der Nutzer bestätigte eine fehlerfreie Darstellung und weniger wahrgenommenes
Flimmern als mit 14 µs, bei der aktuellen Helligkeit von 100 %.

WLAN und MQTT blieben während der Messung verbunden, ohne zusätzlichen Neustart.
Der interne RAM-Tiefstwert betrug 59.072 Bytes; die Netzwerk-Stackreserve
mindestens 4.164 Bytes. Konfiguration, Profile und Lookups waren nach dem Test
identisch zur unmittelbaren Sicherung vor OTA. Radius 18 km, manuelle Stufe 6
und ausgeschaltete Helligkeitsautomatik bleiben erhalten. Die anderen drei
Controller wurden nur lesend geprüft und blieben unverändert. Auf .188 bleibt
der angeforderte 13-µs-Testbuild aktiv; die gesicherte 14-µs-Version ist als
Rückfallversion verfügbar. Eine Sichtprüfung dieses Builds bei niedrigster
Helligkeit ist durch diese Rückmeldung nicht belegt.


## Übernahme des 13-µs-Builds auf .196

Auf Nutzerwunsch wurde exakt das auf .188 geprüfte Image `.148-b4-dmaprep13`
(SHA-256 `880ce9e8596f73684c51202b136622e165be957658570f939f04ff37a343d546`)
auch auf .196 installiert. Die Hardwarevariante `matrixportal_s3_128x64` wurde
vorher geprüft. .196 wechselte damit von der regulären .148 mit drei auf den
Testbuild mit vier Bitplanes. Einstellungen wurden nicht von .188 übernommen:
Konfiguration, Einstellungsprofile und Lookups auf .196 wurden unmittelbar vor
OTA gesichert und nach OTA sowie am Ende der Kontrolle identisch verglichen.
Das vorherige .148-Image samt passendem ELF bleibt als Rückfallversion gesichert.

Die WLAN-Wiederverbindung nach OTA war verzögert. Beim ersten bestätigten
Status betrug die Laufzeit 65 Sekunden, der WLAN-Neuverbindungszähler stand auf 1.
Während der anschließenden dreiminütigen Kontrolle blieb dieser Zähler auf 1;
WLAN und MQTT blieben verbunden und es gab keinen zusätzlichen Neustart.
Der gespeicherte Absturzdatensatz blieb unverändert und stammt weiterhin aus
Firmware .143; ein neuer Absturz des Testbuilds wurde nicht festgestellt.

Die Messung bei unveränderten 43 % Helligkeit ergab 122–124 Hz, Median 123 Hz.
Die tatsächlichen Mindestperioden 13/26/52/104 µs wurden überprüft. Seit Start
wurden 7.942 vor Callback-Ende fällige Alarme bei 4.540.569 Timerstarts erfasst
(ca. 0,175 %); im engeren dreiminütigen Messfenster waren es ca. 0,212 %.
Die Timing-Diagnose bleibt aktiv. Der interne RAM-Tiefstwert betrug 61.236 Bytes,
die Netzwerk-Stackreserve mindestens 4.332 Bytes. Reguläre Routenabfragen
antworteten im Prüfzeitraum mit HTTP 200. Status- und Timing-Seiten waren
vollständig erreichbar. Der unveränderte experimentelle Seitentitel der
Timing-Seite nennt noch .188; die API-Werte kommen vom tatsächlich aufgerufenen
Controller .196. Eine Sichtbestätigung für .196 steht noch aus.

Die anderen drei Controller (.105, .189 und .188) wurden nur lesend geprüft;
ihre Firmwarestände, Konfigurationen, Profile und Lookups blieben unverändert.


## 128×32 bestätigt und Übernahme in .149

Auch .105 wurde mit vier Bitplanes und 13 µs geprüft. Wegen der 16 statt
32 Zeilenpaare wird ausschließlich für 128×32 die nominale Refresh-Grenze
auf 350 Hz gesetzt, damit die Mindestperiode tatsächlich 13 µs erreicht.
Pixeltakt und DMA-Sicherheitszeiten bleiben unverändert. Gemessen wurden
247–248 Hz (Median 248 Hz) über 179 Sekunden. 4.583 von 3.487.768
Timerstarts wurden vor Callback-Ende fällig (0,1314 %). Dies ist eine
Timing-Messung, kein Nachweis sichtbarer Bildfehler. Der Anwender hat Farben,
Zeilen und sämtliche kleinen Displayseiten als vollständig korrekt bestätigt.

Der interne RAM-Tiefstwert betrug 92.840 Bytes, die Netzwerk-Stackreserve
4.196 Bytes. WLAN blieb ohne Neuverbindung verbunden. Konfiguration, Profile
und Lookups sowie die anderen Controller blieben unverändert.

Die regulären Matrix-Builds ab .149 übernehmen vier Bitplanes, den schnellen
Timerpfad, vorbereitete DMA-Transfers und die 13-µs-Mindestperiode. Die
Timing-Diagnose ist für beide Größen verfügbar. Headless bleibt ohne
Matrixtreiber. Die alten Test-Environments behalten ihre Versionskennungen.
Die Release-Builds wurden lokal für alle drei Varianten gebaut; dies allein
bedeutet keine Installation auf den Controllern.
