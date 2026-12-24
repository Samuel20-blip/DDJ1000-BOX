#include "effects/backends/builtin/phasereffect.h"

#include "effects/backends/effectmanifest.h"
#include "engine/effects/engineeffectparameter.h"
#include "util/math.h"

#include <cmath>

// static
QString PhaserEffect::getId() {
    return "org.mixxx.effects.phaser";
}

// static
EffectManifestPointer PhaserEffect::getManifest() {
    EffectManifestPointer pManifest(new EffectManifest());
    pManifest->setId(getId());
    pManifest->setName(QObject::tr("Phaser"));
    pManifest->setShortName(QObject::tr("Phaser"));
    pManifest->setAuthor("The Mixxx Team");
    pManifest->setVersion("1.0");
    pManifest->setDescription(QObject::tr(
            "Mixes the input signal with a copy passed through a series of "
            "all-pass filters to create comb filtering"));
    pManifest->setEffectRampsFromDry(true);

    EffectManifestParameterPointer period = pManifest->addParameter();
    period->setId("lfo_period");
    period->setName(QObject::tr("Period"));
    period->setShortName(QObject::tr("Period"));
    period->setDescription(QObject::tr(
            "Period of the LFO (low frequency oscillator)\n"
            "1/4 - 4 beats rounded to 1/2 beat if tempo is detected\n"
            "1/4 - 4 seconds if no tempo is detected"));
    period->setValueScaler(EffectManifestParameter::ValueScaler::Linear);
    period->setUnitsHint(EffectManifestParameter::UnitsHint::Beats);
    period->setRange(0.0, 1.0, 4.0);

    EffectManifestParameterPointer fb = pManifest->addParameter();
    fb->setId("feedback");
    fb->setName(QObject::tr("Feedback"));
    fb->setShortName(QObject::tr("Feedback"));
    fb->setDescription(QObject::tr(
            "Controls how much of the output signal is looped"));
    fb->setValueScaler(EffectManifestParameter::ValueScaler::Linear);
    fb->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
    fb->setRange(-1.0, 0.0, 1.0);

    EffectManifestParameterPointer range = pManifest->addParameter();
    range->setId("range");
    range->setName(QObject::tr("Range"));
    range->setShortName(QObject::tr("Range"));
    range->setDescription(QObject::tr(
            "Controls the frequency range across which the notches sweep."));
    range->setValueScaler(EffectManifestParameter::ValueScaler::Linear);
    range->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
    range->setRange(0.05, 1.0, 1.0);

    EffectManifestParameterPointer stages = pManifest->addParameter();
    stages->setId("stages");
    stages->setName(QObject::tr("Stages"));
    stages->setShortName(QObject::tr("Stages"));
    stages->setDescription(QObject::tr(
            "Number of stages")); // stages of what?
    stages->setValueScaler(EffectManifestParameter::ValueScaler::Integral);
    stages->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
    stages->setRange(1.0, 7.0, 12.0);

    EffectManifestParameterPointer depth = pManifest->addParameter();
    depth->setId("depth");
    depth->setName(QObject::tr("Depth"));
    depth->setShortName(QObject::tr("Depth"));
    depth->setDescription(QObject::tr(
            "Intensity of the effect"));
    depth->setValueScaler(EffectManifestParameter::ValueScaler::Linear);
    depth->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
    depth->setDefaultLinkType(EffectManifestParameter::LinkType::Linked);
    depth->setRange(0.5, 0.5, 1.0);

    // DDJ-1000BOX : rend le volume que les creux du phaser enlevent (Beat FX seulement ; 0 =
    // comme avant)
    EffectManifestParameterPointer makeup = pManifest->addParameter();
    makeup->setId("makeup");
    makeup->setName(QObject::tr("Makeup"));
    makeup->setShortName(QObject::tr("Makeup"));
    makeup->setDescription(QObject::tr("Restores the loudness lost in the notches."));
    makeup->setValueScaler(EffectManifestParameter::ValueScaler::Linear);
    makeup->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
    makeup->setRange(0.0, 0.0, 1.0);

    EffectManifestParameterPointer triplet = pManifest->addParameter();
    triplet->setId("triplet");
    triplet->setName(QObject::tr("Triplets"));
    triplet->setShortName(QObject::tr("Triplets"));
    triplet->setDescription(QObject::tr(
            "Divide rounded 1/2 beats of the Period parameter by 3."));
    triplet->setValueScaler(EffectManifestParameter::ValueScaler::Toggle);
    triplet->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
    triplet->setRange(0, 0, 1);

    EffectManifestParameterPointer stereo = pManifest->addParameter();
    stereo->setId("stereo");
    stereo->setName(QObject::tr("Stereo"));
    stereo->setShortName(QObject::tr("Stereo"));
    stereo->setDescription(QObject::tr(
            "Sets the LFOs (low frequency oscillators) for the left and right "
            "channels out of phase with each others"));
    stereo->setValueScaler(EffectManifestParameter::ValueScaler::Toggle);
    stereo->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
    stereo->setRange(0, 0, 1);

    return pManifest;
}

void PhaserEffect::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pStagesParameter = parameters.value("stages");
    m_pLFOPeriodParameter = parameters.value("lfo_period");
    m_pDepthParameter = parameters.value("depth");
    m_pFeedbackParameter = parameters.value("feedback");
    m_pRangeParameter = parameters.value("range");
    m_pMakeupParameter = parameters.value("makeup");
    m_pTripletParameter = parameters.value("triplet");
    m_pStereoParameter = parameters.value("stereo");
}

void PhaserEffect::processChannel(
        PhaserGroupState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    if (enableState == EffectEnableState::Enabling) {
        pState->clear();
    }

    CSAMPLE depth = 0;
    if (enableState != EffectEnableState::Disabling) {
        depth = static_cast<CSAMPLE>(m_pDepthParameter->value());
    }

    double periodParameter = m_pLFOPeriodParameter->value();
    double periodSamples;
    if (groupFeatures.beat_length.has_value()) {
        // periodParameter is a number of beats
        periodParameter = std::max(roundToFraction(periodParameter, 2.0), 1 / 4.0);
        if (m_pTripletParameter->toBool()) {
            periodParameter /= 3.0;
        }
        periodSamples = periodParameter * groupFeatures.beat_length->seconds *
                engineParameters.sampleRate();
    } else {
        // periodParameter is a number of seconds
        periodSamples = std::max(periodParameter, 1 / 4.0) * engineParameters.sampleRate();
    }

    // MonDJ (24 dec. 11 h 13 : « a 1 temps, il faut que ca continue a finir sur le pic ») : dans le
    // BEAT FX (seul a utiliser "makeup"), le mouvement part au temps le plus proche du ON et ses
    // pics tombent toujours sur les temps ; changer le BEAT ne casse rien. Le pad ne change pas.
    double beatPos = -1.0;
    double framesPerBeat = 0.0;
    if (m_pMakeupParameter->value() > 0.0 && groupFeatures.beat_length.has_value() &&
            groupFeatures.beat_fraction_buffer_end.has_value()) {
        const double frac = *groupFeatures.beat_fraction_buffer_end;
        if (m_lastFrac >= 0.0 && frac < m_lastFrac - 0.5) {
            m_beatCount += 1.0;
        } else if (m_lastFrac >= 0.0 && frac > m_lastFrac + 0.5) {
            m_beatCount -= 1.0;
        }
        m_lastFrac = frac;
        if (m_beatCount > 1.0e6 || m_beatCount < 0.0) {
            m_beatCount = 0.0;
        }
        framesPerBeat = math_max(1.0,
                groupFeatures.beat_length->seconds * engineParameters.sampleRate());
        beatPos = math_max(0.0,
                m_beatCount + frac - engineParameters.framesPerBuffer() / framesPerBeat);
        // 3/4 de temps reste 3/4 (le moteur d'origine l'arrondissait a 1)
        periodParameter = math_clamp(m_pLFOPeriodParameter->value(), 0.5, 4.0);
    }
    const bool moving = groupFeatures.beat_length.has_value() &&
            groupFeatures.beat_length->scratch_rate > 0.1;

    const auto feedback = static_cast<CSAMPLE>(m_pFeedbackParameter->value() * 0.7);
    const auto range = static_cast<CSAMPLE>(m_pRangeParameter->value());
    const auto stages = static_cast<int>(m_pStagesParameter->value());

    // MonDJ : balayage logarithmique (comme un phaser analogique / Pioneer) entre
    // 200 Hz et jusqu'a 4 kHz selon "range", avec un LFO en triangle cale sur le temps.
    // L'ancien moteur balayait lineairement jusqu'a 0 Hz : son creux et sifflant.
    constexpr double kMinHz = 200.0;
    const double maxHz = kMinHz * std::pow(20.0, static_cast<double>(range));
    const double nyquistGuard = 0.45 * engineParameters.sampleRate();
    const double logSpan = std::log(math_min(maxHz, nyquistGuard) / kMinHz);
    const double piOverRate = M_PI / engineParameters.sampleRate();
    const double phaseStep = 1.0 / math_max(periodSamples, 1.0);

    CSAMPLE* oldInLeft = pState->oldInLeft;
    CSAMPLE* oldOutLeft = pState->oldOutLeft;
    CSAMPLE* oldInRight = pState->oldInRight;
    CSAMPLE* oldOutRight = pState->oldOutRight;

    CSAMPLE filterCoefLeft = 0;
    CSAMPLE filterCoefRight = 0;

    CSAMPLE left = pState->lastLeft;
    CSAMPLE right = pState->lastRight;

    CSAMPLE_GAIN oldDepth = pState->oldDepth;
    const CSAMPLE_GAIN depthDelta = (depth - oldDepth) / engineParameters.framesPerBuffer();
    const CSAMPLE_GAIN depthStart = oldDepth + depthDelta;

    // jusqu'a +2,6 dB, fondu sur le bloc
    const auto makeup = static_cast<CSAMPLE_GAIN>(1.0 + 0.35 * m_pMakeupParameter->value());
    const CSAMPLE_GAIN oldMakeup = pState->oldMakeup;
    const CSAMPLE_GAIN makeupDelta = (makeup - oldMakeup) / engineParameters.framesPerBuffer();

    const bool stereo = m_pStereoParameter->toBool();
    int counter = 0;

    auto coefFor = [&](double phase) {
        // triangle 0..1..0
        const double tri = phase < 0.5 ? phase * 2.0 : 2.0 - phase * 2.0;
        const double hz = kMinHz * std::exp(logSpan * tri);
        const double t = std::tan(hz * piOverRate);
        return static_cast<CSAMPLE>((1.0 - t) / (1.0 + t));
    };

    for (SINT i = 0;
            i < engineParameters.samplesPerBuffer();
            i += engineParameters.channelCount()) {
        left = pInput[i] + std::tanh(left * feedback);
        right = pInput[i + 1] + std::tanh(right * feedback);

        double phase = beatPos >= 0.0
                ? pState->clock.next(beatPos + counter / framesPerBeat,
                          periodParameter,
                          framesPerBeat,
                          moving)
                : pState->lfoPhase + phaseStep;
        phase -= std::floor(phase);
        pState->lfoPhase = phase;

        if ((counter++) % 8 == 0) {
            filterCoefLeft = coefFor(phase);
            double phaseRight = stereo ? phase + 0.5 : phase;
            phaseRight -= std::floor(phaseRight);
            filterCoefRight = coefFor(phaseRight);
        }

        left = processSample(left, oldInLeft, oldOutLeft, filterCoefLeft, stages);
        right = processSample(right, oldInRight, oldOutRight, filterCoefRight, stages);

        const CSAMPLE_GAIN depth = depthStart + depthDelta * (i / engineParameters.channelCount());

        const CSAMPLE_GAIN gain = oldMakeup + makeupDelta * (i / engineParameters.channelCount() + 1);

        pOutput[i] = (pInput[i] * (1.0f - 0.5f * depth) + left * depth * 0.5f) * gain;
        pOutput[i + 1] = (pInput[i + 1] * (1.0f - 0.5f * depth) + right * depth * 0.5f) * gain;
    }

    pState->lastLeft = left;
    pState->lastRight = right;
    pState->oldDepth = depth;
    pState->oldMakeup = makeup;
}
