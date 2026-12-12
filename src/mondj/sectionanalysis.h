#pragma once

// DDJ-1000BOX : analyse des phrases et des sections d'une chanson.
// Portage C++ (sans dependance) du banc d'essai Python (mondj/banc-essai/analyse.py).
// Entree : signal mono a 22050 Hz. Sortie : grille des temps (tempo variable possible),
// temps forts (mesures irregulieres detectees), sections etiquetees.

#include <string>
#include <vector>

namespace mondj {

struct TempoSegment {
    double startSec = 0.0;
    double bpm = 0.0;
    int beats = 0;
    double residueMs = 0.0;
};

struct IrregularBar {
    double timeSec = 0.0;
    int beats = 0;
    double confidence = 0.0;
};

struct Section {
    double startSec = 0.0;
    double endSec = 0.0;
    int bars = 0;
    std::string label; // Intro, Groove, Buildup, Drop, Break, Outro
    std::vector<double> phrases; // frontieres de phrases internes (s)
    // ajoutee ou retypee a la main : ne fusionne jamais avec une voisine du meme type
    bool separate = false;
};

struct SectionAnalysis {
    double durationSec = 0.0;
    bool freeTempo = false;
    std::vector<double> beats;     // s
    std::vector<double> downbeats; // s
    std::vector<TempoSegment> tempo;
    std::vector<IrregularBar> irregular;
    std::vector<Section> sections;
};

constexpr double kAnalysisSampleRate = 22050.0;
constexpr int kSectionAnalysisVersion = 2;

SectionAnalysis analyzeSections(const std::vector<float>& mono22050);

// JSON (sans dependance) pour le stockage et le banc d'essai
std::string toJson(const SectionAnalysis& a, bool edited = false);

} // namespace mondj
