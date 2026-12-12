#pragma once

#include <QString>
#include <vector>

#include "analyzer/analyzer.h"

// DDJ-1000BOX : analyse des phrases et sections (voir mondj/sectionanalysis.h).
// Le signal est ramene en mono a 22050 Hz pendant la lecture du fichier, puis analyse
// a la fin ; le resultat est garde dans un fichier par piste (mondj::SectionStore).
class AnalyzerSections : public Analyzer {
  public:
    AnalyzerSections() = default;
    ~AnalyzerSections() override = default;

    bool initialize(const AnalyzerTrack& track,
            mixxx::audio::SampleRate sampleRate,
            mixxx::audio::ChannelCount channelCount,
            SINT frameLength) override;
    bool processSamples(const CSAMPLE* pIn, SINT count) override;
    void storeResults(TrackPointer pTrack) override;
    void cleanup() override;

  private:
    QString m_location;
    int m_channels = 2;
    double m_step = 2.0;   // trames source par echantillon a 22050 Hz
    double m_next = 0.0;   // position (en trames source) du prochain echantillon
    double m_srcFrame = 0.0;
    float m_prev = 0.0f;
    std::vector<float> m_mono;
};
