#pragma once
#include "CrashRecord.hpp"
#include "TemporaryPsram.hpp"

namespace CrashDiagnostics {
void initialize(const char* firmware, const char* variant);
void sample(const Snapshot& snapshot);
bool available();
bool durable();
const Record& latest();
const char* reason();
PsramBuffer json(bool details);
} // namespace CrashDiagnostics
