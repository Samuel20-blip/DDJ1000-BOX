#include "effects/backends/builtin/pitchshifteffect.h"

#include <QString>
#include <cmath>

#include "effects/backends/effectmanifest.h"
#include "engine/effects/engineeffectparameter.h"
#include "util/math.h"

namespace {
static constexpr double kSemitonesPerOctave = 12.0;
// Longueur d'un grain : assez long pour garder les graves propres, assez court pour
// que le decalage reste discret.
static constexpr double kWindowSeconds = 0.060;

static const QString kPitchParameterId = QStringLiteral("pitch");
static const QString kRangeParameterId = QStringLiteral("range");
static const QString kSemitonesModeParameterId = QStringLiteral("semitonesMode");
static const QString kFormantPreservingParameterId = QStringLiteral("formantPreserving");

inline CSAMPLE readInterpolated(const CSAMPLE* pBuffer, SINT writePos, double delayFrames) {
    const double readPos = static_cast<double>(writePos) - delayFrames;
    double base = std::floor(readPos);
    const auto frac = static_cast<CSAMPLE>(readPos - base);
    SINT i0 = static_cast<SINT>(base);
    i0 %= kMonDjPitchMaxFrames;
    if (i0 < 0) {
        i0 += kMonDjPitchMaxFrames;
    }
    SINT i1 = i0 + 1;
    if (i1 >= kMonDjPitchMaxFrames) {
        i1 = 0;
    }
    return pBuffer[i0] + frac * (pBuffer[i1] - pBuffer[i0]);
}
} // anonymous namespace

// static
QString PitchShiftEffect::getId() {
    return QStringLiteral("org.mixxx.effects.pitchshift");
}

//static
EffectManifestPointer PitchShiftEffect::getManifest() {
    EffectManifestPointer pManifest(new EffectManifest());

    pManifest->setId(getId());
    pManifest->setName(QObject::tr("Pitch Shift"));
    pManifest->setShortName(QObject::tr("Pitch Shift"));
    pManifest->setAuthor("The Mixxx Team");
    pManifest->setVersion("2.0");
    pManifest->setDescription(QObject::tr(
            "Raises or lowers the original pitch of a sound."));
    pManifest->setMetaknobDefault(0.5);

    EffectManifestParameterPointer pitch = pManifest->addParameter();
    pitch->setId(kPitchParameterId);
    pitch->setName(QObject::tr("Pitch"));
    pitch->setShortName(QObject::tr("Pitch"));
    pitch->setDescription(QObject::tr(
            "The pitch shift applied to the sound."));
    pitch->setValueScaler(EffectManifestParameter::ValueScaler::Linear);
    pitch->setDefaultLinkType(EffectManifestParameter::LinkType::Linked);
    pitch->setNeutralPointOnScale(0.5);
    pitch->setRange(-1.0, 0.0, 1.0);

    EffectManifestParameterPointer range = pManifest->addParameter();
    range->setId(kRangeParameterId);
    range->setName(QObject::tr("Range"));
    range->setShortName(QObject::tr("Range"));
    range->setDescription(QObject::tr(
            "The range of the Pitch knob (0 - 2 octaves).\n"));
    range->setValueScaler(EffectManifestParameter::ValueScaler::Linear);
    range->setDefaultLinkType(EffectManifestParameter::LinkType::Linked);
    range->setNeutralPointOnScale(0.5);
    range->setRange(0.0, 1.0, 2.0);

    EffectManifestParameterPointer semitonesMode = pManifest->addParameter();
    semitonesMode->setId(kSemitonesModeParameterId);
    semitonesMode->setName(QObject::tr("Semitones"));
    semitonesMode->setShortName(QObject::tr("Semitones"));
    semitonesMode->setDescription(QObject::tr(
            "Change the pitch in semitone steps instead of continuously."));
    semitonesMode->setValueScaler(EffectManifestParameter::ValueScaler::Toggle);
    semitonesMode->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
    semitonesMode->setRange(0, 1, 1);

    EffectManifestParameterPointer formantPreserving = pManifest->addParameter();
    formantPreserving->setId(kFormantPreservingParameterId);
    formantPreserving->setName(QObject::tr("Formant"));
    formantPreserving->setShortName(QObject::tr("Formant"));
    formantPreserving->setDescription(QObject::tr(
            "Preserve the resonant frequencies (formants) of the human vocal tract "
            "and other instruments.\n"
            "Hint: compensates \"chipmunk\" or \"growling\" voices"));
    formantPreserving->setValueScaler(EffectManifestParameter::ValueScaler::Toggle);
    formantPreserving->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
    formantPreserving->setRange(0, 0, 1);

    return pManifest;
}

void PitchShiftEffect::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pPitchParameter = parameters.value(kPitchParameterId);
    m_pRangeParameter = parameters.value(kRangeParameterId);
    m_pSemitonesModeParameter = parameters.value(kSemitonesModeParameterId);
    m_pFormantPreservingParameter = parameters.value(kFormantPreservingParameterId);
}

void PitchShiftEffect::processChannel(
        PitchShiftGroupState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    Q_UNUSED(groupFeatures);

    // hauteur demandee, en octaves (pitch -1..1 multiplie par la plage en octaves)
    double octaves = m_pPitchParameter->value() * m_pRangeParameter->value();
    if (m_pSemitonesModeParameter->toBool()) {
        octaves = std::round(octaves * kSemitonesPerOctave) / kSemitonesPerOctave;
    }
    const double ratio = std::pow(2.0, octaves);
    const double windowFrames = math_min(
            kWindowSeconds * engineParameters.sampleRate(),
            static_cast<double>(kMonDjPitchMaxFrames - 4));

    const SINT frames = engineParameters.framesPerBuffer();
    const double ratioStep = (ratio - pState->previousRatio) / static_cast<double>(frames);
    double currentRatio = pState->previousRatio;
    // fondu entre son direct et son decale : evite tout clic a l'activation et au neutre
    const CSAMPLE_GAIN wetTarget = std::abs(ratio - 1.0) < 1e-4 ? 0.0f : 1.0f;
    const CSAMPLE_GAIN wetStep = (wetTarget - pState->wetGain) / static_cast<CSAMPLE_GAIN>(frames);
    CSAMPLE_GAIN wet = pState->wetGain;

    SINT i = 0;
    for (SINT f = 0; f < frames; ++f, i += engineParameters.channelCount()) {
        currentRatio += ratioStep;
        wet += wetStep;

        pState->bufferLeft[pState->writePos] = pInput[i];
        pState->bufferRight[pState->writePos] = pInput[i + 1];

        // deux tetes de lecture decalees d'une demi-fenetre, en fondu sin^2 (somme = 1)
        pState->phase -= (currentRatio - 1.0) / windowFrames;
        pState->phase -= std::floor(pState->phase);
        double phaseB = pState->phase + 0.5;
        phaseB -= std::floor(phaseB);
        const double gainA = std::pow(std::sin(M_PI * pState->phase), 2.0);
        const double gainB = 1.0 - gainA;
        const double delayA = 1.0 + pState->phase * windowFrames;
        const double delayB = 1.0 + phaseB * windowFrames;

        const auto left = static_cast<CSAMPLE>(
                gainA * readInterpolated(pState->bufferLeft, pState->writePos, delayA) +
                gainB * readInterpolated(pState->bufferLeft, pState->writePos, delayB));
        const auto right = static_cast<CSAMPLE>(
                gainA * readInterpolated(pState->bufferRight, pState->writePos, delayA) +
                gainB * readInterpolated(pState->bufferRight, pState->writePos, delayB));

        pOutput[i] = pInput[i] * (1.0f - wet) + left * wet;
        pOutput[i + 1] = pInput[i + 1] * (1.0f - wet) + right * wet;

        if (++pState->writePos >= kMonDjPitchMaxFrames) {
            pState->writePos = 0;
        }
    }
    pState->previousRatio = ratio;
    pState->wetGain = wetTarget;

    if (enableState == EffectEnableState::Disabling) {
        pState->clear();
    }
}
