#include "analyzer/analyzersections.h"

#include <QtDebug>
#include <cmath>

#include "analyzer/analyzertrack.h"
#include "mondj/sectionanalysis.h"
#include "mondj/sectionstore.h"
#include "track/track.h"
#include "util/performancetimer.h"

bool AnalyzerSections::initialize(const AnalyzerTrack& track,
        mixxx::audio::SampleRate sampleRate,
        mixxx::audio::ChannelCount channelCount,
        SINT frameLength) {
    m_location = track.getTrack()->getLocation();
    if (m_location.isEmpty() || mondj::SectionStore::instance()->has(m_location)) {
        return false; // deja analysee (ou corrigee par l'utilisateur)
    }
    m_channels = std::max(1, static_cast<int>(channelCount));
    m_step = static_cast<double>(sampleRate) / mondj::kAnalysisSampleRate;
    m_next = 0.0;
    m_srcFrame = 0.0;
    m_prev = 0.0f;
    m_mono.clear();
    m_mono.reserve(static_cast<size_t>(static_cast<double>(frameLength) / m_step) + 16);
    return true;
}

bool AnalyzerSections::processSamples(const CSAMPLE* pIn, SINT count) {
    const SINT frames = count / m_channels;
    for (SINT f = 0; f < frames; ++f) {
        float v = 0.0f;
        for (int c = 0; c < m_channels; ++c) {
            v += pIn[f * m_channels + c];
        }
        v /= static_cast<float>(m_channels);
        // reechantillonnage lineaire vers 22050 Hz
        while (m_next <= m_srcFrame) {
            const double frac = 1.0 - (m_srcFrame - m_next);
            m_mono.push_back(static_cast<float>(m_prev + (v - m_prev) * frac));
            m_next += m_step;
        }
        m_prev = v;
        m_srcFrame += 1.0;
    }
    return true;
}

void AnalyzerSections::storeResults(TrackPointer pTrack) {
    Q_UNUSED(pTrack);
    PerformanceTimer timer;
    timer.start();
    const mondj::SectionAnalysis a = mondj::analyzeSections(m_mono);
    mondj::SectionStore::instance()->saveAnalysis(m_location, a);
    qInfo() << "DDJ-1000BOX : sections analysees en" << timer.elapsed().toIntegerMillis()
            << "ms :" << a.sections.size() << "sections," << a.tempo.size() << "tempo(s)";
}

void AnalyzerSections::cleanup() {
    m_mono.clear();
    m_mono.shrink_to_fit();
}
