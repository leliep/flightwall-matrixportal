#!/usr/bin/env python3
"""Execute the production airline classifier and route matching for both targets."""
from pathlib import Path
import subprocess
import tempfile
root = Path(__file__).resolve().parents[1]
source = (root / 'src/main.cpp').read_text()
def function(text, signature):
    start = text.index(signature)
    return text[start:text.index('\n}\n', start) + 3]
function_code = function(source, 'String airlineCode(') + function(source, 'String resolvedAirlineCode(')
processor = (root / 'src/AircraftProcessor.cpp').read_text()
processor_code = function(processor, 'bool containsAny(') + function(processor, 'void detectSpecialTypes(')
route_source = (root / 'src/RouteClient.cpp').read_text()
cache_constants = '\n'.join(line for line in route_source.splitlines() if line.startswith('constexpr uint32_t ') and any(name in line for name in ['positiveTtl', 'adsbDbPositiveTtl', 'negativeTtl', 'specialTtl']))
cache_code = cache_constants + '\n' + function(route_source, 'bool shortLivedCallsign(') + function(route_source, 'uint32_t cacheTtl(')
start = source.index('    const String code = resolvedAirlineCode(selected.flight, currentRoute.airlineCode);')
publication = source[start:source.index('    next.type = selected.type;', start)]
code = r'''
#include <Arduino.h>
#include "CallsignClassifier.hpp"
#include "RouteCallsign.hpp"
#include "Aircraft.hpp"
#include "AirlineNames.hpp"
#include "AirportCoordinates.hpp"
#include "UnknownCodes.hpp"
#include <cassert>
#include <algorithm>
bool operator!=(const String& a, const String& b) { return !(a == b); }
''' + function_code + processor_code + cache_code + r'''
bool lookupOverrideAirline(const String& code, String& value) {
  if (code == "VAN") { value = "Caravan Air"; return true; }
  if (code == "GRI") { value = "Air Cargo Center"; return true; }
  return false;
}
bool lookupOverrideAirport(const String&, String&) { return false; }
bool lookupOverrideCoordinates(const String&, AirportCoordinates&) { return false; }
String specialTypeDisplayName(String text) { return text; }
struct Display { String airline, specialType; };
struct Route { String airlineCode; };
Display publish(const Aircraft& selected, const Route& currentRoute) {
  Display next;
''' + publication + r'''
  return next;
}
bool hasType(const Aircraft& aircraft, const char* type) {
  return std::find(aircraft.specialTypes.begin(), aircraft.specialTypes.end(), String(type)) != aircraft.specialTypes.end();
}
int main() {
  for (const char* text : {"UPP1088", "UPP0088", "UP-P1088", "OE-1234", "D-1234"}) {
    assert(isRegistrationCallsign(text));
    assert(airlineCode(text).isEmpty());
    assert(routeCallsignMatches(text, text));
  }
  for (const char* text : {"DLH072", "RYR20JX", "EZY91UM", "KEJ6480", "JAK123", "GAF123"})
    assert(!isRegistrationCallsign(text));
  assert(airlineCode("DLH072") == String("DLH"));
  assert(airlineCode("RYR20JX") == String("RYR"));
  assert(airlineCode("EZY91UM") == String("EZY"));
  assert(airlineCode("KEJ6480") == String("KEJ"));
  assert(airlineCode("JAK123") == String("JAK"));
  for (const char* text : {"PACK", "PACK01", "PACK11", "PACK99", "PACK1A"}) {
    assert(isGermanAirforceCallsign(text));
    assert(isMilitaryCallsign(text));
    assert(airlineCode(text) == String("GAF"));
  }
  for (const char* text : {"PAC123", "PAC01", "PAC1A", "PACX12", "PACKET12"}) {
    assert(!isGermanAirforceCallsign(text));
    assert(!isMilitaryCallsign(text));
    assert(airlineCode(text) == String("PAC"));
  }
  // Complete observed mission words, including formation suffixes.
  for (const char* text : {"VANTA", "VANTA0", "VANTA02", "VANTA02A", "VANTA123", "PACK1A", "BURRO01", "HAMMER21", "SMASH1", "CONAN01", "FALCON7", "THOR01", "VIRUS01"}) {
    assert(isGermanAirforceCallsign(text));
    assert(isMilitaryCallsign(text));
    assert(airlineCode(text) == String("GAF"));
    assert(resolvedAirlineCode(text, "VAN") == String("GAF"));
    Aircraft aircraft; aircraft.flight = text; aircraft.airline = "Wrong civil provider";
    detectSpecialTypes(aircraft);
    assert(hasType(aircraft, "German Airforce") && !hasType(aircraft, "military"));
    Route route; route.airlineCode = "VAN";
    assert(publish(aircraft, route).airline == String("German Airforce"));
    assert(unknownAirlineCount() == 0);
    assert(shortLivedCallsign(text) && cacheTtl(text, true, "adsbdb") == 1800);
  }
  for (const char* text : {"GRIFN", "GRIFN05", "GRIFN29", "GRIFN1A", "SONIC1", "FELON31"}) {
    assert(!isGermanAirforceCallsign(text));
    assert(isMilitaryCallsign(text) && airlineCode(text).isEmpty());
    assert(resolvedAirlineCode(text, "GRI").isEmpty());
    Aircraft aircraft; aircraft.flight = text; aircraft.airline = "Wrong civil provider";
    detectSpecialTypes(aircraft);
    assert(hasType(aircraft, "military") && !hasType(aircraft, "German Airforce"));
    Route route; route.airlineCode = "GRI";
    assert(publish(aircraft, route).airline == String("Military"));
    assert(unknownAirlineCount() == 0);
    assert(shortLivedCallsign(text) && cacheTtl(text, true, "adsb.im") == 1800);
  }
  // Civil-protection mission overrides stale airline/route data and broad military flags.
  for (const char* text : {"MILAN7M", "MILAN78", "MILAN7A", "MILAN1", "MILAN01A"}) {
    assert(isSecuriteCivileCallsign(text));
    assert(!isMilitaryCallsign(text) && !isGermanAirforceCallsign(text));
    assert(airlineCode(text) == String("FRU"));
    assert(resolvedAirlineCode(text, "MIL") == String("FRU"));
    for (unsigned flags : {0U, 1U}) {
      Aircraft aircraft; aircraft.flight = text; aircraft.dbFlags = flags;
      aircraft.type = "DH8D"; aircraft.airline = "Wrong military operator";
      detectSpecialTypes(aircraft);
      assert(hasType(aircraft, "government") && !hasType(aircraft, "military"));
      Route route; route.airlineCode = "MIL";
      assert(publish(aircraft, route).airline == String("SECURITE CIVILE FRANCAISE"));
      assert(unknownAirlineCount() == 0);
    }
    assert(shortLivedCallsign(text) && cacheTtl(text, true, "adsb.im") == 1800);
    assert(cacheTtl(text, true, "adsbdb") == 1800);
  }
  for (const char* text : {"MIL", "MIL123", "MILAN", "MILANO1", "MILANA7", "MILAN-7", "MILAN7?", "MILAN7-", "MILANES1"}) {
    assert(!isSecuriteCivileCallsign(text));
    assert(airlineCode(text) != String("FRU"));
    assert(!shortLivedCallsign(text));
  }
  Aircraft unrelated; unrelated.flight = "MIL123"; unrelated.dbFlags = 1U;
  detectSpecialTypes(unrelated);
  assert(hasType(unrelated, "military") && !hasType(unrelated, "government"));
  // Prefix collisions stay civil; do not turn all VAN/GRI flights military.
  for (const char* text : {"VAN123", "VANTAGE1", "VANTAX02", "VANT02", "GRI123", "GRIFNEX1", "GRIFNA01", "PAC123", "PACKET12", "SONICA12", "FELONIA1", "FALCONIA", "BURROW12", "HAMMERED", "THORAX12", "VIRUSES1"}) {
    assert(!isGermanAirforceCallsign(text));
    assert(!isMilitaryCallsign(text));
    assert(!shortLivedCallsign(text));
    assert(cacheTtl(text, true, "adsbdb") == 21600);
  }
  assert(airlineCode("VAN123") == String("VAN"));
  assert(airlineCode("GRI123") == String("GRI"));
  for (const char* text : {"VANTA-1", "VANTA1?", "GRIFN1-", "GRIFN1?"}) {
    assert(!isGermanAirforceCallsign(text) && !isMilitaryCallsign(text));
  }
  assert(resolvedAirlineCode("DLH072", "VAN") == String("DLH"));
  assert(resolvedAirlineCode("UPP1088", "  tjd ") == String("TJD"));
  assert(resolvedAirlineCode("N123AB", " UNKNOWN ").isEmpty());
  Aircraft civil; civil.flight = "VAN123"; detectSpecialTypes(civil);
  Route route; route.airlineCode = "GAF";
  assert(!hasType(civil, "German Airforce") && !hasType(civil, "military"));
  assert(publish(civil, route).airline == String("Caravan Air"));
  civil.flight = "GRI123"; assert(publish(civil, route).airline == String("Air Cargo Center"));
  assert(unknownAirlineCount() == 0);
  civil.flight = "ZZZ123"; route.airlineCode = "VAN";
  assert(publish(civil, route).airline == String("ZZZ"));
  assert(unknownAirlineCount() == 1 && unknownAirlineAt(0) == String("ZZZ"));
  assert(airlineDisplayName("DJT") == String("DREAMJET"));
  assert(airlineCode("VADER1") == String("GAF"));
  assert(airlineCode("SONIC1").isEmpty());
  assert(airlineCode("N123AB").isEmpty());
  assert(airlineCode("DABCD").isEmpty());
  for (const char* text : {"", "UPP", "UPP108", "UPP108A", "UP-", "-ABC", "ABC-", "AB-C?"})
    assert(!isRegistrationCallsign(text));
  assert(routeCallsignMatches("DLH072", "DLH72"));
  assert(!routeCallsignMatches("UPP0088", "UPP88"));
  assert(!routeCallsignMatches("UPP1088", "UPP01088"));
}
'''
with tempfile.TemporaryDirectory(prefix='flightwall-callsigns-') as folder:
    # Extend only the host Arduino boundary, not the production classifier.
    adapter = (root / 'tools/test_support/Arduino.h').read_text().replace(
        '  int indexOf(char value',
        '  int indexOf(const char* text) const { auto p=value_.find(text); return p==std::string::npos ? -1 : static_cast<int>(p); }\n  int indexOf(char value')
    (Path(folder) / 'Arduino.h').write_text(adapter)
    cpp = Path(folder) / 'test.cpp'
    cpp.write_text(code)
    for variant, height in ((0, 32), (1, 32), (1, 64)):
        binary = Path(folder) / ('test-' + str(variant) + '-' + str(height))
        subprocess.run(['c++', '-std=c++11', '-Wall', '-Wextra', '-pedantic',
                        '-fsanitize=address,undefined', '-DFLIGHTWALL_HAS_MATRIX=' + str(variant),
                        '-DFLIGHTWALL_MATRIX_HEIGHT=' + str(height), '-I' + folder,
                        '-I' + str(root / 'tools/test_support'), '-I' + str(root / 'include'),
                        str(cpp),
                        *[str(root / 'src' / name) for name in ['UnknownCodes.cpp', 'AirlineNames.generated.cpp', 'AirportNames.generated.cpp', 'AirportCoordinates.generated.cpp']],
                        '-o', str(binary)], check=True)
        subprocess.run([str(binary)], check=True)
    binary = Path(folder) / 'routes'
    subprocess.run(['c++', '-std=c++11', '-Wall', '-Wextra', '-pedantic',
                    '-fsanitize=address,undefined', '-I' + str(root / 'include'),
                    str(root / 'tools/test_route_callsign.cpp'), '-o', str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
print('Military/civil boundaries, actual Special Types/display/unknown-code recording, route fallback/TTL and registration matching passed for all three variants')
