#include "mondj/masterlimiter.h"

#include <algorithm>
#include <cmath>

#include "control/controlobject.h"

namespace mondj {

namespace {
const QString kGroup = QStringLiteral("[Main]");
} // namespace

MasterLimiter::MasterLimiter()
        : m_pEnabled(std::make_unique<ControlObject>(
                  ConfigKey(kGroup, QStringLiteral("mondj_limit_enabled")), true, false, true, 1.0)),
          m_pCeiling(std::make_unique<ControlObject>(
                  ConfigKey(kGroup, QStringLiteral("mondj_limit_ceiling")), true, false, true, 6.0)),
          m_pAmount(std::make_unique<ControlObject>(
                  ConfigKey(kGroup, QStringLiteral("mondj_limit_amount")), true, false, true, 0.35)),
          m_pActive(std::make_unique<ControlObject>(
                  ConfigKey(kGroup, QStringLiteral("mondj_limit_active")))),
          m_pReduction(std::make_unique<ControlObject>(
                  ConfigKey(kGroup, QStringLiteral("mondj_limit_reduction")))) {
    m_pActive->setReadOnly();
    m_pReduction->setReadOnly();
}

MasterLimiter::~MasterLimiter() = default;

void MasterLimiter::process(CSAMPLE* pBuffer, int numSamples, mixxx::audio::SampleRate sampleRate) {
    const double sr = sampleRate.isValid() ? sampleRate.toDouble() : 44100.0;
    if (m_pEnabled->get() < 0.5 || numSamples < 2) {
        m_compEnvDb = 0.0;
        m_limGain = 1.0;
        m_pActive->forceSet(0.0);
        m_pReduction->forceSet(0.0);
        return;
    }
    // plafond : +6 sur le vu-metre = 0 dBFS (le maximum numerique), 0 = -6 dBFS
    const double ceilingDb = std::clamp(m_pCeiling->get(), 0.0, 6.0) - 6.0 - 0.1;
    const double ceilingLin = std::pow(10.0, ceilingDb / 20.0);
    const double amount = std::clamp(m_pAmount->get(), 0.0, 1.0);
    // compression : seuil de 0 a 12 dB sous le plafond, rapport de 1:1 a 4:1, genou doux
    const double thresholdDb = ceilingDb - 1.0 - amount * 12.0;
    const double slope = 1.0 / (1.0 + 3.0 * amount) - 1.0; // < 0
    const double kneeDb = 6.0;
    const double attack = std::exp(-1.0 / (0.005 * sr));
    const double release = std::exp(-1.0 / (0.150 * sr));
    const double limRelease = 1.0 - std::exp(-1.0 / (0.080 * sr));
    double maxReductionDb = 0.0;
    for (int i = 0; i + 1 < numSamples; i += 2) {
        const double l = pBuffer[i];
        const double r = pBuffer[i + 1];
        const double peak = std::max(std::abs(l), std::abs(r));
        // 1. compresseur
        double targetDb = 0.0;
        if (amount > 0.001 && peak > 1e-6) {
            const double over = 20.0 * std::log10(peak) - thresholdDb;
            if (over > kneeDb / 2.0) {
                targetDb = slope * over;
            } else if (over > -kneeDb / 2.0) {
                const double k = over + kneeDb / 2.0;
                targetDb = slope * k * k / (2.0 * kneeDb);
            }
        }
        const double coef = targetDb < m_compEnvDb ? attack : release;
        m_compEnvDb = coef * m_compEnvDb + (1.0 - coef) * targetDb;
        const double compGain = std::pow(10.0, m_compEnvDb / 20.0);
        // 2. limiteur : attaque instantanee, rien ne depasse le plafond
        const double p2 = peak * compGain;
        const double needed = p2 > ceilingLin ? ceilingLin / p2 : 1.0;
        m_limGain = std::min(needed, m_limGain + (1.0 - m_limGain) * limRelease);
        const double g = compGain * m_limGain;
        pBuffer[i] = static_cast<CSAMPLE>(l * g);
        pBuffer[i + 1] = static_cast<CSAMPLE>(r * g);
        maxReductionDb = std::min(maxReductionDb, m_compEnvDb + 20.0 * std::log10(std::max(m_limGain, 1e-6)));
    }
    // voyant : allume des 1 dB de reduction, garde allume 300 ms pour etre visible
    const double bufSec = numSamples / 2.0 / sr;
    if (maxReductionDb < -1.0) {
        m_holdActive = 0.3;
    } else {
        m_holdActive = std::max(0.0, m_holdActive - bufSec);
    }
    m_pActive->forceSet(m_holdActive > 0.0 ? 1.0 : 0.0);
    m_pReduction->forceSet(-maxReductionDb);
}

} // namespace mondj
