#pragma once

#include <QSqlDatabase>
#include <functional>
#include <optional>

#include "preferences/usersettings.h"

// DDJ-1000BOX : les MP3 sont maintenant lus comme Virtual DJ et Engine DJ (gapless),
// sans le silence de l encodeur et sans jeter la 1re trame de musique. L ancien lecteur
// decalait tout de ~25 ms. Les donnees creees avec l ancien lecteur (grilles calculees par
// Mixxx ou corrigees a la main, hot cues, CUE, sections, waveforms) sont recalees UNE fois
// au demarrage, du decalage mesure fichier par fichier entre les deux lecteurs.
namespace mondj {

// Decalage (en images) entre l'ancien lecteur MAD et FFmpeg : ce qui etait a l'image f
// avec MAD est a l'image f - decalage avec FFmpeg. Rien si on ne peut pas le mesurer.
std::optional<int> mesurerDecalageMp3(const QString& location);

// A faire une seule fois (fichier temoin dans le dossier des reglages).
void recalerMp3UneFois(UserSettingsPointer pConfig,
        QSqlDatabase db,
        const std::function<void(int fait, int total)>& progres);

} // namespace mondj
