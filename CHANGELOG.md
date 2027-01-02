# Changelog

## 3.6.1.152 – 2027-01-02

- Reguläre Firmwarekennung ohne historischen Plattformzusatz: alle drei Buildziele verwenden `3.6.1.152`. Hardwarevarianten und die Auswahlprüfung bleiben separat und unverändert.
- Routendienst-User-Agent von der fest eingetragenen `.56` auf dieselbe aktuelle Versionskennung aktualisiert; Kontaktadresse und Abrufverhalten unverändert. Prüfung verhindert künftig eine abweichende Dienstkennung.
- Startanzeige, aktuelle Anleitungen und Browser-Testwerkzeuge berücksichtigen das neue Format. Release-Tag-Prüfung mit `v3.6.1.152` getestet. Historische Versionskennungen, Git-Tags und explizite alte Diagnose-Builds bleiben erhalten.
- Keine neuen gespeicherten Einstellungen und keine Änderungen an Konfigurationen, Profilen oder Lookups.

## 3.6.1-dual-target.151 – 2027-01-02

- Standortmenü: eigene Gruppe „Weitere Flughäfen“ mit Dubai International (DXB) und Abu Dhabi / Zayed International (AUH), Koordinaten und Platzhöhe aus OurAirports. Blickrichtung wird beim Anlegen aus dem aktiven Profil übernommen.
- Lokale und regionale Vorlagen behalten ihre Entfernungsangaben; zusätzliche Vorlagen erhalten keine unzutreffende Entfernung. Flughäfen werden gruppenübergreifend nicht doppelt angeboten.
- Die Auswahl legt wie bisher ein eigenes Standortprofil an; Aktivierung erst nach Speichern. Keine automatische Änderung vorhandener Standorte, Konfigurationen, Betriebsprofile oder Lookups.

## 3.6.1-dual-target.150 – 2026-12-31

- Windwarnung für beide Matrixgrößen und Webdisplay um die aktuelle Windrichtung ergänzt: meteorologisch „aus“, mit Kompasskürzel und auf 128×64/Web zusätzlich echtem Gradzeichen. Null Grad wird als Nord erkannt; Rundung am Nordübergang zeigt 0° statt 360°.
- Fehlende, zuletzt ungültige oder über 15 Minuten alte Richtungswerte zeigen „Richtung unbekannt“. Die Warnung bleibt unabhängig davon aktiv; Richtungsänderungen verlängern die Böen-Haltezeit nicht und werden nicht als Richtung der Höchstböe ausgegeben.
- Bei alleiniger Windwarnung werden Böen und Windrichtung abonniert. Nach Wechsel der MQTT-Konfiguration wird bis zur nächsten gültigen Meldung keine alte Richtung übernommen. Keine neuen gespeicherten Einstellungen; Konfigurationen, Profile und Lookups bleiben erhalten.
- Tests der tatsächlichen Snapshot-/MQTT-/JSON-/Matrixpfade für beide Größen, 125/128 Pixel und beide Sprachen sowie Webbanner, ungültige/stale Werte und Zeitüberlauf.

## 3.6.1-dual-target.149 – 2026-12-31

- Beide Matrixvarianten übernehmen den auf .188, .196 und .105 geprüften Vier-Bitplane-Pfad mit 13 µs Mindestperiode und Gewichten 1:2:4:8. Kleine und große Pinbelegung bleiben unverändert.
- Deterministischer ESP32-S3-Timerstart mit zurückgesetztem Zähler; DMA-Vorbereitung vor dem Timerstart. Pixeltakt, FIFO-/Dummy-Konfiguration, Transferabschluss und Sicherheitszeiten bleiben erhalten.
- Die softwareseitige Refresh-Schätzung ist für 128×32 so angepasst, dass die 13 µs tatsächlich wirksam sind. Im bestätigten Test etwa 248 Hz auf 128×32 und 123 Hz auf 128×64; Timing-Diagnose und Alarmzähler bleiben verfügbar.
- Geräteunabhängige Timing-Seite mit korrekter Displayhöhe und Zeilenpaarzahl; Stichprobenmessung, keine optische Pulsmessung. Native Tests und Binärprüfungen für beide Größen im Workflow.
- GitHub Releases enthalten jetzt alle drei Firmwarevarianten einschließlich 128×64 im Manifest und in SHA256SUMS. Headless-Verhalten, Konfigurationen, Profile und Lookups bleiben erhalten.

## 3.6.1-dual-target.148 – 2026-12-29

- Flugverfolgung: Zielcode und verfügbarer Flughafenname in eigener Webzeile und auf der 128×64-Statusseite. 128×32 wechselt auf der Statusseite zwischen Zielcode und Region.
- Nur frische, zum verfolgten Flug und Transponder passende Routen; keine Zielangabe bei fehlender/verwerfener Route oder mehrdeutiger Mehrstopp-Route. Keine zusätzlichen Routenabfragen.
- Konfigurationen, Profile und Lookups bleiben unverändert.

## 3.6.1-dual-target.147 – 2026-12-29

- 128×64-Verfolgung: zwei klare Seiten statt acht dicht belegter Zeilen. Suchseite mit großer Entfernung, Richtungspfeil, relativer Zielrichtung und kleinerem Kurs; Statusseite mit Flugphase, Region, Höhe und Geschwindigkeit. Wechsel alle acht Sekunden.
- Echtes Gradzeichen als gezeichneter Pixelring auf beiden Matrixgrößen; kein ASCII-„d“ mehr. Webwerte und absolute Peilung bleiben erhalten.
- Pixeltests für Gradzeichen bei einfacher/doppelter Größe, Seitenwechsel, Pfeilgrenzen und Beschnitt; Vorschauen aus dem tatsächlichen Renderer. Konfigurationen, Profile und Lookups unverändert.

## 3.6.1-dual-target.146 – 2026-12-27

- Flugverfolgung: Entfernung vom aktiven Standort, Peilung und relative Blickrichtung zum Flugzeug sowie unabhängiger gemeldeter Flugkurs auf Matrix und Web. Standort-/Blickrichtungswechsel projizieren die frische Zielposition neu.
- 128×64: gemeinsame Seite mit allen Werten; 128×32: Such- und Statusseite wechseln alle acht Sekunden. Fehlende/veraltete Positionen und fehlender Kurs werden ausdrücklich behandelt.
- Keine neuen gespeicherten Einstellungen und keine Änderungen an Profilen oder Lookups.

## 3.6.1-dual-target.145 – 2026-12-27

- Flugverfolgung: deutsche Phasenanzeige in Matrix und Web von „Landeanflug vermutlich“ auf „Landeanflug vermutl.“ gekürzt.
- Keine Änderungen an Konfigurationen, Profilen oder Lookups.

## 3.6.1-dual-target.144 – 2026-12-28

- Optionale zeitlich begrenzte Flugverfolgung per Rufzeichen oder aktuellem Flug auf Matrix und Webdisplay, standardmäßig aus; Beenden und Radar-Klick kehren zur Automatik zurück. Keine Änderungen an gespeicherten Einstellungen, Profilen und Lookups.
- Globale adsb.fi-Rufzeichenabfragen teilen den bestehenden LAN-Takt und die 429-Pausen. Frische Positionen vor Radius-/Höhenfiltern, Bindung an Transponderkennung, ausdrückliche Warte-/Signalverlustanzeige.
- Flugphasen aus mehreren Beobachtungen, bestätigte Start-/Landeereignisse nur nach beobachtetem Bodenwechsel; Anflug-/Startvermutungen gekennzeichnet.
- Geografische Statusangaben aus kompakten, öffentlichen Natural-Earth-Polygonen für Länder, britische Landesteile und Meeresgebiete. Herkunft und reproduzierbarer Generator mitgeliefert.
- Native Phasen-, Geografie-, API-, Bedienungs- und Matrixgrenztests für alle Varianten.

## 3.6.1-dual-target.143 – 2026-12-27

- LAN-weit abgestimmte adsb.fi-Zeitfenster für bis zu acht Controller, mit gemeinsamer UTC-Zeit und stabilisierter Teilnehmerliste. Lokale Empfänger behalten fünf Sekunden Abstand.
- HTTP 429 löst steigende Pausen von 30 bis 300 Sekunden aus; gültiges längeres Retry-After (Sekunden oder HTTP-Datum) wird bis 24 Stunden berücksichtigt. Pausen werden im LAN geteilt.
- Zeitfenster, Teilnehmer, Pausen und Ressourcenreserve in der ADS-B-Quellendiagnose und API. Normales Warten gilt nicht als Abruffehler; manuelle Tests umgehen die Pausen nicht.
- Bestehende Konfigurationen, Profile und Lookup-Ergänzungen unverändert.

## 3.6.1-dual-target.142 – 2026-12-27

- Letzter Fehler je ADS-B-Quelle bleibt nach erfolgreichen Abrufen erhalten, mit HTTP-/Transportstatus, Alter, Standort und geografischer Prüfung auf Statusseite und Status-API. Speicherung seit Neustart ohne zusätzliche Flashschreibvorgänge.
- Lokale Ersatzquellen werden nur mit frischen Positionen im aktuellen Radar-Erfassungsbereich übernommen, unabhängig von Anzeige-Filtern. Gültige leere bevorzugte Feeds und standortgebundene adsb.fi-Abfragen bleiben zulässig. Keine geografisch unpassenden Erfolgsmeldungen oder Radarüberschreibungen.
- Keine Änderungen an Konfigurationen, Profilen oder Lookups.

## 3.6.1-dual-target.141 – 2026-12-27

- Vereinfachtes Profil beider Matrixgrößen: Special-Symbol neben der Flugnummer auf beiden Datenseiten und lokalisierte Klassenbezeichnung bei der Airline auf der Informationsseite. Reservierte Bereiche verhindern Überlagerungen; die Seitenzeit berücksichtigt den kombinierten Text.
- Bisherige Layouts und alle Einstellungen unverändert. Flughafen-Lookups um FDF sowie KHOP/HOP ergänzt.

## 3.6.1-dual-target.140 – 2026-12-26

- Optionale Windwarnung für beide Matrixgrößen und das Webdisplay, standardmäßig aus. Einstellbarer Böen-Grenzwert (1–300 km/h, Anfangswert 60 km/h), zehn Minuten Haltezeit ab der letzten neuen Meldung am oder über dem Grenzwert.
- Warnseite vier Sekunden alle zwanzig Sekunden, zusätzlich dauerhaftes Webbanner mit Höchstböe, Grenzwert und Restzeit. Seitenzeiten pausieren; Nachtruhe, Display-aus und Transpondernotfälle behalten Vorrang.
- Retained- und DUP-Meldungen sowie wiederholtes Zeichnen verlängern die Warnung nicht. MQTT kann nur für die Warnung verwendet werden.
- Warnkonfiguration atomar gespeichert und in Betriebsprofilen sowie Sicherungen enthalten; ältere Daten übernehmen aus / 60 km/h.

## 3.6.1-dual-target.139 – 2026-12-26

- Vorausschauendes Routenladen für erwartete Eintritte innerhalb von drei Minuten auf allen Varianten. Bis zu vier nach Eintrittszeit sortierte Kandidaten unter Beachtung von Standort, Radius und Filtern.
- Separat begrenzte Vorladeziele verändern weder Radar noch Journale. Vorladen verwendet die bestehenden Sammelabfragen und Caches; ausgewählte Flüge und manuelle Tests haben Vorrang.
- Begrenzte Arbeitsmenge und Wiederholungsabstände; Diagnosewerte in `/api/status`. Konfigurationen, Betriebsprofile und Lookup-Ergänzungen unverändert.

## 3.6.1-dual-target.138 – 2026-12-26

- Vereinfachtes Seitenprofil: fehlende Routen durch Entfernung/Höhe, Steig-/Sinkindikator, Blickrichtungspfeil und CPA auf 128×64 bzw. Entfernung/CPA auf 128×32 ersetzen. Kein „Route unbekannt“ während fehlender Routeninformationen.
- Eintreffende Routen erhalten einen vollständigen Textlauf auf der aktuellen Informationsseite. Bereits gültige Routen desselben Flugzeugs bleiben bei einer laufenden erneuten Abfrage erhalten; Flugzeug- und Sitzungwechsel sowie verworfene Antworten übernehmen keine alte Route.

## 3.6.1-dual-target.137 – 2026-12-26

- Wählbares vereinfachtes Seitenprofil für beide Matrixgrößen: Beobachten, Fluginformationen und Radar. Standard bleiben die bisherigen Seiten; deren Einstellungen bleiben gespeichert.
- Feste Bereiche für Höhe, Steig-/Sinkindikator und Blickrichtung; begrenzte Textläufe für lange Airline-, Typ- und Routennamen. Beobachtungszeit vor nahem CPA verlängert.
- Seitenprofil in Betriebsprofilen und Konfigurationssicherungen enthalten; ältere Sicherungen behalten das bisherige Verhalten.
- Lookup-Tabellen um WUX, URC, SIR, EUL und FSE ergänzt.

## 3.6.1-dual-target.136 – 2026-12-23

- Geglättete Trendpfeile für Temperatur und Feuchte über 15 Minuten sowie Luftdruck über eine Stunde auf beiden Matrixgrößen, im Webdisplay und auf der Statusseite.
- Trendhistorie im PSRAM. Quellen- und Standortwechsel sowie veraltete Daten starten die Sammlung neu.
- Lookups um PBI, KKN und BFX ergänzt.

## 3.6.1-dual-target.135 – 2026-12-23

- Optionaler Flugzeug-Finder für beide Matrixgrößen. Zeigt nach einem Radarklick acht Sekunden Richtung, Höhenwinkel und CPA-Countdown. Standardmäßig aus und in Betriebsprofilen enthalten.
- Flughafen- und Airline-Lookups um TRD, GRK, ZAZ, VCP, EAF, XGO und AWS ergänzt.

## 3.6.1-dual-target.134 – 2026-12-21

- Weihnachtsengel mit Heiligenschein und Flügelschlag auf beiden Matrixgrößen und in der Figurenvorschau. Auf 128×64 schwebt er über der Baumspitze, winkt und lässt Funken fallen.

## 3.6.1-dual-target.133 – 2026-12-21

- Deutlichere Pferdesilhouette mit längerer Schnauze, Mähne, hängendem Schweif und diagonalem Trab auf beiden Matrixgrößen und in der Vorschau.

## 3.6.1-dual-target.132 – 2026-12-21

- Bagger, landender Hubschrauber mit einem Päckchen und trabendes Pferd als sporadische Weihnachtsbesucher auf beiden Matrixgrößen und in der Figurenvorschau.
- Lookups um LKCV und ELJ ergänzt.

## 3.6.1-dual-target.131 – 2026-12-20

- Nachtruhe mit wählbarer niedrigster Helligkeit auf beiden Matrixgrößen. Standard bleibt „Ganz aus“.
- Lookups um UAB und FTY ergänzt.

## 3.6.1-dual-target.130 – 2026-12-19

- Uhrzeit und Richtung auf der 128×32-Flughafentafel vertikal am Rufzeichen ausgerichtet.

## 3.6.1-dual-target.129 – 2026-12-19

- Fallblatt-Animation der Flughafentafel auf 520 ms pro Zeichen verlangsamt. Der Seitenwechsel erfolgt weiterhin alle fünf Sekunden.

## 3.6.1-dual-target.128 – 2026-12-19

- Geänderte Zeichen der Flughafentafel klappen auf beiden Matrixgrößen einzeln um eine horizontale Achse. Unveränderte Zeichen bleiben stehen.

## 3.6.1-dual-target.127 – 2026-12-19

- Wählbare Flughafentafel als Ruheanzeige für 128×32 und 128×64. Zeigt letzte Beobachtungen aus dem Tagesjournal mit Uhrzeit, Rufzeichen und Richtung. Standardmäßig aus.
- Flughafen-Lookups um AJA, BEL und NRK ergänzt.

## 3.6.1-dual-target.126 – 2026-12-19

- Weihnachtsgiraffe mit längerem Hals und größeren, kontrastreicheren braunen Flecken. Gilt auch für die Vorschau.

## 3.6.1-dual-target.125 – 2026-12-19

- Giraffe als Weihnachtsbesucher auf beiden Matrixgrößen und in der Vorschau. Sie schreitet durch den Schnee, dreht bei einem kurzen Halt den Kopf und wackelt mit den Ohren.
- Flughafen-Lookups um MTN und EEEI ergänzt.

## 3.6.1-dual-target.124 – 2026-12-18

- Der Pinguin hält in der Bildmitte an, winkt zweimal mit dem Flügel und watschelt im bisherigen Tempo weiter. Die Weihnachtsszene und die Vorschau verwenden dieselbe verlängerte Animation.

## 3.6.1-dual-target.123 – 2026-12-18

- Aufrechter Pinguin mit weißem Bauch, orangefarbenem Schnabel und watschelndem Gang auf beiden Matrixgrößen und in der Vorschau.

## 3.6.1-dual-target.122 – 2026-12-18

- Einzeln aufrufbare Vorschau der Weihnachtsfiguren auf beiden Matrixgrößen. Automatische Rückkehr zur Anzeige ohne Speichern der Konfiguration.

## 3.6.1-dual-target.121 – 2026-12-18

- Deutlichere Weihnachtswichtel-Silhouette mit Zipfelmütze, Bart und Stiefeln auf einem gezackten Stern. Der blaue Elefant läuft auf beiden Matrixgrößen über die Schneedecke und hebt auf 128×64 bei einem kurzen Halt den Rüssel.

## 3.6.1-dual-target.120 – 2026-12-18

- Blauer fliegender Elefant als weiterer Weihnachtsbesucher auf beiden Matrixgrößen. Er wippt mit den Ohren, auf 128×64 winkt er mit dem Rüssel.
- Airline-Lookup um WET (Nordic Sky) ergänzt.

## 3.6.1-dual-target.119 – 2026-12-18

- Weihnachtswichtel auf einem Stern mit verblassenden goldenen Funken und Weihnachtseule mit Anflug, Landung im Baum, Blinzeln und Abflug. Beide Matrixgrößen nutzen die vorhandenen freien Zeitfenster.

## 3.6.1-dual-target.118 – 2026-12-18

- Gelegentlicher Geschenkabwurf aus Santas Schlitten mit zwei abklingenden Hüpfern. Das Paket bleibt im Schnee, bis der Schneeräumer es aus dem Bild schiebt.

## 3.6.1-dual-target.117 – 2026-12-18

- Zufällige Flugrichtung je Weihnachtsbesucher, größeres galoppierendes Rentier und sporadischer Pinguin oder Schneemann in freien Zeitfenstern beider Matrixgrößen.
- Airline-Lookup um VCG (Catreus AOC) ergänzt.

## 3.6.1-dual-target.116 – 2026-12-18

- Optionales fliegendes Einhorn mit Galopp und verblassender Regenbogenspur in der Weihnachts-Ruheanzeige beider Matrixgrößen. Standardmäßig aus, auch in vorhandenen Profilen.
- Lookup-Tabellen um CJB, AVB, SVN, EDTY und FSF ergänzt.

## 3.6.1-dual-target.115 – 2026-12-16

- Standortmenü um 119 Großflughäfen innerhalb von 1.000 km Luftlinie ab Zons ergänzt, mit IATA-Code, Entfernung, Koordinaten und Platzhöhe. Lokale Vorlagen haben bei doppelten IATA-Codes Vorrang.

## 3.6.1-dual-target.114 – 2026-12-16

- Abschaltbare kleine graue Suchradiusanzeige rechts unten im Radar beider Matrixgrößen; initial aktiviert, berücksichtigt 125-Pixel-Breite, geteilte Ansicht und Callsign-Fußzeile
- Anzeige übernimmt den aktuellen Radius inklusive halber Kilometer; Notfallmarkierungen behalten Vorrang
- Konfiguration, Status, Sicherung und Einstellungsprofile enthalten die neue Matrixoption; vorhandene Profile erhalten beim Laden den Standardwert ohne Verlust anderer Werte
- Neue Airline-Codes AIA, ABY, EVE und AGI anhand aktueller Quellen in Lookup-Quelldaten und generierte Tabelle integriert

## 3.6.1-dual-target.113 – 2026-12-15

- Einstellungsprofile aus dem knappen NVS in zwei eigene Dateien des vorhandenen FFat-/LittleFS-Dateisystems verlagert; Profildaten und aktiver Dateizeiger benötigen keine NVS-Schreibvorgänge mehr
- Generationsnummer, Daten-/Header-Prüfsummen, Commit-Abschluss und Rücklesen nach erneutem Mount sichern vollständige Datensätze; ein gültiger älterer Stand bleibt als Rückfall erhalten
- Vorhandene NVS-Profile werden validiert und übernommen; nur nach geprüfter Dateispeicherung wird der alte Schlüssel `flightwall/setProfiles` entfernt, ohne andere Einstellungen oder Lookups anzutasten
- Bei fehlendem Dateispeicher oder fehlgeschlagener Migration bleiben gültige NVS-Profile verfügbar; kein automatisches Formatieren, beschädigte Dateistände werden nicht mit möglicherweise älteren NVS-Daten überschrieben
- Profil-CRUD und Konfigurationswiederherstellung verwenden denselben Dateispeicher; explizite Sicherungswiederherstellung kann beschädigte Profildateien ersetzen
- Speicherdiagnose zeigt Backend, Generation, Dateislot, Migration und genaue NVS-Aufräumfehler; Serverfehler bleiben in der Oberfläche sichtbar
- Lookup-Initialisierung prüft den Datenträger erneut vor einer Formatierung, damit ein inzwischen lesbares gemeinsames Dateisystem erhalten bleibt
- Fault-Injection-Regression für alle Teil-Schreibabbrüche, vollen NVS, maximale Profile, leere Liste, Neustartauswahl, CRC, Migrations-/Aufräumfehler, Konfigurationswiederherstellung und Lookup-Erhalt

## 3.6.1-dual-target.112 – 2026-12-15

- Profil-Schreibpfad erfasst originale ESP-IDF-NVS-Fehler für Öffnen, Lesen der bisherigen Größe, Schreiben und Commit statt nur einer zurückgegebenen Bytezahl
- HTTP-Fehler nennt Schritt, Fehlername/-nummer, bisherige und angeforderte Größe sowie NVS-Belegung; Profiloberfläche zeigt den Servertext sicher als Text an
- Authentifizierte `/api/settings-profiles` liefert `nvs_diagnostic` mit aktueller Belegung und letzter Schreibdiagnose einschließlich Vorher-/Nachher-Werten
- Diagnose bleibt im RAM bis zum nächsten NVS-Profil-Schreibversuch oder Neustart; keine zusätzlichen Diagnose-Schreibvorgänge, unveränderte NVS-Schlüssel und Datenformate
- Fehlerregression für NVS-Öffnen/Lesen/Schreiben/Commit, fehlende Statistik und Browseranzeige bei Neu/Umbenennen/Überschreiben/Löschen

## 3.6.1-dual-target.111 – 2026-12-15

- MILAN-Einsatzrufzeichen mit numerisch beginnender alphanumerischer Missionskennung (z. B. MILAN7M) gezielt der französischen Sécurité civile / FRU zugeordnet
- Vollständige Erkennung verhindert falschen MIL-Airline-Code und überlagert veraltete Betreiberangaben aus ADS-B- und Routendaten
- Special-Klasse Regierung statt pauschaler Military-Einstufung aus Datenbankflags; kurze Routen-Cache-Laufzeit für Einsatzflüge
- Offiziellen FRU-Betreibereintrag mit Quellenbeleg in Lookup-Quellen und generierte Tabelle aufgenommen
- Regression für beide Matrixgrößen und Headless einschließlich falscher Präfixähnlichkeiten, Betreiberanzeige und Unknown-Code-Erfassung

## 3.6.1-dual-target.110 – 2026-12-15

- Airport-Codes BNA (Nashville) und ESU (Essaouira-Mogador) einschließlich Koordinaten und Höhe in die Lookup-Quellen integriert
- Airline-Codes CXB (Comlux Aruba) und OCO (Ostend Air College) ergänzt; tatsächliche zivile Rufzeichen mit FAA-Daten abgeglichen
- Vor OTA erneut erfassten Airline-Code STE (Fly FAMG / Agulhas 360) anhand der FAA-Daten ergänzt
- MIL aus MILAN7M als unbestätigten Betreiberpräfix dokumentiert; kein falscher ziviler Lookup für den als Military erfassten DH8D
- Generierte C++-Tabellen und kompilierten Lookup-Regressionsprüfungen erweitert; bestehende Ergänzungen und Konfigurationsformate unverändert

## 3.6.1-dual-target.109 – 2026-12-15

- VANTA-Missionsrufzeichen wie VANTA02 als Luftwaffe erkannt; keine falsche Zuordnung zum zivilen Betreiber VAN
- GRIFN-Missionen wie GRIFN05/GRIFN29 als Military erkannt; zivile GRI-Zuordnung unterdrückt
- Taktische Codewörter mit klarer Grenze und numerisch beginnender alphanumerischer Missionskennung; zivile VAN-/GRI-/PAC-Rufzeichen bleiben verfügbar
- Bekannte militärische Missionen übernehmen auch aus zwischengespeicherten Routenantworten keinen irreführenden zivilen Airline-Code
- Gemeinsame Erkennung wirkt in Auswahl, Special-Typ, Airline-Anzeige und kurzer Routen-Cache-Laufzeit auf allen Varianten
- Neue beobachtete Codes LKO/IDR einschließlich Koordinaten und Höhe sowie DJT in Quellen und generierte Tabellen aufgenommen

## 3.6.1-dual-target.108 – 2026-12-14

- Bestätigungen der Konfigurationsseite als eigene HTML-Dialoge statt nativer Browser-`confirm()`-Fenster, die in Captive-WLAN-Anmeldefenstern unterdrückt werden können
- WLAN-/OTA-Neustart, Verwerfen, Standort-/Betriebsprofilaktionen und Wiederherstellung verwenden dieselbe explizite OK-/Abbruch-Bestätigung
- Fokusführung, Escape/Tab-Bedienung, sichere Textausgabe und Schutz gegen parallele Bestätigungen
- Setup-Browserregression mit vollständig gesperrtem nativem `confirm()`, tatsächlichen DOM-Klicks und erhaltenen Eingaben nach Abbruch

## 3.6.1-dual-target.107 – 2026-12-14

- Speichern bleibt auch ohne erkanntes Änderungsereignis möglich, insbesondere bei automatisch ausgefüllten WLAN-Daten im Einrichtungsmodus
- Änderungserkennung und Neustart-Rückfrage vergleichen WLAN-/OTA-Eingaben mit den vom Server gelieferten HTML-Vorgaben statt bereits automatisch ausgefüllten Werten
- Eingeschränkte History-API in WLAN-Anmeldefenstern verhindert die Formularinitialisierung und Speicherung nicht mehr
- Browserregression für Autofill vor und nach Initialisierung, fehlende Eingabeereignisse, Setup-Adresse und eingeschränkte History ergänzt
- Bestätigten Betreiber GAM (German Army, FAA) in die Lookup-Quelle und generierte Tabelle aufgenommen; bestehende externe Ergänzungen bleiben erhalten

## 3.6.1-dual-target.106 – 2026-12-14

- Ruheanzeige: native `input`-/`change`-Ereignisfolge korrigiert; die allgemeine Formularaktualisierung setzt eine neu gewählte Option nicht mehr auf den alten Wert zurück
- Betriebsprofile: eingegebener Profilname bleibt nach fehlgeschlagenem Speichern erhalten
- WLAN-/OTA-Zugangsdaten und Dienstadressformate werden vor jeder Konfigurationsübernahme validiert; ungültige Eingaben verursachen keine teilweise gespeicherten Einstellungen oder irreführenden Erfolgsbestätigungen mehr
- Erweiterte Dialogprüfung mit echter Browser-Tastaturbedienung, allen Ruhemodus-Wechseln, Desktop-/Handyansicht sowie lokalem Speichern und erneutem Laden über die echte C++-Einstellungs-/NVS-Ladelogik
- Speicherrundlauf für alle drei Builds im GitHub-Workflow ergänzt; kein geändertes NVS-/Lookup-Format
- Prüfbericht: [Konfigurationsdialoge](docs/config-dialog-audit-2026-12-14.md)

## 3.6.1-dual-target.105 – 2026-12-14

- Konfiguration in sieben Bereiche gegliedert, mit Desktop-Seitennavigation und mobiler Bereichsauswahl
- Übersicht mit Betriebsprofilen, durchgehend sichtbare Speicherleiste, Erkennung ungespeicherter Änderungen und Verwerfen mit Rückfrage
- Unveränderte Feldnamen und Sicherungsformate; Bereiche verschieben vorhandene Eingabefelder statt sie zu duplizieren
- Einheitliche Ruheanzeige über bestehende Optionen, geordnete Seitenliste mit Auf/Ab-Tasten, eingeklappte technische Optionen
- Validierungsfehler öffnen den betroffenen Bereich; Speichern zeigt Fehler bei erhaltenen Eingaben und benennt notwendige WLAN-/OTA-Neustarts vorab
- Verbindungstests inline mit isolierter Ergebnisanzeige; ADS-B-Test verwendet gespeicherte Quellen und speichert keine Formulareinstellungen mehr
- Alle drei Varianten mit realen Formularen, Desktop und emulierter 390-Pixel-Handyansicht geprüft; kein zusätzlicher Bildpuffer oder NVS-Schemawechsel

## 3.6.1-dual-target.104 – 2026-12-12

- Bis zu acht benannte Einstellungsprofile pro Controller: anlegen, laden, überschreiben, umbenennen und löschen
- Betriebswerte einschließlich aktuellem Standort; Netzwerk-/MQTT-Konfiguration, Zugangsdaten, Standortliste und Lookup-Ergänzungen bleiben getrennt
- Laden füllt das Formular, normales Speichern aktiviert ohne Neustart; strikte feld- und buildspezifische Validierung
- PSRAM-Datenhaltung, kompakte dauerhafte Speicherung, Konfigurationssicherung und Erhalt bei älteren Sicherungen ohne Profile
- Tests aller drei Varianten für HTTP-Anmeldung, Grenzen, Fehlerfälle, Wiederherstellung und gemeinsame Browserbedienung mit Standortprofilen
- RSW, WBG und MHG mit Namen, Koordinaten und Höhen aus dem vorhandenen Recherchewerkzeug ergänzt; Airporttabellen neu erzeugt und validiert
- Vor OTA zusätzlich MAF als MISTER AIR TRANSPORT ergänzt; FAA-Änderungsmitteilung N 7340.903 vom 5. März 2026 (SHIPMENT, Rumänien), Airline-Tabelle neu erzeugt und validiert

## 3.6.1-dual-target.103 – 2026-12-11

- Gemeinsamer threadsicherer IPv4-Resolver über lwIP-Netdb statt rohem Arduino-DNS-Aufruf
- Linker-Wrapper deckt HTTP, HTTPS und MQTT einschließlich interner Bibliotheksaufrufe ab; Hostheader, TLS-SNI und Zertifikatsprüfung erhalten
- NTP über threadsichere esp_sntp-Aufrufe, Stop vor jeder Einrichtung auch bei ausstehendem asynchronem Init
- Matrix-Startanzeige zeigt die geladene Blickrichtung in Grad; IP-Option und sechs Sekunden Anzeigedauer erhalten
- Parallele Resolver-/NTP-Tests und echte ELF-Prüfung aller Aufrufpfade; keine Frameworkdateien geändert
- TEB mit Koordinaten und Höhe sowie SYB, KRP, LSV, TIE, VVV und PXG anhand vorhandener Recherchewerkzeuge ergänzt; Tabellen neu erzeugt und validiert
- N1 mangels belastbarer Zuordnung offen gelassen

## 3.6.1-dual-target.102 – 2026-12-10

- Dauerhafte Absturzdiagnose für alle drei Varianten: Panic-Core, Exception-Register, begrenzter Backtrace und Firmware-/ELF-Kennung
- Allokationsfreier IRAM-Panic-Hook erfasst in RTC-NOINIT; nach dem Neustart atomar und mit Prüfsumme in eigenem NVS-Namensraum gespeichert
- Normale Neustarts, OTA und spätere Stromunterbrechungen erhalten den zuletzt gespeicherten Datensatz; unvollständige RTC-/Speichervorgänge werden erkannt
- Sekündliche letzte Stichprobe von RAM, PSRAM, Stackreserven und Anzeige-/Netzphase; Reset-only-Fallback ohne erfundene Register
- Zusammenfassung auf Statusseite und API, geschützter JSON-Download unter `/diagnostics/crash.json`
- Offline-Auswertung mit exaktem ELF und SHA-256-Prüfung; Actions-Artefakte enthalten nun zusätzlich `firmware.elf`
- Keine Partitionsänderung, kein absichtlicher Absturz-Test auf Geräten, Konfigurationen und Lookups unverändert

## 3.6.1-dual-target.101 – 2026-12-10

- Linke Callsign-Liste auf 128×64 mit zwei freien Pixelzeilen zwischen den sieben Pixel hohen Schriftzeichen
- Sieben Einträge pro Seite bei neun Pixel Zeilenabstand; Hervorhebung und Seitenwechsel angepasst
- 128×32-Liste und 128×64-Fußzeile unverändert

## 3.6.1-dual-target.100 – 2026-12-10

- Wählbare Callsign-Anordnung im 128×64-Vollbild-Ruheradar: bisherige Fußzeile als Standard oder bis zu acht Einträge links
- Linke Liste mit nach rechts versetztem, vertikal zentriertem Radarkreis, unverändertem Maßstab und gemeinsam hervorgehobenem Ziel
- Seitenwechsel, lange Callsigns, Notfallfarben, Bodenfilter, PSRAM-Fallback, 125 Spalten und Drehung berücksichtigt
- Auswahl ohne Neustart gespeichert; alte Sicherungen erhalten die Auswahl, geteilte Ansicht und Flugdatenseiten unverändert
- VAW anhand der FAA als FLY2SKY ergänzt; Lookup-Tabelle neu generiert und validiert

## 3.6.1-dual-target.99 – 2026-12-10

- 128×32-Radar-Ruheanzeige mit 49 Pixel breiter Callsign-Liste links und bis zu vier Einträgen
- Radar-Kreis in voller Höhe nach rechts versetzt; Maßstab, Spuren und Blickrichtung erhalten, Textbereich vom Radar getrennt
- Gemeinsame Ziel-/Callsign-Hervorhebung im Drei-Sekunden-Takt, identitätsstabile Rotation und Seitenwechsel; lange Callsigns mit Kürzungszeichen
- Callsign-Snapshots auch für 128×32 im vorhandenen PSRAM; Notfallfarben, Bodenfilter, 125 Spalten und Drehung berücksichtigt
- 128×64-Fußzeile, Flugzeugauswahl, Web-/Headless-Anzeige und gespeicherte Einstellungen unverändert

## 3.6.1-dual-target.98 – 2026-12-10

- Gemeinsamen Lookup-Bestand vom 9. Dezember (35 Airports, 47 Airlines) in die Quelldateien integriert
- 30 neue Airportnamen mit Koordinaten/Höhen und 36 neue Airlinenamen; vorhandene identische Einträge erhalten
- DUS-Rundungsabweichung geprüft: präziseren vorhandenen Breitengrad beibehalten
- Alle drei C++-Tabellen neu generiert; Regressionstest der echten Tabellen ohne aktive Ergänzungen
- Lookup-Upload, Vorrang externer Ergänzungen sowie Konfigurationen und Lookup-Dateien auf den Geräten unverändert

## 3.6.1-dual-target.97 – 2026-12-10

- PACK-Missionscallsigns mit Ziffernsuffix als German Airforce/GAF statt PAC (Polar Air Cargo) erkannt
- Gemeinsame Erkennung wirkt auf Airlineanzeige, militärische/Special-Klassifizierung und Routen-Cachebehandlung aller Varianten
- Zivile PAC-Flüge und längere andere Präfixe wie PACKET bleiben unverändert

## 3.6.1-dual-target.96 – 2026-12-09

- Ausrichtungswahl Automatisch / Normal / 180° für beide Matrixgrößen, mit invertierbarer Automatik
- LIS3DH-Erkennung auf dem STEMMA-Bus mit Identitätsprüfung, geglätteter Lageentscheidung und zwei Sekunden Stabilitätszeit
- Bewegung, flache/uneindeutige Lage und Sensorausfall erhalten die letzte gültige Ausrichtung; ohne Messung gilt die manuelle Rückfalleinstellung
- Bisherige Drehoption und alte Sicherungen kompatibel migriert; keine laufenden NVS-Schreibvorgänge oder zusätzlichen Bildpuffer
- Sensor- und Ausrichtungsdiagnose auf Statusseite und API; Headless ohne Ausrichtungsoptionen

## Dokumentation und CI nach .95 – 2026-12-08

- Getting Started und PlatformIO-Anleitung an alle drei Buildziele, 128×64-Verkabelung, Standortprofile, Radar-Ruheanzeige und MQTT-Klima angepasst
- 128×64-Actions-Artefakt und getrennte OTA-Ziele erklärt; bestehende VS-Code-OTA-Aufgabe ausdrücklich als 128×32 gekennzeichnet
- Workflow-Korrekturen vom 6. Dezember: Radar-Labeltest nach dem ersten Matrix-Build; GFX-Schrift anhand der gepinnten Bibliotheksversion statt eines festen Verzeichnisnamens finden
- Commits `4fa108c` und `314d411`; GitHub-Lauf [47666831616](https://github.com/leliep/flightwall-matrixportal/actions/runs/47666831616) baut alle drei Varianten erfolgreich
- Keine Änderung der Firmwareversion .95, kein OTA

## 3.6.1-dual-target.95 – 2026-12-06

- Schneeräumer wählt pro Einsatz zufällig die linke oder rechte Startseite über den ESP32-Zufallsgenerator
- Fahrzeug, Räumschild, Schneehaufen und abgeräumte Spalten werden passend zur Fahrtrichtung gespiegelt
- Richtung bleibt bei Unterbrechungen erhalten; Doppelblitze, Räumzeitpunkt und Konfiguration unverändert

## 3.6.1-dual-target.94 – 2026-12-06

- Für jeden neuen Fall einer Schneeflocke unabhängig gemischte horizontale Startposition und Drift
- Regelmäßige Landespalten durch lineare Startwerte beseitigt; sanfte Bewegung innerhalb eines Falls erhalten
- Bei vertikalem Umlauf wird eine etwaige Landung noch der bisherigen Spalte zugeordnet
- Kein zusätzlicher Speicher; Schneeaufbau, Räumer, Besucher und Konfiguration unverändert

## 3.6.1-dual-target.93 – 2026-12-06

- Schneeräumer für beide Matrixgrößen eigenständig gezeichnet: umrandete Kabine mit schräger Scheibe, erkennbare Räder und vorstehendes Räumschild
- Zwei große gelbe Dachleuchten mit synchronem Doppelblitz und vollständig dunklen Pausen
- Fahrstrecke an die Zeichnungsbreite angepasst; Schneeaufbau, Räumzeitpunkt und Einstellungen erhalten

## 3.6.1-dual-target.92 – 2026-12-06

- Fallender Schnee erhöht die Schneeschicht an der Landestelle, begrenzt auf 4/8 Pixel
- Schneeräumer mit Blinklicht räumt nach etwa drei Minuten aktiver Weihnachtsanzeige im eigenen Besucherzeitfenster
- Schneeaufbau und Räumer pausieren bei Unterbrechungen; Schneehöhe bleibt erhalten, kein Zusatzbildpuffer
- PIK mit Koordinaten sowie FJK, KOC und SSG ergänzt; Lookup-Tabellen neu erzeugt und validiert

## 3.6.1-dual-target.91 – 2026-12-05

- Weihnachtsmann und Schlitten für beide Matrixgrößen als eigene Seitenansichten neu gezeichnet
- Rote Zipfelmütze, weißer Bart, Gesicht, Geschenkesack und goldene geschwungene Kufen
- Rentier und Zügel erhalten; Besucherwechsel, Schnee und Konfiguration unverändert

## 3.6.1-dual-target.90 – 2026-12-05

- Neuen Flugsaurier-Entwurf mit kurzem Körper, zwei spitzen Flügeln, rückwärts gerichtetem Kopfkamm und geöffnetem Schnabel übernommen
- Für beide Matrixgrößen aufeinander abgestimmte Aufwärts-, Gleit- und Abwärtsstellungen; Kopf und Körper bleiben stabil
- Checkbox, Aktivierungszustand, Besucherwechsel und alle anderen Einstellungen unverändert
- Airlinecode BAH laut FAA ergänzt und Tabelle neu erzeugt/validiert

## 3.6.1-dual-target.89 – 2026-12-05

- Optionale Checkbox „Flugsaurier im Weihnachtsmotiv“, standardmäßig aus
- Eigene Zeichnungen für beide Matrixgrößen mit langem Schnabel, Kopfkamm und drei Flügelstellungen
- Bei aktiver Option Schlitten, Flugzeug und Flugsaurier im 15-Sekunden-Wechsel; sonst bisheriger Ablauf
- Dauerhaft gespeichert, Status-API und kompatible Wiederherstellung; Weihnachten wird nicht automatisch aktiviert
- Unveränderte Anzeigeprioritäten und weiterhin kein zusätzlicher Bildpuffer

## 3.6.1-dual-target.88 – 2026-12-05

- 128×64-Ruhe-Vollbildradar mit kleiner Callsign-Zeile am unteren Rand
- Sichtbare Ziele außerhalb des Anzeigeradius werden alle drei Sekunden zusammen mit ihrem Callsign hervorgehoben; passende Seitenausschnitte
- Notfallfarben/Blinken und Bodenfilter bleiben erhalten; keine Änderung der Flugzeug- oder Webauswahl
- Callsign-Snapshots im vorhandenen PSRAM-Speicher; 128×32 und Headless unverändert
- Airlinecode SGP laut FAA ergänzt und generierte Tabelle validiert

## 3.6.1-dual-target.87 – 2026-12-05

- Weihnachtsflugzeug als eigenständige Seitenansichten für beide Matrixgrößen neu gezeichnet
- 27×8 beziehungsweise 41×13 Pixel mit hohem Leitwerk, Fensterreihe, Cockpit, geformter Nase, schrägem Flügel und Triebwerk
- Rotes Positionslicht und weißer Blitz; Wechselrhythmus, Baum und Schnee unverändert
- Keine zusätzliche Konfiguration, Speicherreservierung oder Bildpuffer

## 3.6.1-dual-target.86 – 2026-12-05

- Weihnachtsmotiv abwechselnd mit Schlitten und kleinem Flugzeug alle 15 Sekunden
- Flugzeugsilhouette mit Flügeln, Leitwerk, Cockpit und blinkenden Positionslichtern; auf 128×64 doppelt skaliert
- Baum, kontinuierliche Schneebewegung und Anzeigeprioritäten bleiben erhalten; kein zusätzlicher Bildpuffer
- Flughafencodes PGF und BDL mit Koordinaten und Höhe ergänzt; Tabellen neu erzeugt und validiert

## 3.6.1-dual-target.85 – 2026-12-04

- Individuelle Fallgeschwindigkeiten, Startphasen und seitliche Drift für Schneeflocken
- Subpixelpositionen mit weichen vertikalen Helligkeitsübergängen statt gemeinsamer Pixelsprünge
- Schneebewegung unabhängig vom 30-Sekunden-Schlittenumlauf; weiterhin ohne Heap/Bildpuffer
- Baum, Lichter, Schlitten und bestehende Einstellungen unverändert

## 3.6.1-dual-target.84 – 2026-12-04

- Weihnachtsbaum bei beiden Matrixgrößen rechts am Goldenen Schnitt platziert
- Achse x=79 bei 128 und x=77 bei 125 nutzbaren Spalten; Größe und Höhe unverändert
- Aktivierungszustand und alle bestehenden Einstellungen bleiben erhalten

## 3.6.1-dual-target.83 – 2026-12-04

- Optionale Weihnachts-Ruheanzeige für 128×32 und 128×64, standardmäßig aus
- Baum mit funkelnden Lichtern, fallendem Schnee und gelegentlichem Schlitten
- Fester kleiner Animationszustand ohne Zusatzbildpuffer; 125-Pixel-Breite und Drehung unterstützt
- Vorrang vor anderen Ruheanzeigen; Fluganzeige, Nachtruhe und Systemanzeigen behalten Vorrang
- Checkbox, Status-API und kompatible Sicherung/Wiederherstellung; Headless ohne Option

## 3.6.1-dual-target.82 – 2026-12-04

- Getrennte Radar-Ruheanzeige für 128×32, unabhängig von der Radarseitenauswahl; standardmäßig aktiviert
- Gespeicherte Checkbox, Status und kompatible Sicherung/Wiederherstellung
- Ruhe-Radar aus mit deaktiviertem Wetter/Regen lässt nur Betriebs-Pixel; Nachtruhe bleibt dunkel
- 128×64-Leerlaufmodi, Flugauswahl und Webradar unverändert
- Airport BLE mit Koordinaten und Höhe ergänzt; Tabellen regeneriert und validiert

## 3.6.1-dual-target.81 – 2026-12-04

- Helligkeitsbedienung über UP/DOWN optional deaktivierbar, standardmäßig aktiv
- Beide Matrixvarianten, einschließlich gemeinsamer Tastengeste; Web und Automatik bleiben wirksam
- Dauerhafte Option mit Status-API und kompatibler Konfigurationssicherung
- Neue beobachtete Airport-/Airlinecodes recherchiert, Koordinaten ergänzt und Tabellen regeneriert

## 3.6.1-dual-target.80 – 2026-12-01

- Option „Bodenverkehr im Radar ausblenden“ für Matrix- und Webradar aller
  Varianten, standardmäßig aus; Bodenziele einschließlich Spuren ausgeblendet
- Filter vor Radarplatzvergabe sowie bei Ausgabe/Anklicken; Flugauswahl,
  Notfallseite und Journale unverändert, Spurhistorie bei Filterwechsel erneuert
- Gespeicherte Checkbox, Status-/Display-API und kompatible Wiederherstellung
- Airlinecodes HUF (Hungarian Airforce) und FBL (Fly Erbil) recherchiert und ergänzt

## 3.6.1-dual-target.79 – 2026-12-01

- Optionale gespeicherte 180°-Drehung für beide Matrixgrößen, standardmäßig aus
- Zentrale Ausgabe dreht alle Bildinhalte ohne Zusatzpuffer und stellt danach
  den logischen Zeichenpuffer wieder her; Webdisplay bleibt unverändert
- 125-Pixel-Ausgabe dreht nur den nutzbaren Bereich, derselbe physische
  Defektrand bleibt schwarz; keine abgeschnittenen Inhalte
- Konfiguration, Status und Sicherung/Wiederherstellung um Drehoption ergänzt;
  alte Sicherungen erhalten die bestehende Auswahl, Headless unverändert

## 3.6.1-dual-target.78 – 2026-11-30

- 128×64-Vollbild-Kompaktseiten mit festem Höhenfeld und grünen/orangefarbenen
  Steig-/Sinkdreiecken, auch auf der Kompaktseite mit Flughafennamen
- Eigene Textbreiten und Laufzeiten verhindern Überdeckung durch lange
  Entfernungs-/Routentexte, auch bei 125 nutzbaren Spalten
- Kein Dreieck bei Horizontalflug, unbekanntem Zustand oder am Boden;
  128×32, geteilte Ansicht und Headless unverändert
- Flughafen TPS (Trapani-Birgi) mit Koordinaten ergänzt und Tabellen regeneriert

## 3.6.1-dual-target.77 – 2026-11-30

- Vier feste Statistik-/Journaltabellen (58 KiB) einmalig ausschließlich in PSRAM
  reserviert; Einträge vollständig konstruiert, Tagesreset verwendet Tabellen weiter
- Geprüfter Start mit vollständiger Freigabe bei Teilfehlern; keine interne
  Ersatzreservierung, Erfassung dann sicher deaktiviert und Diagnose sichtbar
- Tabellenbelegung und Reservierungsfehler in Statusseite und Status-API
- Flughafencodes BQH, TUS, VNY, VRA mit Koordinaten und Betreiber LXJ ergänzt;
  Namen-/Koordinatentabellen regeneriert und validiert

## 3.6.1-dual-target.76 – 2026-11-29

- Checkbox und Hilfetext für Matrix-Regen nutzen die volle Formularbreite;
  kein wortweiser Umbruch in einer einzelnen Rasterspalte
- Gilt für beide Matrixvarianten und alle Bildschirmbreiten; Einstellungen
  und Animationsverhalten bleiben unverändert

## 3.6.1-dual-target.75 – 2026-11-29

- Optionaler, standardmäßig deaktivierter grüner Matrix-Regen als vollflächige
  Ruheanzeige auf 128×32 und 128×64, auch mit 125 nutzbaren Spalten
- Fluganzeige, Nachtruhe, Display-Aus und Systemanzeigen behalten Vorrang;
  Wetter-/Radarwahl bleibt erhalten, Headless unverändert
- Dauerhafte Checkbox, Status-API und kompatible Sicherung/Wiederherstellung;
  fester Animationszustand ohne zusätzlichen Bildpuffer
- Airlinecode HKC laut FAA ergänzt, C++-Tabelle neu erzeugt und validiert

## 3.6.1-dual-target.74 – 2026-11-28

- 128×64-Ruheanzeige im automatischen Modus: Wetter aktiv zeigt Wetter oben
  und Radar unten, Wetter abgewählt zeigt das unskalierte Vollbildradar
- Explizite Radar-Aus-/Vollbildwahl, MQTT-Empfang, Flugzeugseiten, gespeicherte
  Konfigurationen sowie 128×32 und Headless bleiben unverändert

## 3.6.1-dual-target.73 – 2026-11-28

- MQTT-Außenklima ergänzt fehlende Temperatur-, Feuchte-, Druck- und Taupunktwerte;
  Wetteranzeige auch ohne BME280, lokale Messwerte haben Vorrang
- Außen-/gemischte Temperatur/Feuchte führen ausschließlich zu Schimmelrisiko N/A;
  bestehende Risikotimer werden gelöscht, keine kritische Oberflächentemperatur
- Eigene Höhe für die MQTT-Wetterstation (40 m), getrennte Druckkorrektur,
  Quellen-/Altersdiagnose und 15-Minuten-Gültigkeit je MQTT-Messwert
- Vier zusätzliche konfigurierbare Topics einschließlich Sicherung/Wiederherstellung
  und MQTT-Hintergrundtest mit acht Abonnements; negative Temperaturen unterstützt
- Airlinecodes JAF und PNC anhand der FAA-Daten ergänzt, Tabelle regeneriert

## 3.6.1-dual-target.72 – 2026-11-28

- 128×64-Vollbildradar mit kleinem zentriertem Radiuskreis und unverändertem
  Maßstab; zusätzliche Flugzeuge und Spuren ober- und unterhalb sichtbar
- Gleiche unskalierte Projektion für Kreis, Umlauf, Punkte und Spuren, sowohl
  auf der wechselnden Radarseite als auch im Vollbild-Leerlauf
- Erweiterte Erfassung ohne neue Spurpuffer; bisherige Ziele werden bevorzugt,
  Webradar und geteilte Ansicht behalten den alten Ausschnitt
- Airportcodes EBSG und EBZW mit Namen/Koordinaten ergänzt, Tabellen regeneriert

## 3.6.1-dual-target.71 – 2026-11-28

- Blickrichtungspfeil auf der 128×64-Vollbild-Flugdatenseite wiederhergestellt
- Fester Pfeilbereich rechts unten; Richtungstext und Scroll-Dauer berücksichtigen
  den schmaleren Textbereich bei 128 und 125 Pixeln
- Bisherige Richtungs-/Oben-Symbole, geteilte Ansicht und 128×32 unverändert

## 3.6.1-dual-target.70 – 2026-11-27

- 128×64 mit großzügigen Vollbildseiten und automatischer Radarseite nach
  jeder Informationsseite; geteilte Ansicht mit dauerhaftem Radar bleibt wählbar
- Große Flugnummern, getrennte Textbereiche und vollständiger Vor-/Rücklauf
  samt angepasster Dauer; Freitextgeschwindigkeit und 125-Pixel-Option bleiben wirksam
- Eigene große Notfallseite; Leerlaufoptionen und Anzeigeprioritäten erhalten
- Matrixlayout in NVS, Formular, Sicherung/Wiederherstellung und Status;
  ältere Sicherungen erhalten die Auswahl, 128×32 und Headless unverändert
- Neuer Airport LDY (Derry) mit OurAirports-Koordinaten und regenerierten Tabellen

## 3.6.1-dual-target.69 – 2026-11-27

- WLAN-Suche koordiniert Stations-Verbindungsversuche im AP+STA-Setupmodus;
  Setup-Netz, gespeicherte Zugangsdaten und bestehende Verbindungen bleiben erhalten
- Asynchrone Suche mit begrenzten Startwiederholungen und browserunabhängiger
  Freigabe der Wiederverbindung spätestens nach 15 Sekunden
- SDK-Startfehler und SCAN_DONE-Status mit Phase, Laufzeit und Versuchen in
  Formular, Status-API, Statusseite und serieller Diagnose

## 3.6.1-dual-target.68 – 2026-11-27

- Statusseite und Status-API zeigen echten Funkmodus, AP-Aktivität, tatsächliche
  AP-SSID, AP-MAC und AP-IP unabhängig vom internen Einrichtungskennzeichen
- Beenden des Einrichtungsnetzes deaktiviert nur die AP-Schnittstelle, statt
  ihre Konfiguration zu leeren und ein Standardnetz ESP_xxxxxx zurückzulassen
- Station, gespeicherte WLAN-Daten und sonstige Konfiguration bleiben erhalten


## 3.6.1-dual-target.67 – 2026-11-25

- 128×64-Leerlaufradar konfigurierbar: aus/nur Betriebspunkt, untere Hälfte
  (Standard) oder volle Höhe, wenn kein anzeigbares Flugzeug im Anzeigeradius ist
- Volle Höhe mit einheitlicher Projektion für Ring, Umlauf, Ziele und Spuren;
  Rückkehr zum normalen Informations-/Radarlayout bei angezeigtem Flugzeug
- Aus und volle Höhe ersetzen die Wetter-Leerlaufanzeige; Nachtabschaltung,
  Display-Aus und Start-/Status-/OTA-Anzeigen behalten Vorrang
- NVS, Konfigurationsformular, Sicherung/Wiederherstellung und Status;
  alte Sicherungen erhalten die Auswahl, 128×32 und Headless unverändert


## 3.6.1-dual-target.66 – 2026-11-25

- Betriebs-Pixel nur bei ansonsten leerem sichtbarem Matrixbild; Radar, Wetter
  und andere Inhalte unterdrücken auch den bisherigen roten Radar-Fehlerpunkt
- Position aus physischer Panelhöhe: (0,31) bei 128×32, (0,63) bei 128×64
- Keine Betriebsanzeige bei Nachtruhe oder abgeschalteter Anzeige; Headless
  und NeoPixel unverändert, keine Änderungen an gespeicherten Einstellungen


## 3.6.1-dual-target.65 – 2026-11-25

- Rot und Blau ausschließlich im 128×64-Build getauscht: R1/B1 und R2/B2
  an das bestätigte ICN2037BP-Panel angepasst; Grün bleibt unverändert
- 128×32-Pinbelegung, Headless und Webfarben unverändert; keine Änderungen
  an gespeicherten Einstellungen oder Lookup-Ergänzungen


## 3.6.1-dual-target.64 – 2026-11-25

- Eigenes MatrixPortal-Buildziel für 128×64, 1/32-Scan, ABCDE mit E auf GPIO 21
  und eindeutiger Hardwarekennung matrixportal_s3_128x64
- Informationsseiten oben und dauerhaftes Radar unten, einschließlich Spuren
  und Umlauf; logische Radar-/Web-Koordinaten bleiben unverändert
- Unabhängige Radarhelligkeit bei Seitenübergängen; Nachtabschaltung, OTA,
  Start- und Statusanzeigen behalten Vorrang; keine Änderung gespeicherter Werte
- Displaytest und 125-Pixel-Maskierung über volle physische Panelhöhe;
  Höhen-/Scan-Diagnose im Status und zusätzlicher CI-Build


## 3.6.1-dual-target.63 – 2026-11-24

- Kennzeichen-Callsigns UP-P mit vier Ziffern, auch ohne Bindestrich wie
  UPP1088, erzeugen keinen falschen Airline-Code UPP mehr
- Explizite Kennzeichen mit Bindestrich ebenfalls von Airline-Ableitung getrennt;
  keine pauschale Zuordnung eines Kennzeichenpräfixes zu einem Betreiber
- Routenvergleich bei erkannten Kennzeichen exakt, einschließlich führender
  Nullen; DLH072/DLH72 und alphanumerische Airline-Callsigns unverändert
- Gemeinsame Erkennung und Regressionstests für Matrix und Headless;
  Konfigurationen und Lookup-Ergänzungen unverändert


## 3.6.1-dual-target.62 – 2026-11-22

- Zahlenfelder ohne führende Leerzeichen: Blickrichtung 0–9° und Standort-/
  Helligkeitswerte unter 10 blockieren das gemeinsame Speichern nicht mehr
- Profil-Zahlenfelder mit Pflichtprüfung und sichtbarer, zweisprachiger Meldung;
  Korrekturen löschen alte Fehlerzustände, Anzeigeradius und Maximalhöhe wieder speicherbar
- Profilblock beim Laden ohne Float-Rundung der gespeicherten Koordinaten;
  keine Änderung gespeicherter Einstellungen, Standortprofile oder Lookup-Ergänzungen


## 3.6.1-dual-target.61 – 2026-11-22

- Bis zu 16 Standortprofile für beide Varianten: Bezeichnung, Koordinaten,
  Höhe in Metern und Blickrichtung, mit Pulldown, Anlegen, Bearbeiten und Löschen
- Flughafen-Vorlagen aus eingebauten und hochgeladenen Lookup-Daten im Umkreis
  von 150 km; Auswahl legt ein eigenes Profil an, bestehende Profile bleiben erhalten
- PSRAM-Datenhaltung, begrenzter NVS-Profilblock, vollständige Sicherung und
  Wiederherstellung sowie Migration des bisherigen Standorts ohne Werteänderung
- Alte Sicherungen erhalten andere Profile; ungültige Profildaten werden vor
  Schreibzugriffen abgewiesen, Standortwechsel löscht manuelle Auswahl und Radarspuren
- CEF und CNV nach Code-Prüfung anhand der FAA-Betreiberliste ergänzt


## 3.6.1-dual-target.60 – 2026-11-21

- Vor OTA zusätzlich LBC (Lübeck) mit Koordinaten aus OurAirports aufgenommen

- Anklickbares Webradar auf Matrix- und Headless-Controller, unabhängig von Matrixseiten
- Temporäre Auswahl per stabiler Flugzeugkennung für 60 Sekunden, erneute Auswahl
  erneuert die Frist; sichtbare Markierung, Restzeit und Rückkehr zur Automatik
- Fehlende Ziele beenden die Auswahl, Transpondernotfälle behalten Vorrang;
  ungültige oder veraltete Radar-Klicks werden abgewiesen, keine NVS-Änderung
- Getrennter PSRAM-Schnappschuss für Webradar-Spuren bei gleichzeitigem Matrixbetrieb
- ACC, MIG und PTY mit Koordinaten aus OurAirports nach Code-Prüfung ergänzt


## 3.6.1-dual-target.59 – 2026-11-20

- Vor OTA am 21.11.2026 AMD, ARW, LIR und SPM mit Koordinaten (OurAirports)
  sowie FLD, HRN und QAF (FAA) ergänzt; bestehende Lookup-Ergänzungen unverändert

- Webdisplay beider Varianten auf Tablet und Desktop durch kleinere vertikale
  Abstände ungefähr 10 % kompakter; Schriftgrößen und Radar-Proportionen erhalten
- Schmale Smartphone-Ansicht weiterhin untereinander angeordnet und scrollbar;
  keine neue Konfiguration und keine Änderung an Matrixdarstellung oder Lookups


## 3.6.1-dual-target.58 – 2026-11-19

- Vor OTA am 20.11.2026 zusätzlich SXB (Straßburg) mit Koordinaten aus OurAirports
  ergänzt; bestehende Konfigurationen und Lookup-Ergänzungen bleiben erhalten

- Separate Umlaufdauer für Punkt und Strich: 0,8–4,0 Sekunden in 0,1-Sekunden-Schritten,
  Standard unverändert 0,8 Sekunden; gemeinsame Konfiguration für Matrix und Headless
- Langsame Umläufe bleiben vollständig, auch bei kürzerem Startintervall; effektiver
  Startabstand mindestens die Umlaufdauer, Intervall 0 schaltet weiterhin aus
- Mehr Winkelpositionen für langsame Umläufe bei gleicher Bildfrequenz; Start/Ende
  bei 12 Uhr, 125-/128-Pixel-Layout und Ebenenprioritäten erhalten
- NVS, Sicherung/Wiederherstellung und Status-/Display-API mit radar_sweep_duration_ms;
  alte Sicherungen ohne Dauerfeld erhalten den vorhandenen Wert
- Codes aller drei Controller geprüft und bestehende Konfigurationen/Lookups gesichert;
  keine neuen Codes außerhalb des bereits gesicherten Grundbestands; JAK bleibt offen

## 3.6.1-dual-target.57 – 2026-11-19

- Gemeinsame Radar-Konfiguration: umlaufender Punkt oder ein Pixel breiter grüner
  Strich vom Zentrum bis zum Radiuskreis, Punkt bleibt Voreinstellung
- Matrix mit 128/125 Pixeln und Headless-Webradar; Strahl unter Spuren und Zielen,
  0,8 Sekunden pro Umlauf, Start/Ende bei 12 Uhr; Intervall 0–10 Sekunden für beide Varianten
- Stil in NVS, Konfigurationssicherung/-wiederherstellung und Status-/Display-API;
  alte Sicherungen ohne Stilfeld erhalten die vorhandene Einstellung
- Webanimation lokal mit schneller Darstellung nur während des Umlaufs; keine
  weiteren Controllerabfragen oder zusätzlichen Bild-/Spurpuffer
- Codes aller drei Controller geprüft, Konfigurationen/Lookups gesichert; KLR mit
  Koordinaten (OurAirports), NJU und KRH (FAA) ergänzt; JAK bleibt offen

## 3.6.1-dual-target.56 – 2026-11-19

- adsb.im über HTTP und mit eigener FlightWall-Clientkennung inklusive Projektkontakt;
  vorhandene HTTPS-Konfigurationen bleiben gespeichert und werden nur beim Abruf angepasst
- Nicht blockierende Sammlung von bis zu acht Callsigns über mindestens 30 Sekunden,
  mindestens 30 Sekunden POST-Abstand; aktuelle Positionen, eindeutige Antwortzuordnung,
  keine Cacheeinträge für ausstehende Anfragen und Ablauf nicht abgeholter Ergebnisse
- Manueller Routentest verwendet dieselbe Begrenzung; ADS-B, Radar und Web laufen
  während des Wartens weiter; neu ausgewählte Flugzeuge behalten keine fremde Route
- Originale HTTP-Fehlerantworten von Hauptdienst und ADSBDB auf der Testseite,
  begrenzt auf 8192 Bytes im PSRAM, HTML-maskiert mit Kürzungs-/Speicherfehlerhinweis
- Vorab Codes aller drei Geräte geprüft und Konfigurationen/Lookups gesichert;
  KEL/BXO/EIME/BZZ/NHD mit Koordinaten ([OurAirports](https://ourairports.com/data/)) und
  CMS/HKH/JNL/GNJ/IRL ([FAA](https://www.faa.gov/air_traffic/publications/atpubs/cnt_html/chap3_section_3.html))
  im Grundbestand ergänzt; JAK bleibt offen
- Vor OTA zusätzlich URE mit Koordinaten (OurAirports), BRX und BOM (FAA) ergänzt;
  bestehende Lookup-Ergänzungen bleiben unverändert
- Direkte HTTP-Vergleichsabfrage mit der neuen Kennung von adsb.im mit 200 akzeptiert;
  keine Installation auf Controllern in diesem Arbeitsschritt

## 3.6.1-dual-target.55 – 2026-11-18

- Matrixoption „IP-Adresse beim Start anzeigen“, standardmäßig eingeschaltet
- Ausgeschaltet bleibt die IP-Zeile leer; Version, Standort, Zeitablauf und
  Unterbrechungsregeln bleiben erhalten; Headless ohne neue Einstellung
- Einstellung in NVS, Konfigurationssicherung und Wiederherstellung enthalten

## 3.6.1-dual-target.54 – 2026-11-18

- Matrix-Startanzeige mit Version, Standort und IP; sechs Sekunden ab WLAN-Verbindung,
  lange Texte scrollen, 125/128 Pixel, keine blockierende Wartezeit
- Einmal pro Boot; Notfall/Einrichtungsnetz beendet die Anzeige, Nachtruhe und
  Display-Aus bleiben wirksam; Headless ohne Startseite
- Vorab Konfigurationen/Lookups aller drei Geräte gesichert; CAY, KRS und NSY
  mit Koordinaten sowie ABD ergänzt; JAK weiterhin offen

Weitere Änderungen seit .53:

- Headless-Hardware mit Fotos des offenen und geschlossenen Gehäuses dokumentiert

- README mit fünf aktuellen Screenshots ergänzt; Bedienung, 125-Pixel-Option,
  gemeinsame Lookup-Dateien, Taskaufteilung und TLS-Diagnose aktualisiert

- Layout-Hosttest: std::isfinite explizit importiert für Linux/GCC und macOS/Clang
- Aircraft-Header bindet cstdint für uint32_t explizit ein, unabhängig von Include-Reihenfolge
- Vorab Codes aller drei Controller geprüft; TGZ (Georgian Airways) laut
  [FAA-Verzeichnis](https://www.faa.gov/air_traffic/publications/atpubs/cnt_html/chap3_section_1.html) ergänzt

## 3.6.1-dual-target.53 – 2026-11-16

- Optionale Matrixdarstellung mit 125 statt 128 nutzbaren Pixeln; physische
  Panelansteuerung unverändert, drei rechte Spalten vor jeder Ausgabe schwarz
- Rechtsbündige Inhalte, Scrollwege/-dauer, Radar einschließlich Spuren,
  Wetterzentrierung, Pfeile und Displaytest berücksichtigen die logische Breite
- Einstellung standardmäßig aus; NVS, Sicherung/Wiederherstellung und Status-API;
  Matrix-only, Headless und Webdisplay behalten native Abmessungen
- Vorab Codes aller drei Geräte geprüft, Konfigurationen/Lookups gesichert;
  JET (Svenskt Industriflyg) und HEY (Zondajet.com) laut
  [FAA-Verzeichnis](https://www.faa.gov/air_traffic/publications/atpubs/cnt_html/chap3_section_3.html) ergänzt

## 3.6.1-dual-target.52 – 2026-11-15

- Standortbezeichnung in Browser-Titel und Überschrift von Status und Konfiguration
- Routentest beim Seitenaufruf mit aktuellem Callsign vorbelegt; ohne verfügbares
  Callsign weiterhin DLH123, keine automatische Überschreibung eigener Eingaben
- Beide Varianten; keine Änderung an gespeicherten Einstellungen oder Lookups

## 3.6.1-dual-target.51 – 2026-11-15

- MQTT unabhängig von ADS-B/Routen in eigenem Task; Netz-/Webdatensperre bei
  MQTT-I/O freigegeben, Konfigurationswechsel über versionierte Übergabe
- Eindeutige Client-ID aus allen sechs MAC-Bytes statt des Herstellerpräfixes;
  separate Test-ID, 5 s MQTT-Antwortfrist, 45 s Keepalive und kooperatives Warten
- Hintergrundtest mit nicht gespeicherten Formwerten: DNS/TCP/CONNACK, echte
  SUBACK-Auswertung und gültige/ungültige Wetterdaten je Topic; auch bei
  deaktiviertem MQTT, ohne Test-Publish und ohne Zugangsdaten in Ergebnissen
- Status/API/Seriell: verständliche MQTT-Fehler, Phasenlaufzeiten, Client-ID,
  Topic-Bestätigungen, Datenzähler und MQTT-Stackreserve; Frische nur bei gültigen Werten
- MQTT-Test-/Clientzustand im PSRAM; zusätzlicher MQTT-Task mit 8 KiB internem Stack
- Vorab Codes aller drei Controller leer, Konfigurationen und Lookups gesichert;
  Broker-Anmeldung und vier Wetter-Abonnements vom Mac erfolgreich geprüft
- Ursache des bisherigen -4 auf .105 nicht eindeutig bewiesen; Integration
  am ESP32 muss nach einem späteren OTA überprüft werden

## 3.6.1-dual-target.50 – 2026-11-15

- Vor OTA PVD (PAD Aviation Service GmbH, FAA-Verzeichnis) ergänzt

- Eigener Web-Task auf Core 0 für beide Varianten; ausgehende ADS-B-/Routen-
  Verbindungen, Antwortlesen und HTTP-Abschluss geben die Anwendungsdatensperre
  frei, sodass Status, Konfiguration und Webdisplay weiter bedient werden können
- Gemeinsame Konfiguration, Cache, Lookup-Daten, Journal und Diagnosen bleiben
  serialisiert; geänderte Einstellungen oder Cacheaktionen machen laufende
  Ergebnisse ungültig, bevor diese übernommen oder gespeichert werden
- Manuelle ADS-B-/Routentests als einzelner begrenzter Hintergrundauftrag mit
  automatisch aktualisierter Ergebnisseite; keine parallelen TLS-Routenclients,
  verworfene Antworten aus .49 bleiben sichtbar
- Web-Task erhält eigenen 12-KiB-Stack; Web-Stackreserve und Hintergrundstatus in
  HTML/Status-API, PSRAM-Allokatorstatistik für parallele Puffer abgesichert
- OTA-/manuelle Neustarttermine werden vom Web-Task bedient; kein Warten auf
  eine externe Abfrage, keine Änderung an Einstellungen oder Lookup-Formaten
- Tests mit tatsächlichen Abfragepfaden und blockiertem HTTP-/JSON-Stream,
  paralleler Webbedienung, Abbruch veralteter Ergebnisse, Auftragspolling,
  PSRAM-Parallelzugriff sowie Stackprüfung für beide Zielvarianten
- Vorab Status-API-Codes auf .105/.189/.196 leer, Konfigurationen und Lookups
  geschützt gesichert; keine neuen Codes und kein OTA

## 3.6.1-dual-target.49 – 2026-11-15

- Status-JSON in einzelnen PSRAM-Anhängeschritten statt einer langen
  Verkettung; Stackframe der Status-API auf beiden Zielplattformen von
  10.272 auf 528 Bytes reduziert, ohne Vergrößerung des Netzwerk-Task-Stacks
- Manueller Routendienst-Test zeigt Hauptdienst und ADSBDB getrennt mit
  HTTP-Status, zurückgegebenem Callsign, gelieferter Route, Ergebnis und Fehler
- Dekodierte JSON-Antwort vor einer Ablehnung erfasst, auf 8192 Bytes je
  Anbieter begrenzt im PSRAM; HTML-sichere Ausgabe mit Kürzungs-/Fehlerhinweis,
  Freigabe nach der Testseite und keine Übernahme in gültige Routen oder Caches
- Verwendete Prüfposition des manuellen Tests (Controllerstandort) sichtbar
- Zielcompiler-Stackprüfung sowie Tests für verworfene Antworten, Callsign-
  und Positionsfehler, führende Nullen, PSRAM-Ausfall und HTML-Escaping
- Vorab Konfigurationen und Lookups aller drei Controller gesichert;
  Status-API auf .105 erfolgreich, auf .189/.196 Verbindungsreset,
  separate Code-Listen auf allen drei Geräten leer

## 3.6.1-dual-target.48 – 2026-11-15

- Vor OTA zusätzlich LED (Pulkovo) samt OurAirports-Koordinaten ergänzt

- Große temporäre Status-/Konfigurations-/API-Puffer und JSON-Dokumente für
  ADS-B, Routen und Konfiguration ausschließlich in PSRAM; kein interner Fallback
- Status-Refresh versendet einen Bereich des vorhandenen PSRAM-Puffers statt
  einer zweiten vollständigen Kopie; fehlgeschlagene Puffer liefern HTTP 503
- Messpunkt after_cleanup nach HTTP-/TLS-/JSON-Destruktoren auf allen Rückwegen,
  auch Fehlern und rejected; Anzeige im Status und Erhalt beim letzten Fehler
- API zeigt aktuelle/spitzenmäßige temporäre PSRAM-Belegung und Fehlerzahl
- Vorab IND, XCR und DSA samt OurAirports-Koordinaten ergänzt; DSA als historischer
  Routencode des in der Quelle geschlossenen Doncaster Sheffield erhalten
- Auf .196 unter .47 unvollständige Statusantwort mit Nullbytes am Ende erfasst;
  neue Puffer zusätzlich mit großen HTML-Antworten und Speicherfehlern geprüft

## 3.6.1-dual-target.47 – 2026-11-14

- Bei unverändert ausgewähltem Flug werden neben unavailable auch rejected
  Routen nach frühestens 60 Sekunden erneut mit aktuellen ADS-B-Daten geprüft
  und bei weiter abgelehntem Cacheeintrag erneut beim Dienst abgefragt
- Bestehende Plausibilitätsprüfung, Cache-Gültigkeiten, Konfiguration und Lookups
  unverändert; gemeinsame Korrektur für Matrix und Headless
- Code-Listen aller drei Controller vorab leer

## 3.6.1-dual-target.46 – 2026-11-14

- Optionale Standortbezeichnung mit maximal 48 Unicode-Zeichen bei den
  Koordinaten; dezente Anzeige auf /config, /status und /display für beide Varianten
- UTF-8-/Längenprüfung, sichere HTML-/JSON-Ausgabe und persistente Speicherung;
  Konfigurationssicherungen enthalten site_name, alte Sicherungen bleiben kompatibel
- Leeres Feld blendet die Bezeichnung aus; physische Matrixanzeige unverändert
- Vorab Code-Listen aller drei Controller geprüft; RAN (Rano Air) und
  FLC (FAA Flight Inspection Services, gekürzter Behördenname) laut FAA ergänzt;
  Airline-Tabelle generiert und validiert

## 3.6.1-dual-target.45 – 2026-11-14

- WLAN wird bei anhaltenden Transportfehlern trotz verbundenem Status gezielt
  neu verbunden: mindestens fünf vollständig fehlgeschlagene ADS-B-Zyklen
  über mindestens 90 Sekunden, höchstens einmal je fünf Minuten
- Jede ADS-B-HTTP-Antwort oder funktionierende MQTT-Verbindung unterbricht die
  Fehlerfolge; HTTP-Status-/JSON-/Speicherfehler lösen allein keine Erholung aus
- Wiederherstellung nur außerhalb OTA und ausstehender Neustarts/Cache-Schreibphase;
  Netzwerkdienste werden regulär neu gestartet, Konfiguration und Lookups bleiben erhalten
- Status-API und serielle Diagnose zeigen Fehlerzyklen und Wiederherstellungen
- Code-Listen beider ursprünglichen Controller vorab leer; .196 nicht erreichbar

## 3.6.1-dual-target.44 – 2026-11-14

- Vor OTA ATQ, ROZ, EDFB und EDFE samt OurAirports-Koordinaten sowie
  MLM (COMLUX (MALTA) LTD) laut FAA ergänzt; Tabellen regeneriert und validiert

- Serielle formatierte Meldungen enden einheitlich mit CRLF statt nur LF;
  dadurch beginnt jede neue Zeile auch in einfachen Terminals am linken Rand
- Gemeinsame Korrektur für Matrix und Headless; bestehende println-Ausgaben
  verwenden bereits CRLF

## 3.6.1-dual-target.43 – 2026-11-12

- Lokales Recherchewerkzeug liest unbekannte Codes und vorhandene Ergänzungen
  beider Controller, erhält bestehende Werte und recherchiert fehlende Angaben
  über lokale Tabellen, OurAirports und die FAA-Designatortabelle
- Gemeinsames Uploadpaket nur bei vollständig geprüften, konfliktfreien Daten;
  JSON-/Markdown-Bericht dokumentiert Quellen, Prüfsummen, Anpassungen und Konflikte
- Verdeckte Passworteingabe, ausschließlich GET, keine Weiterleitung von
  Controller-Zugangsdaten; kein automatischer Upload oder Neustart
- FlightAware-Links in Tagesjournal und Special-Chronik erhalten gut lesbares
  Türkis auch für besuchte Links, Unterstreichung und sichtbaren Tastaturfokus
- Vorab XIY und ELG auf beiden Controllern geprüft; Xi'an Xianyang samt
  OurAirports-Koordinaten und ELANGENI GMBH laut FAA in Quelltabellen ergänzt
- Vor OTA zusätzlich EDLD samt OurAirports-Koordinaten und ATA laut aktueller
  FAA-Tabelle ergänzt; gemeinsame Lookup-Datei entsprechend vervollständigt
- Vor USB-Erstinstallation zusätzlich MTL (RAF-AVIA) und VAL (Voyageur Airways)
  aus den erneut geprüften Code-Listen laut FAA ergänzt
- Vor erneutem LED-Test EDFZ (Mainz-Finthen) samt OurAirports-Koordinaten
  und FXT (FlexFlight) laut FAA aus beiden Code-Listen ergänzt
- Vor erneutem Teststart zusätzlich ANG (Air Niugini) laut FAA aus der
  Code-Prüfung übernommen
- Vor GPIO-Pegeltest zusätzlich TKU (Turku) samt OurAirports-Koordinaten
  aus den erneut geprüften Code-Listen ergänzt
- Vor Wiederherstellung am 2026-11-13 INV samt OurAirports-Koordinaten sowie
  ARM, DGJ, IFA, JCO und LEA laut FAA aus beiden Statuslisten ergänzt
- Tests mit beiden echten Controllern rein lesend sowie Fehler-/Konflikttests
  mit simulierten Geräten; kein Upload und kein OTA

## 3.6.1-dual-target.42 – 2026-11-11

- Separate Lookup-Ergänzungsdatei für Airportnamen/Koordinaten und Airlines:
  manueller authentifizierter Upload, Download, Beispiel und Verwaltungsseite
- Gemeinsames geprüftes JSON-Format: 64 KiB, je 256 eindeutige Codes, gültige
  UTF-8-Namen, Koordinaten und optionale Höhen; Ergänzungen vor Grundbestand
- Upload und aktive JSON-Daten ausschließlich in PSRAM; begrenzte Reservierung,
  Fehler-Rückfall und Tests ohne internen Speicher-Fallback
- Vorhandene Partitionen unverändert: Matrix FFat, Headless LittleFS; explizite
  Ersteinrichtung statt automatischer Formatierung, sonst nur kurzzeitig gemountet
- Zwei Dateien, Rücklesen/CRC und NVS-Dateizeiger: Übernahme erst nach erfolgreicher
  Prüfung und Dateisystemabschluss, ohne Neustart und ohne Konfigurationsänderung
- Status/API zeigen Version, Anzahl und Speicher-/Fehlerdaten; bereits aufgelöste
  unbekannte Codes werden entfernt, Routencache-Namen beim nächsten Zugriff erneuert
- Generator für Uploadpakete und Fehler-/Grenzwerttests für beide Varianten
- Beide Controller vorab geprüft: BNJ (ASL Group) und JFL (Jetfly Airline) ergänzt;
  generierte Tabellen erneuert/validiert. Kein OTA

## 3.6.1-dual-target.41 – 2026-11-11

- Routen-Verbindungsdiagnose erhält eine feste HTML-ID: Der vorhandene
  Status-Refresh bewahrt damit den geöffneten Zustand auch nach 10 Sekunden
- Manuelles Schließen bleibt erhalten; gemeinsamer Fix für Matrix und Headless
- Unbekannte Airport-/Airline-Codes beider Controller vorab geprüft: Listen leer

## 3.6.1-dual-target.40 – 2026-11-11

- Flugkennungen im Tagesjournal und in der Special-Chronik öffnen die passende
  FlightAware-Seite in einem neuen Tab, gemeinsam für Matrix und Headless
- URL-Pfad wird kodiert, Linktext HTML-maskiert; ohne Flugkennung bleibt die
  Hex-Kennung Text. Journal-Daten und JSON-/CSV-Exporte bleiben unverändert
- Link-Regressionstests und Builds beider Varianten erfolgreich
- Beide Code-Listen vorab geprüft: LPI (Linköping) samt OurAirports-Koordinaten,
  SCT (Saab Aircraft), SKV (Skyside) und GSM (Gestair Aviation Malta) ergänzt

## 3.6.1-dual-target.39 – 2026-11-11

- Routen-Callsigns mit dreibuchstabigem Airline-Präfix und rein numerischer
  Flugnummer tolerieren führende Nullen, z. B. DLH072 und DLH72; andere
  Präfixe, Flugnummern und Buchstabensuffixe bleiben strikt getrennt
- Vergleich gilt für Hauptdienst und ADSBDB; Cache-Schlüssel bleiben unverändert
- ADSBDB meldet abweichendes Callsign und unplausible Position getrennt;
  geografische Plausibilitätsprüfung bleibt erhalten
- Unbekannte Codes beider Controller geprüft: NHT (London-Northolt) samt
  OurAirports-Koordinaten sowie GUN (Grant Aviation) und IXR (iXAir) ergänzt;
  Lookup-Tabellen neu erzeugt und validiert
- Regressionstests für führende Nullen, falsche Präfixe/Nummern, Suffixe und
  getrennte Fehlerpfade; beide Firmwarevarianten gebaut, kein OTA

## 3.6.1-dual-target.38 – 2026-11-10

- Separate Seite „Flughafennamen“ auf den gemeinsamen Vor-/Rücklauf von CPA
  und Kompaktseite umgestellt: 800-ms-Pausen, 80 ms/Pixel vorwärts, 20 ms/Pixel zurück
- Start-/Zielzeilen sowie vollständige Multi-Hop-Codes und -Namen berücksichtigt;
  die längste Zeile bestimmt die vollständige Seitendauer einschließlich Rücklauf
- Bestehendes 50-ms-Zeichenintervall, Konfiguration und WLAN-Setup-Lauftext erhalten
- Regressionstests zeichnen normale und Multi-Hop-Flughafenseiten über den
  vollständigen Ablauf auf; kurze Zeilen bleiben stehen bzw. warten am Anfang
- Beide Controller vorab auf unbekannte Codes geprüft: Listen leer

## 3.6.1-dual-target.37 – 2026-11-10

- CPA-/Sondertyp-Detailzeile nutzt den Vor-/Rücklauf der Kompakt-Flughafenanzeige:
  800-ms-Pausen, 80 ms pro Pixel vorwärts und 20 ms pro Pixel zurück
- Zeichenintervall der CPA-Seite auf 50 ms gesetzt; Seitendauer berücksichtigt
  den vollständigen Hin-/Rücklauf einschließlich Schluss-Pause
- Fehlende/allgemeine Typenbeschreibungen anhand einer lokalen generierten
  Tabelle für Robinson R22/R44/R66 ergänzt; echte Quellbeschreibungen behalten
  Vorrang, unbekannte Typen fallen auf ihren ICAO-Code zurück
- Ursache anhand der Controller-Chroniken eingegrenzt: R44 wurde ohne
  Beschreibung geliefert; Modellergänzung erfolgt nach der Klassifizierung
  gemeinsam für Matrix, Webdisplay und Journal, ohne weitere Netzwerkabfragen
- Operator-Codes MYJ (My Jet) und AME (spanische Militärluftfahrt) aus den
  vorab geprüften Code-Listen ergänzt; Lookup-Tabellen neu erzeugt/validiert
- Regressionstests für Scrollphasen, Dauer, Zeichenintervall und Modell-Fallback
  für beide Varianten ergänzt

## 3.6.1-dual-target.36 – 2026-11-10

- Länger gespeicherte Texte von Tagesjournal, Special-Chronik und RAM-Routencache
  gezielt in externem PSRAM statt Arduino-String-Puffern im internen Heap gehalten
- Unveränderliche, referenzgezählte Textpuffer: identische Inhalte ohne neue
  Reservierung, tatsächliche Freigabe beim Ersetzen, Entfernen und Leeren
- Vorbereitete Einträge werden nur bei vollständig erfolgreicher Textreservierung
  übernommen; bei PSRAM-Mangel bleiben bestehende Einträge und Eintragszähler unverändert
- Kein Rückfall auf internen Textspeicher; neue Speicherdiagnose unter
  `persistent_text_memory` mit belegten Bytes, Puffern und Reservierungsfehlern
- Matrix-Build benötigt gegenüber `.35` etwa 40,5 KiB weniger statischen internen RAM
- Radarspuren, Journal-/Cachegrenzen, Routenlogik, Downloadformate, Flashdaten und
  Controllerkonfigurationen erhalten
- EDWF (Leer-Papenburg) und BMA (Stockholm-Bromma) samt OurAirports-Koordinaten
  aus dem Matrixstatus ergänzt; beide Controller vorab auf Codes geprüft
- Vor OTA zusätzlich aufgelaufenen Operator RFR (Royal Air Force) ergänzt
- Hosttests mit Speicherfehler-Simulation und Address-/UndefinedBehaviorSanitizer
  für Textverwaltung, volle Journale/Caches sowie echte Aktualisierungs-/Resetpfade

## 3.6.1-dual-target.35 – 2026-11-10

- TLS-Speicherreserve wiederhergestellt: Radarverläufe und Spur-Anzeigekopien
  einmalig in externem PSRAM statt statischem internem RAM reserviert
- Matrix-Build benötigt 24.056 Byte weniger statischen internen RAM als
  `.34-diag`; Headless-Build 30.464 Byte weniger; externer Block 24.064 Byte
- Punktierte 60-Sekunden-Spuren für bis zu 64 Ziele auf beiden Varianten
  einschließlich getrennter Netzwerk-/Anzeigekopien erhalten
- Bei fehlendem externem Speicher bleiben Live-Radar und Konfiguration
  erhalten; nur Spuren werden ohne internen Speicher-Fallback ausgelassen
- Speicherverfügbarkeit in Konfiguration, Status, Webradar und APIs sichtbar;
  Routen-/TLS-Diagnose bleibt erhalten
- Tests für fehlgeschlagene Reservierung, Initialisierung, volle Kapazität,
  unabhängige Anzeigekopien und Webanzeige ohne Spurenspeicher ergänzt
- Unbekannte Codes beider Controller vorab geprüft: beide Listen leer

## 3.6.1-dual-target.34-diag – 2026-11-10

- Diagnoseversion für Routenverbindungsfehler: interner freier Heap, größter
  zusammenhängender Block und Heap-Minimum vor Vorbereitung, vor HTTP sowie
  unmittelbar nach HTTP für Hauptdienst und ADSBDB getrennt erfasst
- Negativen Secure-Client-Fehler vor dem Aufräumen ausgelesen; konkrete
  mbedTLS-Fehler mit Dezimal-/Hexadezimalcode und Text, allgemeine
  Verbindungsfehler ausdrücklich ohne erfundene TLS-Details
- Letzten Verbindungs-/HTTP-Fehler über erfolgreiche Anfragen und Cachetreffer
  hinweg bis zum nächsten Fehler oder Neustart im RAM erhalten
- Diagnose in Statusseite und `/api/status`; aktuelle Speicherwerte vor
  Aufbau der Statusantwort gemessen; feste Diagnosedaten belegen 732 Byte
- Airline-Codes HER (Hera Flight) und BRJ (Bairline) aus dem Matrixstatus
  anhand des aktuellen FAA-Verzeichnisses ergänzt, beide Controller geprüft
- Lookup-Tabellen neu erzeugt/validiert; Tests für Fehlererfassung,
  Speichergrenzen, Zeitüberlauf, JSON-Ausgabe und Fehlererhalt ergänzt
- Routenlogik und Konfiguration unverändert; kein OTA als Teil dieser Änderung

## 3.6.1-dual-target.33 – 2026-11-09

- Punktierte Radarspuren über 60 Sekunden für Matrix und Headless-Webradar;
  standardmäßig aktiv und auf beiden Varianten unter Radar abschaltbar
- Fester RAM-Verlauf für bis zu 64 Ziele, altersabhängige Abdunklung,
  Zusammenfassung gleicher Bildpunkte und Ablauf auch bei Empfangsausfällen
- Spurunterbrechung bei Empfangslücken und Positionssprüngen; Zurücksetzen
  bei Änderungen von Quelle, Standort, Radaransicht oder Filtern
- Einstellung in NVS, Konfigurationssicherung/-wiederherstellung und APIs integriert
- EGSY (St Athan) mit Koordinaten aus den Statusmeldungen beider Controller
  ergänzt; Lookup-Tabellen neu erzeugt und validiert, einschließlich des
  bereits in den Quelldaten vorhandenen OBF-Koordinateneintrags
- Lokale Tests für Verlauf, Zeitüberlauf, Kapazität und Webdarstellung ergänzt

## 3.6.1-dual-target.32 – 2026-11-09

- Radar-Umlauf geschlossen: Der helle Punkt endet nun sichtbar wieder auf
  dem 12-Uhr-Pixel, auf dem der Umlauf begonnen hat
- Flughafen OBF (Oberpfaffenhofen) einschließlich Koordinaten sowie Airline
  MAC (Air Arabia Maroc) aus den vor dem Update beobachteten Codes ergänzt

## 3.6.1-dual-target.31 – 2026-11-09

- Radar-Umlauf auf einen kurzen Umlauf von etwa 800 ms pro konfiguriertem
  Intervall begrenzt; kein kontinuierlicher Umlauf mehr
- Umlaufintervall in der Matrix-Konfiguration von 0 bis 10 Sekunden
  einstellbar; `0` schaltet den Umlaufpunkt aus, Standardwert ist 5 Sekunden
- Zeichenlast des Matrix-Radars während der Umlaufpausen reduziert
- Einstellung in Status-API sowie Konfigurationssicherung und
  -wiederherstellung aufgenommen

## 3.6.1-dual-target.30 – 2026-11-09

- testweise heller Radar-Umlaufpunkt auf der Matrix: Start bei 12 Uhr,
  Bewegung im Uhrzeigersinn und vollständige Runde in 800 ms
- Matrix-Radar während der sichtbaren Seite mit 25 ms Zeichenintervall
  aktualisiert; Webradar und übrige Seiten bleiben unverändert
- Airport ERZ (Erzurum) sowie Airlines ARC, AUD, BEA, IAM, JBD, NTF und WLF
  ergänzt; IAM zusätzlich als militärischer Flug klassifiziert

## 3.6.1-dual-target.29 – 2026-11-09

- Headless-Webdisplay um ein responsives Radarbild im 128×32-Seitenverhältnis
  mit gepunktetem Radius, Standortzentrum und bis zu 64 Zielen erweitert
- Webradar übernimmt Orientierung, maßstabstreuen rechteckigen Ausschnitt,
  Farblogik, ausgewähltes Ziel und blinkende Transpondernotfälle der Matrix
- Headless-Controller sammelt den erweiterten Radarbereich unabhängig von den
  gemeinsam gespeicherten Matrixseiten-Einstellungen

## 3.6.1-dual-target.28 – 2026-11-08

- Suchradius der Radaransicht als dezenter Ring aus 32 gleichmäßig verteilten
  Einzelpunkten statt als geschlossene, dominante Kreislinie dargestellt

## 3.6.1-dual-target.27 – 2026-11-08

- Betriebsanzeige-Pixel während der Radaransicht im fehlerfreien Betrieb
  abgeschaltet; bei einer aktuellen Störung blinkt es weiterhin rot
- Airline ATV (Avanti Air) ergänzt

## 3.6.1-dual-target.26 – 2026-11-08

- redundante 12-Uhr-Markierung aus der Radaransicht entfernt; die
  konfigurierte Blickrichtung bleibt definitionsgemäß nach oben ausgerichtet
- Airport ANR (Antwerpen) einschließlich offizieller AIP-Koordinaten ergänzt

## 3.6.1-dual-target.25 – 2026-11-08

- Radaransicht bei ausgeschalteter Wetterseite auch ohne aktuell ausgewähltes
  Flugzeug als dauerhafte Leerlaufanzeige verfügbar
- Radarbereich maßstabstreu über die gesamte Matrixbreite erweitert; der
  konfigurierte Auswahlradius bleibt als unverzerrter Kreis erhalten
- ADS-B-Erfassung für die Radaransicht vom Auswahlradius getrennt, sodass
  seitliche Ziele außerhalb des Kreises die normale Flugzeugwahl nicht ändern

## 3.6.1-dual-target.24 – 2026-11-08

- neue konfigurierbare Radaransicht für die 128×32-Matrix: eigener Standort
  im Zentrum, Blickrichtung nach oben und Anzeigeradius als Kreis
- geeignete Flugzeuge als farbige Punkte; Auswahl, Specials, Bodenverkehr und
  Transpondernotfälle werden hervorgehoben
- Specials außerhalb des normalen Radius werden richtungsgetreu dargestellt;
  maximal 64 Radarziele pro ADS-B-Momentaufnahme
- Airports EDAZ (Schönhagen), HAU (Haugesund) und JJG (Jaguaruna)
  einschließlich Koordinaten sowie Airlines ALX (Alpi Jets), AZE (Arcus Air)
  und UNC (Uni-Fly) ergänzt

## 3.6.1-dual-target.23 – 2026-11-06

- Special-Chronik der Statusseite nach letzter Beobachtung absteigend sortiert
  und Zeitspalte eindeutig als „Zuletzt gesehen“ bezeichnet
- Airports EDLA (Arnsberg-Menden) und EDRJ (Saarlouis-Düren) einschließlich
  Koordinaten sowie Airlines JMP (Business Wings) und WOL (Wings Aviation)
  ergänzt

## 3.6.1-dual-target.22 – 2026-11-05

- vollständige Konfiguration einschließlich Zugangsdaten als JSON sichern und
  über die Konfigurationsseite wiederherstellen
- automatisches ADS-B-Failover auf die zweite lokale beziehungsweise externe
  Quelle mit minütlicher Rückkehrprüfung zur bevorzugten Quelle
- Routen erhalten eine sichtbare Qualitätsbewertung mit Quelle,
  Positionsprüfung und Cache-Hinweis
- Airports BZG (Bydgoszcz) und WIE (Wiesbaden Army Airfield) einschließlich
  Koordinaten ergänzt

## 3.6.1-dual-target.21 – 2026-11-05

- Airports MEL (Melbourne) und SNR (Saint-Nazaire-Montoir) einschließlich
  Koordinaten ergänzt
- Airlines AWC (Titan Airways), CMB (U.S. Transportation Command), ITL
  (ItalFly), JVW (Jetview), MMZ (EuroAtlantic Airways), NVD (Avion Express)
  und VOS (Volaris El Salvador) ergänzt

## 3.6.1-dual-target.20 – 2026-11-04

- ADS-B-Bodenstatus aus `alt_baro: "ground"`, `ground` und `on_ground`
  bleibt bei der Verarbeitung erhalten
- Flugzustand unterscheidet am Boden zwischen `steht` bis 3 km/h, `rollt`
  oberhalb dieser Schwelle und `am Boden` bei fehlender Geschwindigkeit
- stehende Flugzeuge werden nicht ausgewählt; rollende Flugzeuge erscheinen
  nur, wenn kein geeignetes fliegendes Flugzeug im Anzeigeradius vorhanden ist
- Bodenstatus auf Matrix, Webdisplay, Statusseite und in beiden Status-APIs
  ergänzt
- Airport SPX (Kairo-Sphinx) einschließlich Koordinaten sowie Airline FCK
  (FCS Flight Calibration Services) ergänzt

## 3.6.1-dual-target.19 – 2026-11-04

- Special-Chronik auf der Statusseite vor das Tagesjournal verschoben
- Tagesjournal von 64 auf 256 Einträge erweitert; die Statusseite zeigt für
  eine stabile und schnelle Darstellung die neuesten 64 Einträge
- JSON- und CSV-Downloads liefern weiterhin das vollständige Journal und
  werden nun speicherschonend in Blöcken übertragen
- Airport EDLF (Grefrath-Niershorst) einschließlich Koordinaten sowie Airlines
  AAO, BGF, FYL, RYS und TOY ergänzt

## 3.6.1-dual-target.18 – 2026-11-04

- Status und Konfiguration auf eigenständige Seiten `/status` und `/config`
  verteilt; `/` führt jetzt zur Statusseite
- gemeinsame responsive Navigation zu Status, Konfiguration, FlightWall-
  Webdisplay und Firmwareupdate ergänzt
- automatische Aktualisierung läuft nur noch auf der Statusseite; Eingaben
  und geöffnete Bereiche der Konfigurationsseite bleiben unberührt
- Airports AQJ (Aqaba) und HAV (Havanna) einschließlich Koordinaten ergänzt

## 3.6.1-dual-target.17 – 2026-11-04

- Routenprüfung toleriert Anflugschleifen, Warteschleifen, Gegenanflug und
  Radarvektoren innerhalb von 100 km um den Zielflughafen
- die momentane Flugrichtung wird nicht mehr als hartes Ausschlusskriterium
  verwendet; die geografische Korridorprüfung bleibt aktiv
- unplausible Momentaufnahmen löschen einen vorhandenen persistenten
  Routencache-Eintrag nicht mehr automatisch
- Airports ADA (Adana-Şakirpaşa) und GOX (Goa-Manohar) einschließlich
  Koordinaten sowie Airlines BQB (Axis Aviation Austria), EVA (EVA Air), MBK
  (Chrono Jet) und NCR (National Airlines) ergänzt

## 3.6.1-dual-target.16 – 2026-11-03

- tägliche Special-Chronik für bis zu 64 erkannte Specials und
  Transpondernotfälle, unabhängig davon, ob sie zur Anzeige ausgewählt wurden
- Chronik mit Zeit, Klassifizierung, Typ, Minimalentfernung, Minimal-CPA und
  Anzeigestatus auf der Statusseite sowie als `/specials.json` und
  `/specials.csv`
- Auswahlbegründung für das aktuelle Flugzeug im Webdisplay, Status und in den
  APIs; Begründung zusätzlich im Tagesjournal und in beiden Downloadformaten
- Auswahlgrund unterscheidet Transponderpriorität, Special im doppelten Radius
  und geringste Entfernung unter allen geeigneten Kandidaten
- taggesteuerte GitHub Releases mit eindeutig benannten Matrix-/Headless-
  Images, SHA-256-Prüfsummen, Firmwaremanifest und generierten Release Notes

## 3.6.1-dual-target.15 – 2026-11-03

- sekundengenauer CPA-Countdown in den letzten drei Minuten auf Matrix,
  Webdisplay, Statusseite sowie in `/api/display` und `/api/status`
- flüchtiges Tagesjournal für bis zu 64 tatsächlich angezeigte Flugzeuge mit
  Zeit, Typ, Route, Klassifizierung, Minimalentfernung und Minimal-CPA
- Journalanzeige im Status und Download über `/journal.json` und
  `/journal.csv`; automatischer Reset bei lokalem Datumswechsel
- Flughäfen EDLS (Stadtlohn-Vreden), JER (Jersey) und SJD (Los Cabos) sowie
  Airlines JSF (Jet Stream Charter), KLJ (KlasJet), NIT (Middle Georgia State
  University) und SPA (Sierra Pacific Airlines) ergänzt

## 3.6.1-dual-target.14 – 2026-11-02

- aktuelle IP-Adresse und Verbindungszustand im WLAN-Konfigurationsbereich
  hervorgehoben
- Netzwerkstatus um tatsächliche und gespeicherte SSID, Signalbewertung,
  Gateway, Subnetzmaske, DNS-Server, WLAN-Kanal und MAC-Adresse erweitert
- `/api/status` liefert die zusätzlichen Netzwerk- und Setup-WLAN-Daten auch
  für externe Diagnosewerkzeuge

## 3.6.1-dual-target.13 – 2026-11-02

- Headless-Status zeigt die nicht vorhandene Matrix-Wetteranzeige nicht mehr
  fälschlich als aktiv an
- `environment_idle_display_enabled` ist beim Headless-Controller immer
  `false`; BME280- und MQTT-Wetterstatus bleiben unverändert verfügbar

## 3.6.1-dual-target.12 – 2026-11-02

- Airports `LIL` (Lille), `LSY` (Lismore) und `NYO` (Stockholm-Skavsta)
  einschließlich Routenkoordinaten ergänzt
- Airlines `ABF` (Scanwings), `BSF` (Blue Sky Airways), `CLU`
  (CargoLogicAir), `LOG` (Loganair) und `POF` (Police Aux Frontières) ergänzt

## 3.6.1-dual-target.11 – 2026-11-02

- Airline-Code `ABP` (ABS Jets) ergänzt
- README, Getting-Started- und PlatformIO-Anleitung auf den aktuellen Stand
  der beiden Controller-Varianten, Notfallrotation und Tagesstatistik gebracht

## 3.6.1-dual-target.10 – 2026-11-02

- mehrere Transpondernotfälle wechseln alle zehn Sekunden unabhängig vom
  Matrixseitenzyklus; Webdisplay und Headless-Controller wechseln nun ebenfalls
- tägliche Zählung von bis zu 4096 eindeutigen, frischen ADS-B-Flugzeugen
- Special- und Notfallstatistik wird bei lokalem Datumswechsel zurückgesetzt
- Statusseite zeigt Gesamtzahl, Special-Anteil, Erfassungsbeginn und beide
  Kapazitätsgrenzen
- additive Tagesstatistik in `/api/status` ergänzt

## 3.6.1-dual-target.9 – 2026-11-02

- Transpondercode auf der Matrix-Notfallseite groß und mittig dargestellt
- eindeutige Notfallbedeutung in der unteren Zeile; `7600` gelb sowie `7500`
  und `7700` rot hervorgehoben
- Positionsanzeige bei mehreren gleichzeitigen Transpondernotfällen ergänzt
- sichere Ersatzanzeige `7???` bei fehlendem Notfallcode
- Airports `CHR` (Châteauroux) und `TLN` (Toulon-Hyères) ergänzt
- Airlines `AJD`, `EMC`, `PEA` und `TEU` ergänzt

## 3.6.1-dual-target.8 – 2026-11-01

- Gültigkeit regulärer Routen von sieben Tagen auf sechs Stunden reduziert,
  damit wiederverwendete Callsigns keine alten Strecken übernehmen
- 468 Flughafenkoordinaten aus dem gemeinfreien OurAirports-Datensatz als
  kompakte, offline verwendete Firmwaretabelle ergänzt
- Primär- und ADSBDB-Routen werden gegen aktuelle Position, Höhe,
  Flugrichtung und Steig-/Sinkbewegung geprüft
- Rückkehr eines Callsigns nach 30 Minuten Abwesenheit sowie ein Wechsel der
  Flugzeug-Hex-ID erzwingen eine frische Routenabfrage
- unplausible Cache- und Dienstergebnisse werden verworfen, nicht angezeigt
  und nicht erneut im Cache gespeichert
- reproduzierbare Aktualisierungs-, Generator- und Validierungsskripte für die
  Koordinatentabelle ergänzt

## 3.6.0-dual-target.2 – 2026-10-28

- Webdisplay zeigt zusätzlich zur Typkennung die ausführliche
  Flugzeugtypenbezeichnung; fehlende oder identische Angaben werden verborgen
- additive API-Eigenschaft `aircraft_type_description` in `/api/display` und
  `/api/status`
- Airline-Codes `DWW` (DAS Private Jets) und `TLI` (TL Aviation) ergänzt
- Radius, Standorthöhe und Blickwinkel werden auch in der Headless-Variante
  dauerhaft gespeichert und bleiben bei OTA-Neustarts erhalten

## 3.6.0-dual-target.1 – 2026-10-28

- zweites PlatformIO-Buildziel für ESP32-S3-DevKitC-1-N16R8 ohne LED-Matrix
- gemeinsamer ADS-B-, Routen-, Wetter-, Web-, Diagnose- und OTA-Kern für
  MatrixPortal- und Headless-Variante
- Protomatter, HUB75-DMA, Matrixseiten, Helligkeitstaster und BH1750 werden im
  Headless-Build nicht initialisiert
- eigene Gerätekennung und Adresse `flightwall-server.local`; Hardwarevariante
  zusätzlich in Status-API und OTA-Seite sichtbar
- matrixbezogene Eingabefelder werden in der Headless-Konfiguration entfernt
- BME280 am Headless-Board optional über GPIO 16/17
- GitHub Actions baut beide Firmwaredateien und stellt sie getrennt bereit

## 3.5.5-code-download.1 – 2026-10-28

- unbekannte Airport- und Airline-Codes können über die Statusseite als
  `flightwall-unknown-codes.json` heruntergeladen werden
- Download enthält Firmwareversion, Laufzeit, beide Codelisten, Kapazität und
  Überlaufzähler; die gesammelten Codes werden dabei nicht gelöscht
- Überlaufwerte zusätzlich auf der Statusseite und in `/api/status` sichtbar
- Flughäfen `RMS` (Ramstein), `BNJ` (Bonn-Hangelar) und `BES` (Brest) sowie
  Airline `GFM` (Grafair) ergänzt

## 3.5.4-free-route-fallback.1 – 2026-10-27

- kostenlosen ADSBDB-Dienst als automatische zweite Routenquelle ergänzt;
  der vorhandene adsb.im-Dienst bleibt die erste Quelle
- ADSBDB wird nur bei fehlender Primärroute abgefragt und benötigt weder Konto
  noch API-Schlüssel
- Fallbackrouten werden anhand von Callsign und geografischer Lage auf
  Plausibilität geprüft und maximal einen Tag ausschließlich im RAM gehalten;
  sie werden nicht in den permanenten Routencache kopiert
- Routenquelle in Status-JSON, Statusseite, Routentest und Cachetabelle sichtbar
- ADSBDB-Fallback in der Konfigurationsseite abschaltbar
- Airline-Codes `APA` (Air Park Aviation), `FRO` (Frost Air) und `XRO`
  (Exxaero) ergänzt

## 3.5.3-compact-config.1 – 2026-10-27

- Eingabefelder der Konfigurationsseite in ein responsives Raster eingeordnet
- kurze Zahlenwerte, Uhrzeiten und zusammengehörige Optionen stehen auf
  breiten Bildschirmen nebeneinander; lange Adressen und Topics bleiben breit
- Seitenaktivierung und Anzeigedauer werden kompakt als gemeinsame Zeilen
  dargestellt; sehr schmale iPhone-Ansichten bleiben gut bedienbar

## 3.5.2-aircraft-description.1 – 2026-10-27

- die Seite „CPA und Sondertyp“ zeigt in ihrer dritten Textzeile zusätzlich
  die ausführliche ADS-B-Flugzeugtypenbezeichnung an
- Sondertyp und Typenbezeichnung werden mit ` | ` kombiniert; zu lange Texte
  laufen vollständig durch und verlängern die Seitendauer automatisch

## 3.5.1-wifi-setup-display.1 – 2026-10-27

- bei fehlender WLAN-Verbindung zeigt die Matrix die Daten des eigenen
  Einrichtungs-WLANs mit `WLAN SETUP`, SSID, Passwort und
  `CONFIG IP 192.168.4.1` an
- lange SSIDs laufen automatisch durch die zweite Displayzeile
- Flughafencodes `ADL`, `AJR`, `EGC`, `ERC` und `SCN` sowie Betreiber-Codes
  `RAZ`, `RGN` und `VOE` aus der Merkliste ergänzt

## 3.4.0-3bit-dmasync.15-looproutes – 2026-10-25

- geschlossene Multi-Hop-Routen werden auf den Kompaktseiten ohne das
  redundante Endziel dargestellt, beispielsweise `DUS<>BUD` statt
  `DUS>BUD>DUS` beziehungsweise `Duesseldorf > Duesseldorf`
- die Seite „Kompakt + Flughäfen“ scrollt bei solchen Umläufen die sinnvolle
  Namensfolge, beispielsweise `Duesseldorf <> Budapest`
- die ausführliche Flughafenseite behält sämtliche Stationen und scrollt
  weiterhin die vollständige Route `DUS>BUD>DUS` samt aller Flughafennamen

## 3.4.0-3bit-dmasync.14-routecache – 2026-10-25

- Routencache-Verwaltung in der Konfigurationsseite mit Callsign, Route, Alter,
  Speicherort und Zustand ergänzt
- einzelne Einträge können gelöscht oder sofort neu abgefragt werden; zusätzlich
  lässt sich der gesamte RAM- und Flash-Routencache mit Bestätigung leeren
- gefundene Standardrouten gelten sieben Tage, negative Ergebnisse eine Stunde
  und erkannte militärische beziehungsweise behördliche Einsatzrufzeichen
  30 Minuten
- Flash-Dubletten desselben Callsigns werden beim Schreiben entfernt; beim
  Lesen gewinnt stets der jüngste gültige Eintrag
- Cacheänderungen erfolgen mit kontrolliert dunkel geschalteter Matrix; die
  automatische Statusaktualisierung liest die Flash-Cachetabelle nicht erneut

## 3.4.0-3bit-dmasync.13-adsbfi – 2026-10-25

- ADS-B-Abrufe auf HTTP/1.0 umgestellt, damit die von Cloudflare für adsb.fi
  verwendete HTTP/1.1-Chunk-Kodierung nicht als JSON-Inhalt gelesen wird
- erfolgreiche JSON-Antworten werden zusätzlich auf ein vorhandenes
  `aircraft`- oder `ac`-Array geprüft; ungültige Strukturen erzeugen nun einen
  sichtbaren Formatfehler statt eines Scheinerfolgs mit null Flugzeugen

## 3.4.0-3bit-dmasync.12-adsbfi – 2026-10-25

- adsb.fi als dritte, separat auswählbare ADS-B-Quelle ergänzt; die beiden frei
  konfigurierbaren lokalen Empfängerplätze bleiben erhalten
- HTTPS-Abruf mit eindeutiger FlightWall-Kennung und Unterstützung des
  adsb.fi-v3-Formats (`ac`, Zeitstempel in Millisekunden) ergänzt
- externe Abfrage-URL wird automatisch aus Standort und dem für Special Types
  benötigten doppelten Anzeigeradius erzeugt
- aktive Quelle und erzeugte adsb.fi-URL in Statusseite und Status-API ergänzt
- erforderliche adsb.fi-Quellenangabe in Webinterface und README aufgenommen
- Flughafencodes `DNZ` und `YYR` sowie Betreiber-Codes `AMB`, `DAG` und `PTN`
  aus der Merkliste ergänzt

## 3.4.0-3bit-dmasync.11 – 2026-10-25

- Flughafencodes `ALA`, `CIT`, `CKZ`, `CUN`, `KGF`, `MCT`, `PVR`, `TMP`,
  `TSR` und `TXL` ergänzt
- Betreiber-/Airline-Codes `AGR`, `ATJ`, `AUH`, `AWH`, `AXY`, `HGO`, `HOP`,
  `LHB`, `OMA`, `OSY`, `PWF`, `ROT`, `RSX`, `TAH`, `VIR` und `VND` ergänzt
- Generierte Firmwaretabellen aus den aktualisierten Quelldaten neu erstellt

## 3.4.0-3bit-dmasync.10 – 2026-10-22

- Airline-/Betreibercodes `AAB`, `AWU`, `DCS`, `LUX`, `MAS`, `MMD` und `RES`
  in die Übersetzungstabelle aufgenommen
- Die generierte Firmwaretabelle aus den geprüften Quelldaten aktualisiert

## 3.4.0-3bit-dmasync.9 – 2026-10-22

- Eindeutige Special-Flugzeuge seit dem letzten Neustart werden anhand ihrer
  ICAO-Hexadresse gezählt und nach der tatsächlich angezeigten Hauptkategorie
  aufgeschlüsselt
- Transpondernotfälle sind als eigene Kategorien `7500` (Hijack), `7600`
  (Radio) und `7700` (Emergency) enthalten und haben Vorrang vor sonstigen
  Special-Klassifizierungen
- Eingebaute Notfall-Testflugzeuge werden nicht gezählt; die Statistik steht
  in der regelmäßig aktualisierten Statusanzeige und in `/api/status` bereit
- Vor dem OTA-Update neu aufgelaufene Flughafencodes `DOV` und `HHN` sowie
  Operator-Code `GDK` ergänzt

## 3.4.0-3bit-dmasync.8 – 2026-10-22

- Rufzeichen nach dem Muster `FELON…` werden vorrangig als militärische Flüge
  klassifiziert und erhalten die Military-Anzeige
- Die vollständigen Codewörter werden erkannt, damit der zivile ICAO-Code
  `FEL` nicht pauschal als militärisch gilt
- Vor dem OTA-Update gesammelte Flughafencodes `STL`, `ABZ`, `PSR` und `JNH`
  sowie Operator-Codes `MCK`, `GFD`, `BAF`, `SCR`, `MPH`, `DUK` und `JCB`
  ergänzt

## 3.4.0-3bit-dmasync.7 – 2026-10-21

- CPU-0-Netzwerk-Task auf Idle-Priorität umgestellt, damit synchrone HTTP-,
  TLS- und Webserver-Pfade den vom Task-Watchdog überwachten Idle-Task nicht
  mehr vollständig verdrängen können
- kurze Scheduler-Pausen zwischen Webserver, OTA und MQTT ergänzt
- Netzwerkphasen Webserver, OTA, MQTT, WLAN, ADS-B, Route und Flash mit ihren
  maximalen Laufzeiten instrumentiert
- aktive Netzwerkphase im RTC-Speicher gesichert; nach einem Task-Watchdog-
  Neustart zeigt die Statusdiagnose den zuletzt aktiven Abschnitt
- Statusaktualisierung der Konfigurationsseite von einem vollständigen
  Seitenabruf auf ein kleineres Statusfragment umgestellt und auf zehn
  Sekunden entzerrt
- Heap-Neuzuweisungen beim Erzeugen der Konfigurationsseite durch eine zur
  tatsächlichen Seitengröße passende Reservierung reduziert
- Operator-Lookups `AOJ` (Avcon Jet) und `FHM` (Freebird Airlines Europe)
  ergänzt

## 3.4.0-3bit-dmasync.6 – 2026-10-20

- MQTT-Feld und Wetterstatus von „Regen 24 h“ auf „Regen heute“ umbenannt,
  passend zur Bedeutung des gelieferten MQTT-Werts
- Englische Oberfläche entsprechend auf „Rain today“ angepasst

## 3.4.0-3bit-dmasync.5 – 2026-10-20

- Spaltenbreiten der Statuskarten begrenzt, damit lange Beschreibungen die
  Messwertspalte nicht mehr auf wenige Zeichen zusammendrücken
- Erläuterung zur kritischen Oberflächentemperatur als zweispaltige Notiz
  dargestellt und fehlerhafte HTML-Verschachtelung im Wetterstatus korrigiert

## 3.4.0-3bit-dmasync.4 – 2026-10-20

- Rufzeichen nach dem Muster `SONIC…` werden vorrangig als militärische Flüge
  klassifiziert und erhalten die Military-Anzeige
- Der zivile ICAO-Operatorcode `SON` bleibt für andere Callsigns weiterhin als
  ACASS Ireland verfügbar

## 3.4.0-3bit-dmasync.3 – 2026-10-20

- Schimmelrisiko aus BME280-Temperatur und -Luftfeuchte ergänzt, einschließlich
  Taupunkt und kritischer Oberflächentemperatur für 80 % relative Feuchte
- Zeitlich geglättete Warnstufen verhindern Fehlalarme durch kurze
  Feuchtespitzen; hohe Feuchte wird erst nach 30 Minuten beziehungsweise ab
  75 % unmittelbar als hohes Risiko gewertet
- Konfigurationsstatus und Status-API um Risikostufe, Grenztemperatur und Dauer
  erhöhter Feuchte erweitert
- Luftfeuchte der Matrix-Wetterseite erscheint bei erhöhtem Risiko gelb und bei
  hohem Risiko rot
- Vor dem OTA-Update gesammelte Operator-Codes ergänzt: `AMQ` (AMC Aviation),
  `SAH` (Smart Jet) und `SON` (ACASS Ireland)

## 3.4.0-3bit-dmasync.2 – 2026-10-20

- Taktische German-Airforce-Rufzeichen ergänzt: `BURRO`, `HAMMER`, `SMASH`,
  `VADER`, `CONAN`, `FALCON`, `THOR` und `VIRUS`
- Die vollständigen Codewörter werden gezielt erkannt, damit gleichlautende
  zivile Drei-Buchstaben-Codes wie `HAM` und `BUR` korrekt bleiben
- German-Airforce-Erkennung für Auswahl, Special-Klassifizierung,
  Operatoranzeige und Unknown-Code-Erfassung zentral zusammengeführt
- Neue Operator-Codes aus dem Controllerstatus ergänzt: `AEG` (Airest),
  `AAN` (CTR Atmospherica Aviation), `GFA` (Gulf Air), `TMT` (Titan Airways
  Malta) und `BUR` (Air Bucharest)

## 3.4.0-3bit-dmasync.1 – 2026-10-19

- Experimenteller ESP32-S3-DMA-Fix aus Adafruit Protomatter übernommen:
  Vor Latch/OE-Änderungen wird jetzt der vollständige Abschluss der laufenden
  Zeilenübertragung abgewartet
- Farbtiefe und HUB75-Pixeltakt bleiben für einen klaren Vergleich zunächst
  unverändert bei 3 Bit beziehungsweise rund 17,8 MHz
- Fehlende Operator-Codes aus dem Controllerstatus ergänzt: `BLX` (TUIfly
  Nordic) und `UNI` (Unicair)

## 3.4.0-3bit-exp.8 – 2026-10-19

- Militärisches Callsign-Präfix `SHO` (beispielsweise `SHOCK11`) als German
  Airforce aufgenommen; die Kennzeichnung und das Military-Special-Icon
  funktionieren damit unabhängig von gelieferten ADS-B-Operator-Daten

## 3.4.0-3bit-exp.7 – 2026-10-19

- Militärische Callsigns mit Präfix `VAD` (zum Beispiel `Vader21`) werden wie
  `GAF…` eindeutig als German Airforce klassifiziert und erhalten das
  Military-Special-Icon
- Fehlende Codes aus dem Status übernommen: Flughafen `BQN` (Aguadilla) sowie
  Operator `VJH` (VistaJet Germany)

## 3.4.0-3bit-exp.6 – 2026-10-19

- Blickrichtungszusatz `weit` von einer festen Bodenentfernung auf den
  vertikalen Elevationswinkel über dem Horizont umgestellt
- Standardgrenze 30°, im Bereich 10–45° konfigurierbar und mit 2° Hysterese
- Konfigurationsseite, Statusseite und Status-API auf die Winkelangabe
  umgestellt; bestehende Installationen werden automatisch auf 30° migriert

## 3.4.0-3bit-exp.5 – 2026-10-19

- Steig- und Sinkanzeige der Seite „Flugdaten“ an die Kompaktseiten
  angeglichen: grünes Aufwärts- beziehungsweise oranges Abwärtsdreieck statt
  diagonaler Richtungspfeile

## 3.4.0-3bit-exp.4 – 2026-10-19

- schnelle Freitext-Laufgeschwindigkeit von 50 auf 25 ms pro Pixel verdoppelt
- Zeichenintervall der schnellen Freitextstufe für einen flüssigen Lauf auf
  25 ms verkürzt; mittlere und langsame Stufe bleiben unverändert

## 3.4.0-3bit-exp.3 – 2026-10-19

- einheitliche 14×7-Special-Type-Icons der Kompaktseiten auf Haupt-, Routen-,
  CPA-, Flughafen-, Freitext- und Notfallseite übernommen
- Kopfzeilenbreite für Special-Icon, Callsign und Flugzeugtyp dynamisch
  aufgeteilt

## 3.4.0-3bit-exp.2 – 2026-10-19

- Berechnung der von Protomatter seit dem letzten Messintervall gemeldeten
  Matrix-Refresh-Rate korrigiert

## 3.4.0-3bit-exp.1 – 2026-10-19

- experimentelle Matrix-Farbtiefe von 2 auf 3 Bit erhöht
- sieben native 3-Bit-Helligkeitsstufen und Migration der gespeicherten
  2-Bit-Helligkeit ergänzt
- Bildübergaben für statische Seiten und die Ruheanzeige deutlich reduziert;
  Lauftexte und Übergänge behalten ihre flüssige Aktualisierung
- Konfigurations- und Tastereinstellungen werden bei kontrolliert abgedunkelter
  Matrix in den Flash geschrieben
- Matrix-Refresh-Rate, Anzahl sowie aktuelle und maximale Dauer der
  Bildübergaben in Statusseite und Status-API ergänzt
- stabile 2-Bit-Version bleibt auf `main`; Experiment auf
  `experiment/3bit-clean-display`

## 3.4.0-ui-preview.3 – 2026-10-19

- Böenwert der Matrix-Wetterseite in der englischen Oberfläche mit `G` für
  *gusts* statt mit dem deutschen `B` gekennzeichnet
- Airline-Lookup für SAB (Schmiedel Air Service Tchad) ergänzt

## 3.4.0-ui-preview.2 – 2026-10-18

- verbliebene deutsche Begriffe in der englischen Konfigurations- und
  Statusseite übersetzt
- dynamische Statuswerte wie verbunden, ja/nein, Höhenfilter und
  Helligkeitsautomatik sprachabhängig dargestellt
- Übersetzungsreihenfolge für zusammengesetzte Hilfetexte korrigiert

## 3.4.0-ui-preview – 2026-10-18

- dauerhaft gespeicherte Sprachwahl Deutsch/Englisch in der Konfiguration
- zweisprachige Konfigurations-, Status-, Webdisplay-, Test-, Neustart- und
  OTA-Oberflächen
- sprachabhängige Matrixtexte, Blickrichtungen und Wetter-Himmelsrichtungen
- aktive Sprache in den JSON-APIs ergänzt, bestehende Datenfelder bleiben
  kompatibel

## 3.3.4 – 2026-10-17

- Airport-Lookups für RZE, YHZ, GDL, DEB, CND, TGM, SDQ, SJO und TRN ergänzt
- Airline-/Betreiber-Lookups für JOK, NJE, HAM, ADN, HKY, PAV, PLF, LXA,
  MMF, HYP, BCP, GAC, JFA, RRR, RWL, PJJ, FJO, MJF, AOM, SVI, UKN, BTX,
  HYS, LYF, EFD, TWI und TYW ergänzt

## 3.3.3 – 2026-10-13

- Airport-Lookups für SBZ (Sibiu), CBR (Canberra) und BNE (Brisbane) ergänzt
- Airline-/Betreiber-Lookups für RHH, MOG, NFA, PIA, FRF, LSM, STL, BOO,
  QAJ, JSD, VCJ, TAL, JEI, LEJ, SFG, PAC, JAR, NAT, QQE, LHA und PEX ergänzt

## 3.3.2 – 2026-10-11

- Gradzeichen der absoluten Blickrichtung in den Kompaktanzeigen korrekt
  hochgestellt
- Lookup-Ergänzung für SJI (Smart Jet International)

## 3.3.1 – 2026-10-11

- absolute Blickrichtung vom Standort zum Flugzeug in Grad auf beiden
  Kompaktseiten ergänzt; Norden entspricht 0°
- Lookup-Ergänzungen für TES, RCH, LUA und JDI

## 3.3.0 – 2026-10-11

- Squawk-Codes 7500, 7600 und 7700 werden direkt aus readsb/dump1090 gelesen
  und als Transponder-Notfälle klassifiziert
- Notfallflugzeuge umgehen Radius-, Höhen- und Kleinflugzeugfilter und erhalten
  höchste Auswahlpriorität
- zusätzliche, nicht abschaltbare Matrixseite mit Code und Bedeutung
  `Hijack`, `Radio` oder `Emergency`
- stabile Rotation mehrerer gleichzeitiger Notfallflugzeuge nach jeweils einem
  vollständigen konfigurierten Seitenzyklus
- Web-Display, Statusseite und JSON-APIs um Squawk, Notfallstatus und
  Rotationsposition erweitert
- zeitlich begrenzter Webtest mit einem bis drei simulierten Notfallflugzeugen

## 3.0.0 – 2026-10-08

- Airline-Code und Callsign-Präfix `NRW` als Polizeifliegerstaffel NRW bzw.
  Special Type `Police` ergänzt
- Callsigns `HBT…` als Polizeihubschrauber bzw. Special Type `Police` erkannt
  und Airline-Code HBT entsprechend übersetzt
- Betriebs-Pixel an die 2-Bit-Farbtiefe angepasst, damit weißes und rotes
  Blinken im Ruhezustand wieder sicher sichtbar sind
- Scrollgeschwindigkeit der Freitextseite als langsam, mittel oder schnell
  konfigurierbar und dauerhaft gespeichert; Standard ist mittel
- Webserver, mDNS und OTA werden nach einer WLAN-Unterbrechung automatisch
  sauber beendet und nach der Neuverbindung erneut gestartet; Diagnosezähler
  zeigen WLAN-Neuverbindungen und Webserver-Starts
- Web-Display-Abfrageintervall zur Entlastung bei mehreren Clients von einer
  auf zwei Sekunden erhöht
- Callsign-Airlinecodes haben Vorrang vor Routendienst-Platzhaltern; der Wert
  `unknown` von adsb.im kann BPO/GAF und andere erkennbare Präfixe nicht mehr
  zu `Airline N/A` überschreiben
- fehlender Airline-/Betreibername wird bei Special Types durch eine lesbare
  Klassifizierung wie `Military`, `Police` oder `Helicopter` ersetzt
- Lookup-Ergänzungen für TAS, ZYL, AXS und BBC
- `GAF…` wird unabhängig von den ADS-B-Daten eindeutig als German Airforce
  erkannt, sichtbar so bezeichnet und mit dem Militärsymbol dargestellt
- zwei dauerhaft gespeicherte ADS-B-Quellen mit frei wählbarer aktiver Quelle;
  bestehende Konfigurationen werden als Quelle 1 übernommen
- `BPO…` wird unabhängig vom restlichen Callsign eindeutig als Bundespolizei
  erkannt und sichtbar so bezeichnet
- Lookup-Ergänzungen für NVI (Navoiy) und RXI (Riyadh Air)
- Matrix-Farbtiefe zur weiteren Unterdrückung sporadischer Störpixel von 3 auf
  2 Bit reduziert; Helligkeitsautomatik und gespeicherte Auswahl auf die drei
  nativen Stufen 33 %, 66 % und 100 % migriert
- Routencache beim Flugzeugwechsel in RAM verlagert; verzögerte persistente
  Speicherung bei kontrolliert dunkler Matrix im flugzeugfreien Zustand
- vollständige Verarbeitung, Zwischenspeicherung und Darstellung von
  Multihop-Routen wie `CGN-BER-CGN`
- Airline-/Operator-Code `CHX` als Luftrettung ergänzt; ADS-B-Platzhalter
  `UNKNOWN` wird durch vorhandene Lookup-Namen ersetzt
- Airline-/Operator-Code `BPO` als Bundespolizei ergänzt
- gut lesbares Gradzeichen bei der Temperatur der BME280-Matrixanzeige
- BME280-Luftdruck anhand der konfigurierten Standorthöhe auf Meereshöhe
  reduziert; Stationsdruck bleibt als Diagnosewert erhalten
- konfigurierbare BME280-Ruheanzeige auf der Matrix, wenn kein Flugzeug in der
  Nähe ist
- BME280-Autoerkennung auf beiden I²C-Bussen und Umgebungswerte in Webstatus
  und Status-API
- automatische Aktualisierung des Web-Statusbereichs alle fünf Sekunden
- Lookup-Ergänzungen für MCO, ERF, PEG, GEC und NBT
- FlightMatrixServer-Funktionen direkt in den MatrixPortal ESP32-S3 integriert
- direkter ADS-B-Abruf und lokale Auswahl des anzuzeigenden Flugzeugs
- lokale CPA-, Richtungs-, Special-Type-, Kleinflugzeug- und Höhenauswertung
- Routenabfrage über adsb.im mit NVS-Cache
- Flughafen- und Airline-Übersetzungstabellen mit Sammlung unbekannter Codes
- konfigurierbarer Standort und Standard-Blickrichtung 322°
- definierter Git-Wiederherstellungspunkt `pre-flightmatrix-integration-2026-10-04`
- ausführliche Web- und JSON-Diagnose für ADS-B-Abrufe, Routenfehler,
  Flugzeugdaten, CPA sowie normalen und effektiven Special-Type-Radius
- direkter Routendienst-Test ohne Cache mit frei eingebbarem Callsign
- Callsigns mit Präfix `GAF` werden als `German Airforce` erkannt
- eigenständiges responsives FlightWall-Dashboard unter `/display` mit
  Callsign, Airline, Flugzeugtyp, Route, Flugdaten, CPA und Blickrichtung;
  für iPhone, Tablet und Desktop optimiert
- interne ESP32-S3-Chiptemperatur in Statusseite und Status-API
- passwortgeschütztes Firmware-Update über das Webinterface
- passwortgeschützter OTA-Upload aus PlatformIO
- 2 Bit Farbtiefe mit drei Helligkeitsstufen und logarithmischer Lux-Regelung
- schwarzes Display während OTA-Flashzugriffen zur Unterdrückung sichtbarer Störungen
- konfigurierbare ADS-B- und Routen-Adressen mit Verbindungstest
- einzeln aktivierbare und frei sortierbare Seiten mit eigener Anzeigedauer
- optionale sanfte Seitenübergänge und Symbole für Special Types
- sichtbare OTA-Vorankündigung vor dem Abdunkeln
- bei jeder Helligkeitsstufe sichtbarer Betriebs-Pixel im Ruhezustand
- roter statt weißer Betriebs-Pixel bei fehlender FlightWall-Serververbindung
- erweiterte Diagnose mit Laufzeit, RAM, WLAN, Lux, Task-Stacks und Resetgrund
- Status-API und bestätigungspflichtiger Neustart über das Webinterface
- OTA-Fortschritt, Firmwareprüfung, verständliche Fehler und Versionsvergleich
- abwählbare Flughafennamen-Seite mit horizontalem Lauftext für lange Start- und Zielnamen
- Flughafennamen-Seite wird ohne Routendaten übersprungen und bleibt für einen vollständigen Lauftext sichtbar
- korrekte ASCII-Umschrift von `š` und `Š`, beispielsweise `Priština` als `Pristina`
- ASCII-Umschrift von `â`, `ā` und `ă`, beispielsweise `Coandă` als `Coanda`
- über das Webinterface start- und stoppbarer Displaytest
- konfigurierbare tägliche Nachtruhe mit NTP-Zeit und automatischer MEZ-/MESZ-Umschaltung
- frei sortier- und abwählbare Freitextseite mit einmaligem horizontalem Lauftext bis 128 Zeichen
- vollständiges Löschen beider Matrixpuffer und Rücksetzen der Laufzeit vor jeder Seitenaktivierung
- wählbare Kompaktansicht mit Flugnummer, Typ, Höhe, Entfernung, Blickrichtung, Route und CPA
- rote Flugnummer in der Kompaktansicht
- zenit- und entfernungsabhängige Blickrichtungen mit konfigurierbarer Standorthöhe und Hysterese
- zusätzliche Kompaktseite mit sofort dargestellten, getrennt scrollenden Flughafen-Langnamen
- Flugzeugtyp rechtsbündig und Special-Type-Symbol unmittelbar davor auf beiden Kompaktseiten
- Leerzeichen zwischen `CPA` und Entfernungswert auf der Kompaktseite
- Abfluganzeige `geht` einheitlich in Kleinschreibung
- dynamisches Flughafennamen-Layout mit außenbündigen Kurznamen und bedarfsgerechtem Lauftext
- aussagekräftige 14×7-Symbole auf beiden Kompaktseiten, einschließlich Luftschiff (`SHIP`)
- alle Typensymbole mit Bedeutung als zusätzliche Stufen im Displaytest
- rote, bei Bedarf scrollende Fluggesellschaft statt Flugnummer auf der Kompaktseite mit Flughäfen
- Kompaktseiten mit Entfernung vor Höhe und direkt folgendem Steig-/Sinkdreieck
- einheitlich kräftige 7×7-Blickrichtungspfeile auf allen Seiten
- Abfluganzeige `entfernt sich`, wenn die Zeile genügend Platz bietet, sonst `geht`
- Lauftexte der Kompaktseite mit Flughäfen scrollen nach Endpause schnell zurück und pausieren vor dem Seitenwechsel
- vollständige und rotationssymmetrische Pfeilspitzen für alle diagonalen Blickrichtungen
- platzabhängige Geschwindigkeitsanzeige `kmh`/`k` in der zweiten Zeile beider Kompaktseiten
- diagonale Pfeilspitzen mit exakt vier Pixeln langen, gleich großen Schenkeln
- Leerzeichen zwischen Höhe und Geschwindigkeit bei fehlendem Steig-/Sinkindikator, sofern Platz vorhanden
- Airline-Serverwert `UNKNOWN` wird als `Airline N/A` angezeigt

## 2.0.0 – 2026-09-25

- Dual-Core-Aufteilung für stabile Anzeige während blockierender Netzwerkzugriffe
- integriertes, mobil nutzbares Webinterface
- dauerhaft gespeicherte Display-, Radius- und Helligkeitseinstellungen
- BH1750-Automatik mit Glättung, Hysterese und manuellem Fallback
- interruptgestützte Tastererfassung
- FlightWall-Anzeige mit Richtungspfeilen, CPA, Flugroute und Sondertypen
- Höhe in Fuß und Cyan für Fluggesellschaften
- verbesserte WLAN-, DNS- und HTTP-Diagnose
