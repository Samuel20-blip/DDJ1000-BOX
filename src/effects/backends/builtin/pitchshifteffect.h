#pragma once

#include <QMap>

#include "effects/backends/effectprocessor.h"
#include "util/class.h"
#include "util/types.h"

// MonDJ : moteur de changement de hauteur a faible latence (granulaire, deux tetes de
// lecture en fondu croise). Remplace RubberBand, trop lourd pour un tampon audio court :
// plus de craquements ni de coupure a l'activation. Memes parametres qu'avant.
constexpr SINT kMonDjPitchMaxFrames = 96000 / 5; // 200 ms a 96 kHz

class PitchShiftGroupState : public EffectState {
  public:
    PitchShiftGroupState(const mixxx::EngineParameters& engineParameters)
            : EffectState(engineParameters) {
        clear();
    }
    ~PitchShiftGroupState() override = default;

    void clear() {
        for (SINT i = 0; i < kMonDjPitchMaxFrames; ++i) {
            bufferLeft[i] = 0;
            bufferRight[i] = 0;
        }
        writePos = 0;
        phase = 0.0;
        previousRatio = 1.0;
        wetGain = 0.0f;
    }

    CSAMPLE bufferLeft[kMonDjPitchMaxFrames];
    CSAMPLE bufferRight[kMonDjPitchMaxFrames];
    SINT writePos;
    double phase;
    double previousRatio;
    CSAMPLE_GAIN wetGain;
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
