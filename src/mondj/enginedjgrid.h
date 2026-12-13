#pragma once

#include <QString>
#include <optional>

// DDJ-1000BOX : lecture des beatgrids analysees par Engine DJ (Denon), en lecture seule.
// Base : <Musique>/Engine Library/Database2/m.db (table Track + PerformanceData.beatData).
namespace mondj {

struct EngineDjGrid {
    double bpm = 0.0;
    double firstBeatSec = 0.0; // premier temps >= 0
};

// Grille d'Engine DJ pour ce fichier, ou rien (pas dans Engine, pas analysee, base absente).
std::optional<EngineDjGrid> engineDjGridFor(const QString& location);

} // namespace mondj
