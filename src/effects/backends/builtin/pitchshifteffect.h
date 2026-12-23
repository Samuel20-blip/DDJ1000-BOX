#pragma once

#include <QMap>

#include "effects/backends/builtin/mondjpitchdsp.h"
#include "effects/backends/effectprocessor.h"
#include "util/class.h"
#include "util/types.h"

// DDJ-1000BOX : moteur de changement de hauteur a une seule tete de lecture (voir
// mondjpitchdsp.h). Memes parametres que l'effet d'origine de Mixxx.
class PitchShiftGroupState : public EffectState {
  public:
    PitchShiftGroupState(const mixxx::EngineParameters& engineParameters)
            : EffectState(engineParameters) {
        dsp.init(engineParameters.sampleRate().toDouble());
    }
    ~PitchShiftGroupState() override = default;

    mondjfx::PitchDsp dsp;
};

class PitchShiftEffect final : public EffectProcessorImpl<PitchShiftGroupState> {
  public:
    PitchShiftEffect() = default;
    ~PitchShiftEffect() override = default;

    static QString getId();
    static EffectManifestPointer getManifest();

    void loadEngineEffectParameters(
            const QMap<QString, EngineEffectParameterPointer>& parameters) override;

    void processChannel(
            PitchShiftGroupState* pState,
            const CSAMPLE* pInput,
            CSAMPLE* pOutput,
            const mixxx::EngineParameters& engineParameters,
            const EffectEnableState enableState,
            const GroupFeatureState& groupFeatures) override;

  private:
    QString debugString() const {
        return getId();
    }

    EngineEffectParameterPointer m_pPitchParameter;
    EngineEffectParameterPointer m_pRangeParameter;
    EngineEffectParameterPointer m_pSemitonesModeParameter;
    EngineEffectParameterPointer m_pFormantPreservingParameter;

    DISALLOW_COPY_AND_ASSIGN(PitchShiftEffect);
};
