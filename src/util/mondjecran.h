#pragma once

#include <algorithm>

namespace mondj {

/// DDJ-1000BOX (24 dec.) : la skin est faite pour un ecran de 1920 x 1080. Sur une TV 4K, Windows
/// grossit souvent tout a 300 % : il reste l'equivalent de 1280 x 720 et les panneaux debordent.
/// Rend le facteur a ajouter a celui de Windows pour retrouver la place d'un 1080p.
///
/// physical : pixels de l'ecran ; logical : taille vue par un programme agrandi par Windows.
inline double screenFactor(int physicalWidth, int logicalWidth, int logicalHeight) {
    if (physicalWidth <= 0 || logicalWidth <= 0 || logicalHeight <= 0) {
        return 1.0;
    }
    const double fit = std::min(logicalWidth / 1920.0, logicalHeight / 1080.0);
    // Un portable ou un ecran 1080p a 125 % (1536 x 864) reste comme avant.
    constexpr double kTooSmall = 0.79;
    if (fit >= kTooSmall) {
        return 1.0;
    }
    // Jamais plus petit que les pixels de l'ecran : Qt dessine mal sous 100 %.
    const double windowsScale = static_cast<double>(physicalWidth) / logicalWidth;
    return std::min(1.0, std::max(fit, 1.0 / windowsScale));
}

} // namespace mondj
