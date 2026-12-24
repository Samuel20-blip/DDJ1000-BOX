#pragma once

// DDJ-1000BOX : horloge partagee par l'ENIGMA JET, les MOBIUS et le PHASER du Beat FX (C++ pur).

#include <algorithm>
#include <cmath>

namespace mondjfx {

// Horloge d'un mouvement cale sur la musique.
// (24 dec. 0 h 52 : « si je passe de 4 a 8 temps pendant qu'il joue, il doit CONTINUER » ;
// 1 h 22 : « qu'il suive parfaitement le beat »). Le depart est le temps le plus proche du ON, et
// tous les cycles finissent a un multiple du BEAT compte depuis la. Quand le BEAT change, le
// mouvement continue d'ou il est rendu et sa vitesse s'ajuste pour finir PILE sur ce multiple.
struct CycleClock {
    double count = 0.0; // cycles faits ; la fraction est la position dans le mouvement
    double beats = -1.0;
    double origin = 0.0;
    double fromPos = 0.0, fromCount = 0.0, toPos = 0.0, toCount = 0.0; // raccord en cours
    void restart() {
        beats = -1.0;
    }
    double next(double pos, double newBeats, double framesPerBeat, bool moving) {
        if (beats < 0) {
            beats = newBeats;
            origin = std::round(pos);
            toPos = origin;
            toCount = 0.0;
            fromPos = toPos - 1.0e9;
            fromCount = toCount - 1.0e9 / beats;
            count = (pos - origin) / beats;
            return count;
        }
        if (beats != newBeats) {
            beats = newBeats;
            fromPos = pos;
            fromCount = count;
            const double endCount = std::floor(count) + 1.0;
            const double endPos = origin + beats * (std::floor((pos - origin) / beats) + 1.0);
            double best = 1.0e9;
            for (int k = 0; k < 3; ++k) {
                for (int n = 0; n < 3; ++n) {
                    const double time = std::max(1.0e-3, endPos + n * beats - pos);
                    const double rate = std::max(1.0e-3, endCount + k - count) * beats / time;
                    // la vitesse la plus proche de la normale, et le plus tot possible
                    const double cost = std::abs(std::log(rate)) + 0.12 * (k + n);
                    if (cost < best) {
                        best = cost;
                        toPos = endPos + n * beats;
                        toCount = endCount + k;
                    }
                }
            }
        }
        const bool joining = pos < toPos && fromPos > toPos - 1.0e8;
        const double rate = joining
                ? (toCount - fromCount) / std::max(1.0e-3, toPos - fromPos)
                : 1.0 / beats;
        double step = rate / framesPerBeat;
        if (moving) {
            const double wanted = joining ? fromCount + (pos - fromPos) * rate
                                          : toCount + (pos - toPos) / beats;
            double err = wanted - count;
            err -= std::round(err);
            step += std::clamp(err, -0.3 * step, 0.3 * step);
        }
        count += step;
        return count;
    }
};

} // namespace mondjfx
