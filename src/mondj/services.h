#pragma once

#include <memory>

class PlayerManager;
class EffectsManager;

namespace mondj {

// Acces aux services de Mixxx pour l'editeur (pre-ecoute dans le casque, metronome).
// Remplis par CoreServices au demarrage, vides a l'arret.
struct Services {
    static inline std::shared_ptr<PlayerManager> playerManager;
    static inline std::shared_ptr<EffectsManager> effectsManager;
};

} // namespace mondj
