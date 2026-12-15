#pragma once

#include <Arduino.h>
#include "RegistrationCallsign.hpp"

// Feeds and route clients pass trimmed, uppercase callsigns. Tactical words
// are matched in full; a suffix starts with a digit and contains only A-Z/0-9.
// This keeps VAN123 / VANTAGE1 separate from the observed VANTA02 mission.
inline bool matchesMilitaryMissionCallsign(const String& callsign, const char* word) {
  if (!callsign.startsWith(word)) return false;
  const size_t length = std::strlen(word);
  if (callsign.length() == length) return true;
  if (callsign[length] < '0' || callsign[length] > '9') return false;
  for (size_t i = length + 1; i < callsign.length(); ++i) {
    const char c = callsign[i];
    if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z'))) return false;
  }
  return true;
}

// MILAN is the operational callsign of French civil-protection Dash aircraft.
// Require a mission suffix: MIL / MILANO / MILAN alone are not operator codes.
inline bool isSecuriteCivileCallsign(const String& callsign) {
  return callsign.length() > 5 && matchesMilitaryMissionCallsign(callsign, "MILAN");
}

inline bool isGermanAirforceCallsign(const String& callsign) {
  // Standard and already observed abbreviated Luftwaffe prefixes.
  if (callsign.startsWith("GAF") || callsign.startsWith("VAD") ||
      callsign.startsWith("SHO")) {
    return true;
  }
  // PACK and VANTA are observed Luftwaffe mission codewords, not PAC/VAN.
  static const char* const tacticalCallsigns[] = {
      "PACK", "VANTA", "BURRO", "HAMMER", "SMASH", "VADER",
      "CONAN", "FALCON", "THOR", "VIRUS"};
  for (const char* word : tacticalCallsigns) {
    if (matchesMilitaryMissionCallsign(callsign, word)) return true;
  }
  return false;
}

inline bool isMilitaryCallsign(const String& callsign) {
  // Observed GRIFN05/29 are military missions. Do not assign civil GRI.
  return isGermanAirforceCallsign(callsign) ||
         matchesMilitaryMissionCallsign(callsign, "GRIFN") ||
         matchesMilitaryMissionCallsign(callsign, "SONIC") ||
         matchesMilitaryMissionCallsign(callsign, "FELON") ||
         callsign.startsWith("IAM");
}
