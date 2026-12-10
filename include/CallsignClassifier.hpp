#pragma once

#include <Arduino.h>
#include "RegistrationCallsign.hpp"

inline bool isGermanAirforceCallsign(const String& callsign) {
  // Standard and already observed abbreviated Luftwaffe prefixes.
  if (callsign.startsWith("GAF") || callsign.startsWith("VAD") ||
      callsign.startsWith("SHO")) {
    return true;
  }

  // PACK is a Luftwaffe mission codeword, not the civil operator PAC.
  // Require the full word plus a numeric mission suffix (or the bare word),
  // so longer unrelated callsigns such as PACKET do not become Luftwaffe.
  if (callsign.startsWith("PACK") &&
      (callsign.length() == 4 || isDigit(callsign[4]))) return true;

  // Tactical formation and mission callsigns. Match the complete codeword
  // to avoid confusing civil ICAO operator codes such as HAM and BUR.
  static const char* const tacticalCallsigns[] = {
      "BURRO", "HAMMER", "SMASH", "VADER",
      "CONAN", "FALCON", "THOR", "VIRUS"};
  for (const char* prefix : tacticalCallsigns) {
    if (callsign.startsWith(prefix)) return true;
  }
  return false;
}

inline bool isMilitaryCallsign(const String& callsign) {
  // SONIC and FELON are military mission callsigns. Match the complete
  // codewords so the unrelated civil ICAO operator prefixes SON and FEL
  // remain available.
  return isGermanAirforceCallsign(callsign) || callsign.startsWith("SONIC") ||
         callsign.startsWith("FELON") || callsign.startsWith("IAM");
}
