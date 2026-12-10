# Integration der Lookup-Ergänzungen vom 10. Dezember 2026

Gemeinsame Lookup-Version: `2026-12-09-common-KGL-EBB-TUA`. Die vier vor der Änderung gelesenen Controllerbestände waren identisch; ihre Code-Listen waren leer und alle Überlaufzähler standen auf 0.

Referenzbestand: [`lookup_integrated.2026-12-09.json`](../data/lookup_integrated.2026-12-09.json) mit 35 Airports und 47 Airlines. SHA-256: `d00456a49b56400fe360d2873226dbe2286436352daf5ea737a823b91ad6c2a3`.

## Airports

Neu in die Quelldateien übernommen (30): ABV, ADW, ALG, ANU, BFI, BGR, CPT, CRK, DMM, EBB, EBBL, JAX, JNB, KGL, KHN, KSF, KUT, LWR, LYN, MHZ, NNG, PHX, QRO, RMU, SHE, SOP, VGO, WRI, WVN, YYT.

Bereits identisch vorhanden (5): DUS, EDLD, INV, TKU, XIY.

## Airlines

Neu in die Quelldateien übernommen (36): ADB, AEA, AEH, BCY, BFD, BID, BKI, BNI, BRO, CAZ, CBJ, CHR, CSC, DFC, EDC, EPI, FAF, FTL, FYC, IGA, JTH, LNX, NUM, PEV, PGQ, PJV, RMB, ROG, TMF, TOP, TUA, TWY, TYJ, WCG, WGN, WIN.

Bereits identisch vorhanden (11): ATA, DLH, ELG, FXT, IFA, JCO, LEA, MTL, SSG, TGZ, VAL.

## Koordinatenabgleich

Nur DUS hatte eine Rundungsabweichung: Lookup-Breitengrad 51.2895 gegenüber 51.289501 im Quellbestand (etwa 0,111 m). Der präzisere vorhandene Wert bleibt erhalten; Längengrad und Höhe sind identisch. Keine abweichenden Airport- oder Airlinenamen.

Alle Airport-Koordinaten und Höhen sind in `data/airport_coordinates.json` übernommen beziehungsweise erhalten. Die drei C++-Tabellen werden ausschließlich mit den vorhandenen Generatoren erzeugt.

Die Referenzdatei dient dem Regressionstest ohne aktive Lookup-Ergänzungen. Laufzeitquelle der eingebauten Tabellen bleiben die drei namens- und koordinatenbezogenen JSON-Quelldateien.

Konfigurationen und Lookup-Dateien auf den Controllern bleiben unverändert. Die Upload-Funktion und der Vorrang externer Ergänzungen bleiben bestehen; Duplikate werden nicht automatisch gelöscht. Kein OTA und kein Neustart.
