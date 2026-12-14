# Konfigurationsdialoge: Prüfung und Korrekturen .106

Geprüfter Ausgangsstand: `.105`. Korrektur: `.106`, 14. Dezember 2026.

## Gefundene Fehler

1. **Ruheanzeige springt zurück.** Ein nativer Auswahlwechsel löst zuerst
   `input`, danach `change` aus. Die allgemeine Aktualisierung am Formular
   setzte die Hilfsauswahl beim ersten Ereignis aus den noch alten Flags
   zurück. Der anschließende Listener übernahm deshalb den alten Wert.
   Die Auswahl aktualisiert nun die gespeicherten Formularfelder bereits bei
   `input`; `change` wird weiterhin unterstützt. Betroffen waren beide
   Matrixgrößen. Die bisherigen Tests hatten nur `change` ausgelöst.
2. **Profilname geht bei einem Schreibfehler verloren.** Die Aktualisierung der
   Profilliste ersetzte den eingegebenen Namen durch den bisherigen Namen.
   Nach einem Fehler bleibt jetzt der Entwurf erhalten.
3. **Teiländerungen trotz abgewiesenem Speichern.** Bei ungültigen WLAN- oder
   OTA-Zugangsdaten meldete der Handler einen Fehler, nachdem andere Werte
   bereits geschrieben worden waren. Die Zugangsprüfung erfolgt nun vor
   sämtlichen Laufzeit- und NVS-Änderungen. Reproduziert wurde unter anderem
   eine Radiusänderung trotz leerer, abgewiesener SSID.

4. **Ungültige Dienstadressen scheinbar gespeichert.** Nicht unterstützte
   Protokolle in ADS-B-/Routen-Adressen sowie Protokoll-/Portangaben im
   MQTT-Hostfeld wurden bisher still ignoriert. Diese Angaben führen jetzt
   vor der Übernahme zu einer verständlichen Fehlermeldung. Leere optionale
   Adressfelder behalten ihre bisherige Semantik.

## Prüfumfang

| Bereich | Geprüft |
| --- | --- |
| Navigation und Übersicht | Sieben Bereiche, Entwurf beim Bereichswechsel, alle benannten Originalfelder erhalten, keine doppelten Felder |
| Ruheanzeige | Alle 25 Übergangspaare der fünf Modi; `input` vor `change`, nur `change`, echte vertrauenswürdige Tastaturereignisse an der nativen HTML-Auswahlliste im Browser; abhängig sichtbare Weihnachtsoptionen |
| Matrixoptionen | Alle gewöhnlichen Checkboxen und Auswahlwerte nach beiden Ereignissen; Seitenreihenfolge, Seitenlaufzeiten, Orientierung, Helligkeit und Radarwerte im echten Speicherrundlauf |
| Standort | Erstellen, Wechseln, Flughafen-Vorlage, Bearbeiten, Löschen, 16er-Grenze, Zahlen einschließlich 0, Formular-Synchronisierung, Schutz anderer Felder |
| Betriebsprofile | Anlegen, Laden, Umbenennen, Überschreiben, Löschen, 8er-Grenze, geschützte Zugangsfelder, Fehleranzeige und Erhalt des Profilnamens |
| Daten, MQTT und Netzwerk | Formularwerte, Topics, Port, Quellenwahl, Radius und Höhe durch echte Speicher- und Ladelogik; Zugangsdaten bleiben bei leeren Passwortfeldern erhalten |
| WLAN-Suche | Erfolgsantwort, Auswahl eines offenen Netzes, Fehlertext, erneute Freigabe des Suchknopfs; kein Speichern beim Suchen |
| Tests | Alle vorhandenen Verbindungstest-/Anzeige-/Notfallknöpfe im isolierten Browser; kein Konfigurationsspeichern, Schutz vor parallelen Tests, 202-Polling, isolierte Ergebnisanzeige |
| Fehler und Wartung | Verstecktes ungültiges Feld öffnet den Bereich; Serverfehler erhält den Entwurf; Abbruch von Verwerfen, Neustart-Rückfrage und Wiederherstellung; fehlende Sicherungsdatei, abgewiesener und erfolgreich bestätigter Restore-Auftrag (simulierte Antwort) |
| Speichern und Verwerfen | Tatsächliche lokale HTTP-POSTs, echte C++-Übernahme, echter NVS-Ladeabschnitt mit simuliertem NVS, Seitenneuladen für alle Ruhemodi, Verwerfen lädt gespeicherte Werte |
| Darstellung | Drei Formularvarianten mit Desktop-Viewport 1440 und emuliertem Handy-Viewport 390 Pixel; keine horizontale Überbreite |

Die erweiterten Hosttests für die tatsächliche Einstellungsübernahme und das
Einlesen laufen für alle drei Builds mit Speicher-/UB-Prüfung auch in CI.
Die lokalen Browserprüfungen benötigen Node 22, Chrome, anonymisierte
Formular-Fixtures und generierte Profilmetadaten; Aufrufe siehe
[PLATFORMIO.md](../PLATFORMIO.md#dialog--und-speicherrundlauf-ab-106).

## Grenzen und Gerätezustand

Die Browsertests verwenden anonymisierte Originalformulare und tatsächliche
Dialogskripte. Verbindungstests, WLAN-Suchergebnisse und Restore-Antworten
werden lokal simuliert. Der zusätzliche Speichertest führt dagegen die echte
C++-Übernahme und den echten NVS-Ladeabschnitt aus; nur Hardware, RTOS und NVS
sind Testgrenzen. Das ist keine Aussage über einen erfolgten Flash-Schreibtest
auf einem ESP32 oder über die tatsächliche Verfügbarkeit externer Dienste.

Es erfolgten keine Konfigurationsänderungen, Profiländerungen, Lookup-Uploads,
Neustarts oder OTA-Installationen auf den vier Controllern. Firmware-Upload und
erfolgreiche Wiederherstellung auf Hardware wurden deshalb nicht ausgeführt.
Die vorhandenen separaten Hosttests für Sicherungsformate, Lookup-Tabellen,
Netzwerkjobs und Sicherheitsgrenzen bleiben Bestandteil der Regression.

Vor der Änderung wurden die Code-Listen aller vier Controller gelesen und
Konfigurationen einschließlich Profilen sowie Lookup-Ergänzungen privat
gesichert. Der gemeldete Präfix **GRI** gehört in den beobachteten Einträgen
zu **GRIFN05/GRIFN29**, die als militärisch erfasst wurden. Eine automatische
Zuordnung zum zivilen ICAO-Betreiber GRI wäre daher irreführend; dieser
Klärungspunkt bleibt offen. Es wurde kein falscher Lookup ergänzt.

Während der abschließenden Leseprüfung kam auf allen vier Controllern **GAM**
hinzu. Die [FAA-Codetabelle](https://www.faa.gov/air_traffic/publications/atpubs/cnt_html/chap3_section_3.html)
führt dafür **GERMAN ARMY**. Diese neu erkannte Ergänzung ist noch nicht
hochgeladen oder in die Lookup-Quellen übernommen. Vor einer späteren
Installation sind die Codes erneut zu prüfen und neue bestätigte Einträge
mit den Projektwerkzeugen zu übernehmen.


## Nachtrag .107: Setup und automatisch ausgefüllte WLAN-Daten

Der anschließend gemeldete deaktivierte Speicherknopf im Einrichtungsmodus
wurde lokal für Browser-Autofill reproduziert: Der ursprüngliche Vergleich
nahm bereits automatisch ausgefüllte Werte als gespeicherten Ausgangszustand.
Die Änderungserkennung verwendet für WLAN/OTA nun die HTML-Vorgaben des
Servers. Speichern bleibt auch ohne erkanntes Eingabeereignis möglich.
Die Einschränkung wurde lokal nachgestellt; die genaue Ursache des auf dem
Gerät gemeldeten Falls ist damit allein noch nicht bewiesen.

Zusätzlich wird eine verweigerte History-API abgefangen, damit ein
WLAN-Anmeldefenster die Initialisierung nicht wegen der Bereichs-URL abbricht.
Der neue Browserregressionstest prüft fünf Szenarien auf drei Varianten in
zwei Viewports, einschließlich tatsächlichem POST und Neustart-Rückfrage.

GAM wurde inzwischen mit dem vorhandenen Generator in die Lookup-Quelle und
C++-Tabelle integriert; siehe [Quellenprüfung](../data/lookup_review.2026-12-14-GAM.json).
Der offene militärische Rufzeichenpräfix GRI wird weiterhin nicht pauschal
einer zivilen Airline zugewiesen.


## Nachtrag .108: Bestätigung im Captive-WLAN-Fenster

Der Gerätevergleich bestätigte anschließend: Manuelle Eingabe und Speichern
funktionieren in normalem Safari mit `.106`, im Captive-WLAN-Fenster blieben
die Einstellungen dagegen nicht dauerhaft erhalten. Unterdrückte native
Bestätigungen sind dabei ein möglicher Abbruchpunkt vor dem POST.
Die Konfigurationsseite verwendet deshalb eigene HTML-Bestätigungen für
Neustart, Verwerfen, Standort-/Betriebsprofilaktionen und Restore.

Die Regression sperrt `window.confirm()` vollständig und prüft tatsächliche
DOM-Klicks, Escape, Fokusführung, Abbruch, parallele Anfragen und Wiederholung.
Normales Speichern, Fehler und Neuladen bleiben separat mit der tatsächlichen
C++-Speicherlogik geprüft. Eine Bestätigung auf einem realen Captive-Gerät
wird durch diese simulierte Browsereinschränkung nicht ersetzt.
