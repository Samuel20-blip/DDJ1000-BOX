#pragma once

#include <memory>

#include "audio/types.h"
#include "util/types.h"

class ControlObject;

namespace mondj {

// Compresseur-limiteur de la sortie master (comme le limiteur de Virtual DJ) :
// 1. compression douce au-dessus d'un seuil (force reglable),
// 2. limiteur a attaque instantanee : la sortie ne depasse jamais le plafond.
// Il traite tout ce qui sort : chansons trop fortes comme effets qui montent.
//
// Controles ([Main]) :
//   mondj_limit_enabled  0/1 (1 par defaut)
//   mondj_limit_ceiling  0..6 sur l'echelle du vu-metre : +6 = 0 dBFS, 0 = -6 dBFS
//   mondj_limit_amount   0..1 force de la compression (0 = limiteur seul)
//   mondj_limit_active   0/1 (lecture) : le limiteur travaille (plus de 1 dB de reduction)
//   mondj_limit_reduction dB de reduction en cours (lecture)
class MasterLimiter {
  public:
    MasterLimiter();
    ~MasterLimiter();

    // buffer stereo entrelace, en place
    void process(CSAMPLE* pBuffer, int numSamples, mixxx::audio::SampleRate sampleRate);

  private:
    std::unique_ptr<ControlObject> m_pEnabled;
    std::unique_ptr<ControlObject> m_pCeiling;
    std::unique_ptr<ControlObject> m_pAmount;
    std::unique_ptr<ControlObject> m_pActive;
    std::unique_ptr<ControlObject> m_pReduction;
    double m_compEnvDb = 0.0; // reduction du compresseur (dB, <= 0)
    double m_limGain = 1.0;   // gain du limiteur (<= 1)
    double m_holdActive = 0.0;
};

} // namespace mondj
