#pragma once

#include <array>

#include "effects/backends/builtin/mondjeq31dsp.h"
#include "effects/backends/effectprocessor.h"
#include "util/class.h"

// DDJ-1000BOX : egaliseur principal a 31 bandes (Preferences > Table de mixage).
class MondjEq31State : public EffectState {
  public:
    MondjEq31State(const mixxx::EngineParameters& engineParameters)
            : EffectState(engineParameters) {
        eq.reset();
    }
    ~MondjEq31State() override = default;

    mondjeq::Eq31 eq;
};

class MondjEq31Effect : public EffectProcessorImpl<MondjEq31State> {
  public:
    MondjEq31Effect() = default;
    ~MondjEq31Effect() override = default;

    static QString getId();
    static EffectManifestPointer getManifest();

    void loadEngineEffectParameters(
            const QMap<QString, EngineEffectParameterPointer>& parameters) override;

    void processChannel(
            MondjEq31State* pState,
            const CSAMPLE* pInput,
            CSAMPLE* pOutput,
            const mixxx::EngineParameters& engineParameters,
            const EffectEnableState enableState,
            const GroupFeatureState& groupFeatures) override;

  private:
    QString debugString() const {
        return getId();
    }

    std::array<EngineEffectParameterPointer, mondjeq::kBands> m_bands;

    DISALLOW_COPY_AND_ASSIGN(MondjEq31Effect);
};
