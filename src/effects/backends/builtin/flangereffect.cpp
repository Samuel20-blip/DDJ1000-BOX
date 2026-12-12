#include "effects/backends/builtin/flangereffect.h"

#include "effects/backends/effectmanifest.h"
#include "engine/effects/engineeffectparameter.h"
#include "util/math.h"

#include <cmath>

namespace {

// Gain correction was verified with replay gain and default parameters
constexpr CSAMPLE kGainCorrection = 1.41253754f; // 3 dB

inline CSAMPLE tanh_approx(CSAMPLE input) {
    // return tanhf(input); // 142ns for process;
    return input / (1 + input * input / (3 + input * input / 5)); // 119ns for process
}
} // namespace

// static
QString FlangerEffect::getId() {
    return "org.mixxx.effects.flanger";
}

// static
EffectManifestPointer FlangerEffect::getManifest() {
    EffectManifestPointer pManifest(new EffectManifest());
    pManifest->setId(getId());
    pManifest->setName(QObject::tr("Flanger"));
    pManifest->setShortName(QObject::tr("Flanger"));
    pManifest->setAuthor("The Mixxx Team");
    pManifest->setVersion("1.0");
    pManifest->setDescription(
            QObject::tr("Mixes the input with a delayed, pitch modulated copy "
                        "of itself to create comb filtering"));

    EffectManifestParameterPointer speed = pManifest->addParameter();
    speed->setId("speed");
    speed->setName(QObject::tr("Speed"));
    speed->setShortName(QObject::tr("Speed"));
    speed->setDescription(QObject::tr(
            "Speed of the LFO (low frequency oscillator)\n"
            "32 - 1/4 beats rounded to 1/2 beat per LFO cycle if tempo is detected\n"
            "1/32 - 4 Hz if no tempo is detected"));
    speed->setValueScaler(EffectManifestParameter::ValueScaler::LogarithmicInverse);
    speed->setRange(kMinLfoBeats, 8, kMaxLfoBeats);

    EffectManifestParameterPointer width = pManifest->addParameter();
    width->setId("width");
    width->setName(QObject::tr("Width"));
    width->setShortName(QObject::tr("Width"));
    width->setDescription(QObject::tr(
            "Delay amplitude of the LFO (low frequency oscillator)"));
    width->setValueScaler(EffectManifestParameter::ValueScaler::Logarithmic);
    width->setUnitsHint(EffectManifestParameter::UnitsHint::Millisecond);
    width->setRange(0.0, kMaxLfoWidthMs / 2, kMaxLfoWidthMs);

    EffectManifestParameterPointer manual = pManifest->addParameter();
    manual->setId("manual");
    manual->setName(QObject::tr("Manual"));
    manual->setShortName(QObject::tr("Manual"));
    manual->setDescription(QObject::tr(
            "Delay offset of the LFO (low frequency oscillator).\n"
            "With width at zero, this allows for manually sweeping over the entire delay range."));
    manual->setValueScaler(EffectManifestParameter::ValueScaler::Logarithmic);
    manual->setUnitsHint(EffectManifestParameter::UnitsHint::Millisecond);
    manual->setRange(kMinDelayMs, kCenterDelayMs, kMaxDelayMs);

    EffectManifestParameterPointer regen = pManifest->addParameter();
    regen->setId("regen");
    regen->setName(QObject::tr("Regeneration"));
    regen->setShortName(QObject::tr("Regen"));
    regen->setDescription(QObject::tr(
            "How much of the delay output is feed back into the input"));
    regen->setValueScaler(EffectManifestParameter::ValueScaler::Linear);
    regen->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
    regen->setRange(0.0, 0.25, 1.0);

    EffectManifestParameterPointer mix = pManifest->addParameter();
    mix->setId("mix");
    mix->setName(QObject::tr("Mix"));
    mix->setShortName(QObject::tr("Mix"));
    mix->setDescription(QObject::tr(
            "Intensity of the effect"));
    mix->setValueScaler(EffectManifestParameter::ValueScaler::Linear);
    mix->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
    mix->setDefaultLinkType(EffectManifestParameter::LinkType::Linked);
    mix->setRange(0.0, 1.0, 1.0);

    EffectManifestParameterPointer triplet = pManifest->addParameter();
    triplet->setId("triplet");
    triplet->setName(QObject::tr("Triplets"));
    triplet->setShortName(QObject::tr("Triplets"));
    triplet->setDescription(QObject::tr(
            "Divide rounded 1/2 beats of the Period parameter by 3."));
    triplet->setValueScaler(EffectManifestParameter::ValueScaler::Toggle);
    triplet->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
    triplet->setRange(0, 0, 1);

    // MonDJ : mode Mobius (balayage sans fin type Shepard, comme les DJM Pioneer)
    EffectManifestParameterPointer mobius = pManifest->addParameter();
    mobius->setId("mobius");
    mobius->setName(QObject::tr("Mobius"));
    mobius->setShortName(QObject::tr("Mobius"));
    mobius->setDescription(QObject::tr(
            "0 = flanger, 1 = Mobius saw (endless rise), 2 = Mobius triangle"));
    mobius->setValueScaler(EffectManifestParameter::ValueScaler::Integral);
    mobius->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
    mobius->setRange(0, 0, 2);

    return pManifest;
}

void FlangerEffect::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pSpeedParameter = parameters.value("speed");
    m_pWidthParameter = parameters.value("width");
    m_pManualParameter = parameters.value("manual");
    m_pRegenParameter = parameters.value("regen");
    m_pMixParameter = parameters.value("mix");
    m_pTripletParameter = parameters.value("triplet");
    m_pMobiusParameter = parameters.value("mobius");
}

void FlangerEffect::processChannel(
        FlangerGroupState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    double lfoPeriodParameter = m_pSpeedParameter->value();
    double lfoPeriodFrames;
    if (groupFeatures.beat_length.has_value()) {
        // lfoPeriodParameter is a number of beats
        lfoPeriodParameter = std::max(roundToFraction(lfoPeriodParameter, 2.0), kMinLfoBeats);
        if (m_pTripletParameter->toBool()) {
            lfoPeriodParameter /= 3.0;
        }
        lfoPeriodFrames = lfoPeriodParameter *
                groupFeatures.beat_length->seconds *
                engineParameters.sampleRate();
    } else {
        // lfoPeriodParameter is a number of seconds
        lfoPeriodFrames = std::max(lfoPeriodParameter, kMinLfoBeats) *
                engineParameters.sampleRate();
    }

    // When the period is changed, the position of the sound shouldn't
    // so time need to be recalculated
    if (pState->previousPeriodFrames != -1.0) {
        pState->lfoFrames = static_cast<unsigned int>(
                lfoPeriodFrames / pState->previousPeriodFrames * pState->lfoFrames);
    }
    pState->previousPeriodFrames = lfoPeriodFrames;

    // lfoPeriodSamples is used to calculate the delay for each channel
    // independently in the loop below, so do not multiply lfoPeriodSamples by
    // the number of channels.

    const auto mix = static_cast<CSAMPLE_GAIN>(m_pMixParameter->value());
    RampingValue<CSAMPLE_GAIN> mixRamped(
            pState->prev_mix, mix, engineParameters.framesPerBuffer());
    pState->prev_mix = mix;

    const auto regen = static_cast<CSAMPLE_GAIN>(m_pRegenParameter->value());
    RampingValue<CSAMPLE_GAIN> regenRamped(
            pState->prev_regen, regen, engineParameters.framesPerBuffer());
    pState->prev_regen = regen;

    // With and Manual is limited by amount of amplitude that remains from width
    // to kMaxDelayMs
    double width = m_pWidthParameter->value();
    double manual = m_pManualParameter->value();
    double maxManual = kCenterDelayMs + (kMaxLfoWidthMs - width) / 2;
    double minManual = kCenterDelayMs - (kMaxLfoWidthMs - width) / 2;
    manual = math_clamp(manual, minManual, maxManual);

    RampingValue<double> widthRamped(
            pState->prev_width, width, engineParameters.framesPerBuffer());
    pState->prev_width = static_cast<CSAMPLE_GAIN>(width);

    RampingValue<double> manualRamped(
            pState->prev_manual, manual, engineParameters.framesPerBuffer());
    pState->prev_manual = static_cast<CSAMPLE_GAIN>(manual);

    CSAMPLE* delayLeft = pState->delayLeft;
    CSAMPLE* delayRight = pState->delayRight;

    const int mobiusMode = static_cast<int>(std::lround(m_pMobiusParameter->value()));
    const double framesPerMs = engineParameters.sampleRate() / 1000.0;
    // lecture interpolee dans la ligne a retard
    auto readDelay = [&](const CSAMPLE* pBuffer, double delayFrames) {
        const SINT whole = static_cast<SINT>(std::floor(delayFrames));
        const SINT framePrev = (static_cast<SINT>(pState->delayPos) - whole +
                                       2 * kBufferLenth) %
                kBufferLenth;
        const SINT frameNext = (framePrev - 1 + kBufferLenth) % kBufferLenth;
        const auto frac = static_cast<CSAMPLE_GAIN>(delayFrames - static_cast<double>(whole));
        return pBuffer[framePrev] + frac * (pBuffer[frameNext] - pBuffer[framePrev]);
    };

    int rampIndex = 0;
    for (SINT i = 0;
            i < engineParameters.samplesPerBuffer();
            i += engineParameters.channelCount()) {
        CSAMPLE_GAIN mix_ramped = mixRamped.getNth(rampIndex);
        CSAMPLE_GAIN regen_ramped = regenRamped.getNth(rampIndex);
        double width_ramped = widthRamped.getNth(rampIndex);
        double manual_ramped = manualRamped.getNth(rampIndex);
        ++rampIndex;

        pState->lfoFrames++;
        if (pState->lfoFrames >= lfoPeriodFrames) {
            pState->lfoFrames = 0;
        }

        auto periodFraction = pState->lfoFrames / static_cast<float>(lfoPeriodFrames);
        CSAMPLE delayedSampleLeft;
        CSAMPLE delayedSampleRight;
        if (mobiusMode > 0) {
            // deux voix decalees d'un demi-cycle, chacune en fondu sin^2 (somme = 1) :
            // l'une s'efface pendant que l'autre arrive -> le balayage monte sans fin.
            if (pState->lfoFrames == 0) {
                pState->mobiusDown = mobiusMode == 2 ? !pState->mobiusDown : false;
            }
            delayedSampleLeft = 0;
            delayedSampleRight = 0;
            for (int voice = 0; voice < 2; ++voice) {
                double p = periodFraction + 0.5 * voice;
                p -= std::floor(p);
                const double s = pState->mobiusDown ? 1.0 - p : p;
                const double amp = std::pow(std::sin(M_PI * p), 2.0);
                // 10 ms -> 0.5 ms en exponentiel : les creux montent regulierement
                const double delayFrames = 10.0 * std::pow(0.05, s) * framesPerMs;
                delayedSampleLeft += static_cast<CSAMPLE>(amp) * readDelay(delayLeft, delayFrames);
                delayedSampleRight += static_cast<CSAMPLE>(amp) * readDelay(delayRight, delayFrames);
            }
        } else {
            const double delayMs = manual_ramped +
                    width_ramped / 2 * sin(M_PI * 2.0f * periodFraction);
            const double delayFrames = delayMs * framesPerMs;
            delayedSampleLeft = readDelay(delayLeft, delayFrames);
            delayedSampleRight = readDelay(delayRight, delayFrames);
        }

        // Mobius : on ajoute le son de Shepard (montee sans fin), comme sur les mixeurs
        // Pioneer. Six sinus a une octave d'ecart (55 Hz -> 3,5 kHz) glissent ensemble ;
        // chaque voix apparait en bas et disparait en haut (cloche de Hann), si bien que
        // l'oreille entend une montee qui ne finit jamais. Le son suit le niveau de la
        // musique : il ne bourdonne pas dans les silences.
        CSAMPLE tone = 0;
        if (mobiusMode > 0) {
            const float level = 0.5f * (std::fabs(pInput[i]) + std::fabs(pInput[i + 1]));
            const float k = level > pState->mobiusEnv ? 0.01f : 0.0004f; // attaque / relache
            pState->mobiusEnv += k * (level - pState->mobiusEnv);
            double sweep = periodFraction;
            if (pState->mobiusDown) {
                sweep = 1.0 - sweep;
            }
            double sum = 0.0;
            for (int v = 0; v < 6; ++v) {
                double pos = sweep + v / 6.0;
                pos -= std::floor(pos);
                const double freq = 55.0 * std::exp2(pos * 6.0);
                pState->tonePhase[v] += freq / static_cast<double>(engineParameters.sampleRate());
                pState->tonePhase[v] -= std::floor(pState->tonePhase[v]);
                const double bell = 0.5 * (1.0 - std::cos(2.0 * M_PI * pos));
                const double ph = 2.0 * M_PI * pState->tonePhase[v];
                sum += bell * (std::sin(ph) + 0.25 * std::sin(2.0 * ph));
            }
            tone = static_cast<CSAMPLE>(sum / 3.0 * std::min(1.0f, 2.5f * pState->mobiusEnv));
        }

        delayLeft[pState->delayPos] = tanh_approx(pInput[i] + regen_ramped * delayedSampleLeft);
        delayRight[pState->delayPos] =
                tanh_approx(pInput[i + 1] + regen_ramped * delayedSampleRight);

        pState->delayPos = (pState->delayPos + 1) % kBufferLenth;

        CSAMPLE_GAIN gain = (1 - mix_ramped + kGainCorrection * mix_ramped);
        if (mobiusMode > 0) {
            // LEVEL/DEPTH : la musique balayee laisse peu a peu la place a la montee
            const CSAMPLE dry = 1.0f - 0.45f * mix_ramped;
            pOutput[i] = tanh_approx(dry * pInput[i] + 0.6f * mix_ramped * delayedSampleLeft +
                    0.55f * mix_ramped * tone);
            pOutput[i + 1] = tanh_approx(dry * pInput[i + 1] + 0.6f * mix_ramped * delayedSampleRight +
                    0.55f * mix_ramped * tone);
        } else {
            pOutput[i] = (pInput[i] + mix_ramped * delayedSampleLeft) / gain;
            pOutput[i + 1] = (pInput[i + 1] + mix_ramped * delayedSampleRight) / gain;
        }
    }

    if (enableState == EffectEnableState::Disabling) {
        SampleUtil::clear(delayLeft, kBufferLenth);
        SampleUtil::clear(delayRight, kBufferLenth);
        pState->previousPeriodFrames = -1;
        pState->prev_regen = 0;
        pState->prev_mix = 0;
    }
}
