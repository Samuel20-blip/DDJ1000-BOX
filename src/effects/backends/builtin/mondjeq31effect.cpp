#include "effects/backends/builtin/mondjeq31effect.h"

#include <algorithm>

#include "effects/backends/effectmanifest.h"
#include "engine/effects/engineeffectparameter.h"

namespace {
QString bandId(int band) {
    return QStringLiteral("bande%1").arg(band + 1, 2, 10, QChar('0'));
}
} // namespace

// static
QString MondjEq31Effect::getId() {
    return QStringLiteral("org.mixxx.effects.mondjeq31");
}

// static
EffectManifestPointer MondjEq31Effect::getManifest() {
    EffectManifestPointer pManifest(new EffectManifest());
    pManifest->setId(getId());
    pManifest->setName(QStringLiteral("Égaliseur 31 bandes"));
    pManifest->setShortName(QStringLiteral("31 bandes"));
    pManifest->setAuthor(QStringLiteral("DDJ-1000BOX"));
    pManifest->setVersion(QStringLiteral("1.0"));
    pManifest->setDescription(QStringLiteral(
            "Égaliseur de salle à 31 bandes (tiers d'octave), après le limiteur. "
            "Le volume baisse juste assez pour ne pas saturer quand une bande est montée."));
    pManifest->setEffectRampsFromDry(true);
    pManifest->setIsMainEQ(true);

    for (int i = 0; i < mondjeq::kBands; ++i) {
        const double hz = mondjeq::kFrequencies[static_cast<std::size_t>(i)];
        const QString name = hz < 1000.0 ? QString::number(hz)
                                         : QString::number(hz / 1000.0) + QChar('k');
        EffectManifestParameterPointer band = pManifest->addParameter();
        band->setId(bandId(i));
        band->setName(name);
        band->setShortName(name);
        band->setDescription(name + QStringLiteral(" Hz"));
        band->setValueScaler(EffectManifestParameter::ValueScaler::Linear);
        band->setUnitsHint(EffectManifestParameter::UnitsHint::Decibel);
        band->setNeutralPointOnScale(0.5);
        band->setRange(-mondjeq::kRangeDb, 0, mondjeq::kRangeDb);
    }
    return pManifest;
}

void MondjEq31Effect::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    for (int i = 0; i < mondjeq::kBands; ++i) {
        m_bands[static_cast<std::size_t>(i)] = parameters.value(bandId(i));
    }
}

void MondjEq31Effect::processChannel(
        MondjEq31State* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    Q_UNUSED(groupFeatures);
    const int frames = static_cast<int>(engineParameters.framesPerBuffer());
    const double sampleRate = engineParameters.sampleRate().toDouble();
    if (engineParameters.channelCount() != mixxx::audio::ChannelCount::stereo() ||
            sampleRate <= 0.0 || frames <= 0) {
        if (pInput != pOutput) {
            std::copy(pInput, pInput + engineParameters.samplesPerBuffer(), pOutput);
        }
        return;
    }
    if (enableState == EffectEnableState::Enabling) {
        pState->eq.reset(); // part a plat, les curseurs glissent a leur place
    }
    mondjeq::Gains gains;
    for (std::size_t i = 0; i < gains.size(); ++i) {
        gains[i] = m_bands[i] ? m_bands[i]->value() : 0.0;
    }
    pState->eq.process(pInput, pOutput, frames, sampleRate, gains);
    if (enableState == EffectEnableState::Disabling && pInput != pOutput) {
        for (int n = 0; n < frames; ++n) {
            const float dry = static_cast<float>(n + 1) / static_cast<float>(frames);
            for (int c = 0; c < 2; ++c) {
                pOutput[2 * n + c] += (pInput[2 * n + c] - pOutput[2 * n + c]) * dry;
            }
        }
    }
}
