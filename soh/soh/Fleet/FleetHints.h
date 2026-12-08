#pragma once

#include <nlohmann/json.hpp>

// Reads the prepared seed, so it runs after the seed dump of the same attempt.
nlohmann::json FleetHints_DumpHintData();
// Runs once the combined save's items are placed: the seed's own texts replace what this game finds alone.
void FleetHints_Apply(const nlohmann::json& seed);
