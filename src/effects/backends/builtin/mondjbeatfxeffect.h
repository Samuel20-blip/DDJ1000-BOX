#pragma once

#include <QMap>

#include "effects/backends/builtin/mondjbeatfxdsp.h"
#include "effects/backends/effectmanifest.h"
#include "effects/backends/effectprocessor.h"
#include "engine/effects/engineeffectparameter.h"
#include "util/class.h"
#include "util/types.h"

// DDJ-1000BOX : un seul effet pour les BEAT FX de la roulette (Echo, Low Cut Echo,
// MT Delay, Spiral, Reverb, Trans, Enigma Jet, Flanger, Phaser, Slip Roll, Roll),
// reproduits d'apres des enregistrements de Virtual DJ. Le mapping du DDJ choisit
// le mode, le BEAT, le niveau LEVEL/DEPTH et l'interrupteur ON.
class MondjBeatFxState : public EffectState {
  public:
    MondjBeatFxState(const mixxx::EngineParameters& engineParameters)
            : EffectState(engineParameters) {
        fx.init(engineParameters.sampleRate().toDouble());
    }
    ~MondjBeatFxState() override = default;

    mondjfx::BeatFx fx;
};

class MondjBeatFxEffect : public EffectProcessorImpl<MondjBeatFxState> {
  public:
    MondjBeatFxEffect() = default;
    ~MondjBeatFxEffect() override = default;

    static QString getId();
    static EffectManifestPointer getManifest();

    void loadEngineEffectParameters(
            const QMap<QString, EngineEffectParameterPointer>& parameters) override;

    void processChannel(
            MondjBeatFxState* pState,
            const CSAMPLE* pInput,
            CSAMPLE* pOutput,
            const mixxx::EngineParameters& engineParameters,
            const EffectEnableState enableState,
            const GroupFeatureState& groupFeatures) override;

  private:
    QString debugString() const {
        return getId();
    }

    // Position musicale commune a toutes les destinations (channels, MASTER, casque) : un cycle
    // de plus d'un temps (TRANS, ENIGMA JET a 2, 4, 8...) tombe au meme endroit partout.
    // Utilise seulement par le fil audio.
    double m_beatCount = 0.0;
    double m_lastFrac = -1.0;

    EngineEffectParameterPointer m_pMode;
    EngineEffectParameterPointer m_pBeats;
    EngineEffectParameterPointer m_pLevel;
    EngineEffectParameterPointer m_pBpm;
    EngineEffectParameterPointer m_pOn;

    DISALLOW_COPY_AND_ASSIGN(MondjBeatFxEffect);
};
