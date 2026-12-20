#include "waveform/visualsmanager.h"

#include <algorithm>

#include "control/controlobject.h"
#include "waveform/visualplayposition.h"

DeckVisuals::DeckVisuals(const QString& group)
        : m_group(group),
          m_SlowTickCnt(0),
          m_trackLoaded(false),
          m_pPlayButton(std::make_unique<ControlProxy>(ConfigKey(group, "play"))),
          m_pLoopEnabled(std::make_unique<ControlProxy>(ConfigKey(group, "loop_enabled"))),
          m_pEngineBpm(std::make_unique<ControlProxy>(ConfigKey(group, "bpm"))),
          m_pVisualBpm(std::make_unique<ControlProxy>(ConfigKey(m_group, "visual_bpm"))),
          m_pEngineKey(std::make_unique<ControlProxy>(ConfigKey(group, "key"))),
          m_pVisualKey(std::make_unique<ControlProxy>(ConfigKey(m_group, "visual_key"))),
          m_pTimeElapsed(std::make_unique<ControlProxy>(ConfigKey(m_group, "time_elapsed"))),
          m_pTimeRemaining(std::make_unique<ControlProxy>(ConfigKey(m_group, "time_remaining"))),
          m_pEndOfTrack(std::make_unique<ControlProxy>(ConfigKey(m_group, "end_of_track"))),
          m_pFlipDecalage(std::make_unique<ControlProxy>(
                  ConfigKey(m_group, "mondj_flip_decalage"), nullptr, ControlFlag::NoAssertIfMissing)),
          m_pFlipTotal(std::make_unique<ControlProxy>(
                  ConfigKey(m_group, "mondj_flip_total"), nullptr, ControlFlag::NoAssertIfMissing)) {
    // Control used to communicate ratio playpos to GUI thread
    m_pVisualPlayPos = VisualPlayPosition::getVisualPlayPosition(m_group);
}

// this is called from WaveformWidgetFactory::render in the main thread with the
// configured waveform frame rate
void DeckVisuals::process(double remainingTimeTriggerSeconds) {
    double playPosition;
    double tempoTrackSeconds;
    m_pVisualPlayPos->getTrackTime(&playPosition, &tempoTrackSeconds);
    bool trackLoaded = (tempoTrackSeconds != 0.0);
    if (!m_trackLoaded && !trackLoaded) {
        return;
    }

    double timeRemaining = (1.0 - playPosition) * tempoTrackSeconds;
    double timeElapsed = tempoTrackSeconds - timeRemaining;
    // MonDJ : chanson restructuree (flip) -> temps de la version restructuree
    // (les controles sont crees par SectionControl, parfois apres ce DeckVisuals : on
    // reessaie de s'y brancher environ une fois par seconde tant qu'ils n'existent pas)
    if (!m_pFlipTotal->valid() && ++m_flipEssai % 60 == 0) {
        m_pFlipDecalage = std::make_unique<ControlProxy>(
                ConfigKey(m_group, "mondj_flip_decalage"), nullptr, ControlFlag::NoAssertIfMissing);
        m_pFlipTotal = std::make_unique<ControlProxy>(
                ConfigKey(m_group, "mondj_flip_total"), nullptr, ControlFlag::NoAssertIfMissing);
    }
    const double flipTotal = m_pFlipTotal->valid() ? m_pFlipTotal->get() : -1.0;
    if (flipTotal >= 0.0) {
        const double virtuel = playPosition + m_pFlipDecalage->get();
        timeElapsed = virtuel * tempoTrackSeconds;
        timeRemaining = std::max(0.0, (flipTotal - virtuel) * tempoTrackSeconds);
    }
    m_pTimeRemaining->set(timeRemaining);
    m_pTimeElapsed->set(timeElapsed);

    if (!m_pPlayButton->toBool() ||                             // not playing
            m_pLoopEnabled->toBool() ||                         // in loop
            tempoTrackSeconds <= remainingTimeTriggerSeconds || // track too short
            timeRemaining > remainingTimeTriggerSeconds) {      // before the trigger
        m_pEndOfTrack->set(0.0);
    } else {
        m_pEndOfTrack->set(1.0);
    }

    // Update the BPM even more slowly
    m_SlowTickCnt = (m_SlowTickCnt + 1) % kSlowUpdateDivider;
    if (m_SlowTickCnt == 0 || !trackLoaded) {
        m_pVisualBpm->set(m_pEngineBpm->get());
    }
    m_pVisualKey->set(m_pEngineKey->get());

    m_trackLoaded = trackLoaded;
}
