#!/usr/bin/env python3
"""Verify the integrated common package against the real C++ tables without overrides."""
import json,subprocess,tempfile
from pathlib import Path
root=Path(__file__).resolve().parents[1]
package=json.loads((root/'data/lookup_integrated.2026-12-09.json').read_text())
assert package['version']=='2026-12-09-common-KGL-EBB-TUA'
assert len(package['airports'])==35 and len(package['airlines'])==47
names=json.loads((root/'data/airport_names.de.json').read_text())
coords=json.loads((root/'data/airport_coordinates.json').read_text())
airlines=json.loads((root/'data/airline_names.de.json').read_text())
code=r'''
#include "AirportNames.hpp"
#include "AirlineNames.hpp"
#include "AirportCoordinates.hpp"
#include <cassert>
#include <cmath>
bool overrides=false;
bool lookupOverrideAirport(const String&,String& result){if(!overrides)return false;result="airport override";return true;}
bool lookupOverrideAirline(const String&,String& result){if(!overrides)return false;result="airline override";return true;}
bool lookupOverrideCoordinates(const String&,AirportCoordinates& result){if(!overrides)return false;result.latitude=12;result.longitude=34;result.elevationFt=56;result.hasElevation=true;return true;}
int main(){
 AirportCoordinates point;
 assert(airlineDisplayName("GAM")==String("German Army"));
'''
for entry in package['airports']:
 c=entry['code'];assert names[c]==entry['name']
 expected={k:entry[k] for k in ['latitude','longitude','elevation_ft']}
 if c=='DUS':
  assert coords[c]['latitude']==51.289501 and expected['latitude']==51.2895
  expected['latitude']=51.289501
 assert coords[c]==expected,(c,coords[c],expected)
 code+=' assert(airportDisplayName('+json.dumps(c)+')==String('+json.dumps(entry['name'],ensure_ascii=False)+'));\n'
 code+=' assert(airportCoordinates('+json.dumps(c)+',point));\n'
 code+=f" assert(std::fabs(point.latitude-({expected['latitude']}))<=0.00000051&&std::fabs(point.longitude-({expected['longitude']}))<=0.00000051);\n"
 if expected['elevation_ft'] is None:code+=' assert(!point.hasElevation);\n'
 else:code+=f" assert(point.hasElevation&&point.elevationFt=={expected['elevation_ft']});\n"
for entry in package['airlines']:
 assert airlines[entry['code']]==entry['name']
 code+=' assert(airlineDisplayName('+json.dumps(entry['code'])+')==String('+json.dumps(entry['name'],ensure_ascii=False)+'));\n'
# Verify the newly researched airport/operator entries against actual tables.
review_entries=[]
for filename in ['lookup_review.2026-12-27-FDF-KHOP.json','lookup_review.2026-12-26-WUX-URC-SIR-EUL-FSE.json','lookup_review.2026-12-15-LKO-IDR-DJT.json','lookup_review.2026-12-15-BNA-ESU-CXB-OCO.json','lookup_review.2026-12-15-FRU-MILAN.json','lookup_review.2026-12-16-AIA-ABY-EVE-AGI.json','lookup_review.2026-12-18-CJB-AVB-SVN-EDTY-FSF.json','lookup_review.2026-12-18-VCG.json','lookup_review.2026-12-18-WET.json','lookup_review.2026-12-19-MTN-EEEI.json','lookup_review.2026-12-19-BEL-AJA-NRK.json','lookup_review.2026-12-20-UAB-FTY.json','lookup_review.2026-12-21-LKCV-ELJ.json','lookup_review.2026-12-23-TRD-GRK-ZAZ-VCP-EAF-XGO-AWS.json','lookup_review.2026-12-23-PBI-KKN-BFX.json']:
 review_entries.extend(json.loads((root/'data'/filename).read_text())['entries'])
for item in review_entries:
 row=item['entry'];c=row['code']
 if 'latitude' in row:
  assert names[c]==row['name'] and coords[c]=={k:row[k]for k in ['latitude','longitude','elevation_ft']}
  code+=' assert(airportDisplayName('+json.dumps(c)+')==String('+json.dumps(row['name'])+'));\n'
  code+=' assert(airportCoordinates('+json.dumps(c)+',point));\n'
  code+=f" assert(std::fabs(point.latitude-({row['latitude']}))<=0.00000051&&std::fabs(point.longitude-({row['longitude']}))<=0.00000051&&point.hasElevation&&point.elevationFt=={row['elevation_ft']});\n"
 else:
  assert airlines[c]==row['name']
  code+=' assert(airlineDisplayName('+json.dumps(c)+')==String('+json.dumps(row['name'])+'));\n'
code+=f' assert(airportCoordinateCount()=={len(coords)});\n'
code+=r'''
 assert(airportDisplayName("NO_SUCH_CODE").isEmpty());
 assert(airlineDisplayName("NO_SUCH_CODE").isEmpty());
 assert(!airportCoordinates("NO_SUCH_CODE",point));
 // The integration must not disable later manual extensions or their priority.
 overrides=true;
 assert(airportDisplayName("DUS")==String("airport override"));
 assert(airlineDisplayName("DLH")==String("airline override"));
 assert(airportCoordinates("DUS",point)&&point.latitude==12&&point.longitude==34&&point.hasElevation&&point.elevationFt==56);
}
'''
with tempfile.TemporaryDirectory(prefix='flightwall-builtin-lookup-') as d:
 p=Path(d);(p/'test.cpp').write_text(code)
 subprocess.run(['c++','-std=c++11','-Wall','-Wextra','-pedantic','-fsanitize=address,undefined','-I'+str(root/'tools/test_support'),'-I'+str(root/'include'),str(p/'test.cpp'),*[str(root/'src'/f) for f in ['AirportNames.generated.cpp','AirportCoordinates.generated.cpp','AirlineNames.generated.cpp']],'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
print('Integrated lookups: all 35 airports/coordinates/elevations and 47 airlines resolved from real built-ins with overrides absent; reviewed DUS precision, new LKO/IDR/BNA/ESU coordinates and DJT/CXB/OCO/STE, and later override priority passed')
