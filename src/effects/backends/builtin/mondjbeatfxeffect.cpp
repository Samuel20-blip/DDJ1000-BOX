#include "effects/backends/builtin/mondjbeatfxeffect.h"

#include <cmath>

// static
QString MondjBeatFxEffect::getId() {
    return QStringLiteral("org.mixxx.effects.mondjbeatfx");
}

// static
EffectManifestPointer MondjBeatFxEffect::getManifest() {
    EffectManifestPointer pManifest(new EffectManifest());
    pManifest->setAddDryToWet(false);
    pManifest->setEffectRampsFromDry(true);
    pManifest->setId(getId());
    pManifest->setName(QObject::tr("MonDJ Beat FX"));
    pManifest->setShortName(QObject::tr("MonDJ FX"));
    pManifest->setAuthor("DDJ-1000BOX");
    pManifest->setVersion("1.0");
    pManifest->setDescription(QObject::tr(
            "BEAT FX of the DDJ-1000 wheel, modelled on Virtual DJ recordings"));

    EffectManifestParameterPointer mode = pManifest->addParameter();
    mode->setId("mode");
    mode->setName(QObject::tr("Mode"));
    mode->setShortName(QObject::tr("Mode"));
    mode->setDescription(QObject::tr(
            "0 Low Cut Echo, 1 Echo, 2 MT Delay, 3 Spiral, 5 Trans, "
            "6 Enigma Jet, 9 Slip Roll, 10 Roll, 11 Mobius Saw, 12 Mobius Tri, 13 Vinyl, "
            "14 Enigma Jet down"));
    mode->setValueScaler(EffectManifestParameter::ValueScaler::Linear);
    mode->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
    mode->setRange(0, 1, mondjfx::kNumModes - 1);

    EffectManifestParameterPointer beats = pManifest->addParameter();
    beats->setId("beats");
    beats->setName(QObject::tr("Beats"));
    beats->setShortName(QObject::tr("Beats"));
    beats->setDescription(QObject::tr("BEAT value (1/16 ... 32)"));
    beats->setValueScaler(EffectManifestParameter::ValueScaler::Linear);
    beats->setUnitsHint(EffectManifestParameter::UnitsHint::Beats);
    beats->setRange(1.0 / 32.0, 0.5, 32.0);

    EffectManifestParameterPointer level = pManifest->addParameter();
    level->setId("level");
    level->setName(QObject::tr("Level/Depth"));
    level->setShortName(QObject::tr("Level"));
    level->setDescription(QObject::tr("LEVEL/DEPTH knob"));
    level->setValueScaler(EffectManifestParameter::ValueScaler::Linear);
    level->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
    level->setRange(0.0, 0.5, 1.0);

    EffectManifestParameterPointer bpm = pManifest->addParameter();
    bpm->setId("bpm");
    bpm->setName(QObject::tr("BPM"));
    bpm->setShortName(QObject::tr("BPM"));
    bpm->setDescription(QObject::tr("Tempo used when the source has no beat grid (master)"));
    bpm->setValueScaler(EffectManifestParameter::ValueScaler::Linear);
    bpm->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
    bpm->setRange(40.0, 128.0, 250.0);

    EffectManifestParameterPointer on = pManifest->addParameter();
    on->setId("on");
    on->setName(QObject::tr("On"));
    on->setShortName(QObject::tr("On"));
    on->setDescription(QObject::tr(
            "Effect audible. When off, the echo memory keeps recording the music."));
    on->setValueScaler(EffectManifestParameter::ValueScaler::Toggle);
    on->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
    on->setRange(0, 0, 1);

    return pManifest;
}

void MondjBeatFxEffect::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pMode = parameters.value(QStringLiteral("mode"));
    m_pBeats = parameters.value(QStringLiteral("beats"));
    m_pLevel = parameters.value(QStringLiteral("level"));
    m_pBpm = parameters.value(QStringLiteral("bpm"));
    m_pOn = parameters.value(QStringLiteral("on"));
}

void MondjBeatFxEffect::processChannel(
        MondjBeatFxState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    Q_UNUSED(enableState);
    const int frames = static_cast<int>(engineParameters.framesPerBuffer());
    const double sr = engineParameters.sampleRate().toDouble();
    if (engineParameters.channelCount() != mixxx::audio::ChannelCount::stereo() || sr <= 0) {
        if (pInput != pOutput) {
            std::copy(pInput, pInput + engineParameters.samplesPerBuffer(), pOutput);
        }
        return;
    }
    if (pState->fx.sampleRate() != sr) {
        pState->fx.setSampleRate(sr);
    }
    double beatSec = 60.0 / std::max(40.0, m_pBpm ? m_pBpm->value() : 128.0);
    if (groupFeatures.beat_length.has_value() && groupFeatures.beat_length->seconds > 0.05) {
        beatSec = groupFeatures.beat_length->seconds;
    }
    // position musicale (en temps) au debut du bloc, pour caler Trans, Flanger, Phaser...
    double beatPos = -1.0;
    if (groupFeatures.beat_fraction_buffer_end.has_value()) {
        const double frac = *groupFeatures.beat_fraction_buffer_end;
        if (m_lastFrac >= 0.0 && frac < m_lastFrac - 0.5) {
            m_beatCount += 1.0;
        } else if (m_lastFrac >= 0.0 && frac > m_lastFrac + 0.5) {
            m_beatCount -= 1.0; // lecture en arriere
        }
        m_lastFrac = frac;
        if (m_beatCount > 1.0e6 || m_beatCount < 0.0) {
            m_beatCount = 0.0;
        }
        beatPos = std::max(0.0, m_beatCount + frac - frames / (beatSec * sr));
    }
    const int mode = static_cast<int>(std::lround(m_pMode ? m_pMode->value() : 1.0));
    pState->fx.setSpeed(groupFeatures.beat_length.has_value()
                    ? groupFeatures.beat_length->scratch_rate
                    : 1.0);
    pState->fx.process(pInput,
            pOutput,
            frames,
            mode,
            m_pBeats ? m_pBeats->value() : 0.5,
            m_pLevel ? m_pLevel->value() : 0.5,
            beatSec,
            beatPos,
            m_pOn ? m_pOn->toBool() : true);
}
