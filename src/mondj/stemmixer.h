#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <memory>
#include <mutex>
#include <utility>
#include <vector>

namespace mondj {

/// Ordre des stems (standard NI, celui des pads et de la skin) : Drums, Bass, Other, Vocals.
enum StemIndex { kStemDrums = 0, kStemBass = 1, kStemOther = 2, kStemVocals = 3, kStemCount = 4 };

/// Stems d'une chanson, en memoire. Trois seulement : Other = chanson - (drums + bass + vocals),
/// donc les quatre ensemble redonnent TOUJOURS la chanson exacte.
struct StemData {
    static constexpr int kChannels = 6;      // drums G D, bass G D, vocals G D
    static constexpr float kScale = 2.0f / 32768.0f; // fichiers ecrits a -6 dB : les pics passent
    std::uint64_t key = 0;                   // chanson a laquelle ils appartiennent
    std::int64_t frames = 0;
    std::vector<std::int16_t> pcm;           // frames x kChannels
};

/// Un par lecteur de fichier. La chanson originale est lue comme d'habitude ; on enleve seulement ce
/// qui est coupe : sortie = gO.chanson + (gD-gO).drums + (gB-gO).bass + (gV-gO).vocals.
/// Tous les stems a 1 : rien n'est calcule, le son est la chanson d'origine bit a bit.
class StemMixer {
  public:
    // ---- fil de l'interface ----

    /// Une autre chanson va etre chargee : les stems de l'ancienne ne servent plus.
    void expect(std::uint64_t key) {
        const std::lock_guard<std::mutex> lock(m_mutex);
        m_expected = key;
        swapLocked(nullptr);
    }
    /// Faux si le deck a change de chanson entre-temps.
    bool publish(std::shared_ptr<const StemData> pData) {
        const std::lock_guard<std::mutex> lock(m_mutex);
        if (!pData || pData->key != m_expected || pData->frames <= 0 ||
                static_cast<std::int64_t>(pData->pcm.size()) < pData->frames * StemData::kChannels) {
            return false;
        }
        swapLocked(std::move(pData));
        return true;
    }
    /// Les stems de la chanson chargee sont en place.
    bool ready() const {
        return m_pActive.load(std::memory_order_acquire) != nullptr;
    }
    /// Chanson annoncee par le lecteur (0 : aucune).
    std::uint64_t expected() {
        const std::lock_guard<std::mutex> lock(m_mutex);
        return m_expected;
    }
    /// Libere les anciens stems, une fois certain que le moteur audio ne les lit plus.
    void purge() {
        const std::lock_guard<std::mutex> lock(m_mutex);
        purgeLocked();
    }

    // ---- fil audio (aucun verrou, aucune allocation) ----

    void setGain(int stem, float gain) {
        m_target[stem] = gain;
    }
    /// Stem choisi pour recevoir les effets (utilise seulement par processSplit).
    void setFx(int stem, bool fx) {
        m_fxTarget[stem] = fx ? 1.0f : 0.0f;
    }
    /// Comme process(), mais rend deux sons : [0,1] ce qui va dans les effets, [2,3] le reste.
    /// Leur somme est exactement ce que process() aurait donne. pOut : nFrames x 4.
    void processSplit(const float* pIn, float* pOut, std::int64_t firstFrame, int nFrames, int from, int to, bool reverse, double sampleRate) {
        const StemData* const pData = m_pActive.load(std::memory_order_acquire);
        if (!m_wasSplit) { // le fondu d'entree est fait par EngineBuffer
            m_wasSplit = true;
            m_gain = m_target;
            m_fx = m_fxTarget;
        }
        const float step = static_cast<float>(1.0 / (kRampSec * std::max(8000.0, sampleRate)));
        for (int i = 0; i < nFrames; ++i) {
            float* const o = pOut + 4 * i;
            if (i < from || i >= to) {
                o[0] = o[1] = o[2] = o[3] = 0.0f;
                continue;
            }
            float fx[kStemCount];
            float dry[kStemCount];
            for (int s = 0; s < kStemCount; ++s) {
                m_gain[s] += std::clamp(m_target[s] - m_gain[s], -step, step);
                m_fx[s] += std::clamp(m_fxTarget[s] - m_fx[s], -step, step);
                fx[s] = m_gain[s] * m_fx[s];
                dry[s] = m_gain[s] * (1.0f - m_fx[s]);
            }
            if (!pData) { // les stems viennent d'etre enleves (chargement) : tout passe comme avant
                o[0] = pIn[2 * i];
                o[1] = pIn[2 * i + 1];
                o[2] = o[3] = 0.0f;
                continue;
            }
            const std::int64_t f = reverse ? firstFrame + nFrames - 1 - i : firstFrame + i;
            const std::int16_t* const p = f >= 0 && f < pData->frames
                    ? &pData->pcm[static_cast<std::size_t>(f) * StemData::kChannels]
                    : nullptr;
            for (int c = 0; c < 2; ++c) {
                const float in = pIn[2 * i + c];
                o[c] = in * fx[kStemOther];
                o[2 + c] = in * dry[kStemOther];
                if (p) {
                    const float d = p[c] * StemData::kScale;
                    const float b = p[2 + c] * StemData::kScale;
                    const float v = p[4 + c] * StemData::kScale;
                    o[c] += (fx[kStemDrums] - fx[kStemOther]) * d + (fx[kStemBass] - fx[kStemOther]) * b +
                            (fx[kStemVocals] - fx[kStemOther]) * v;
                    o[2 + c] += (dry[kStemDrums] - dry[kStemOther]) * d + (dry[kStemBass] - dry[kStemOther]) * b +
                            (dry[kStemVocals] - dry[kStemOther]) * v;
                }
            }
        }
    }
    /// pBuffer : image complete de nFrames stereo ; seules [from, to[ contiennent de la musique.
    /// firstFrame : position dans le fichier de la premiere image lue (la plus petite).
    void process(float* pBuffer, std::int64_t firstFrame, int nFrames, int from, int to, bool reverse, double sampleRate) {
        const StemData* const pData = m_pActive.load(std::memory_order_acquire);
        m_wasSplit = false;
        if (!pData) {
            m_gain.fill(1.0f);
            return;
        }
        if (m_gain == m_target && std::all_of(m_gain.begin(), m_gain.end(), [](float g) { return g == 1.0f; })) {
            return;
        }
        const float step = static_cast<float>(1.0 / (kRampSec * std::max(8000.0, sampleRate)));
        for (int i = from; i < to; ++i) {
            for (int s = 0; s < kStemCount; ++s) {
                m_gain[s] += std::clamp(m_target[s] - m_gain[s], -step, step);
            }
            const std::int64_t f = reverse ? firstFrame + nFrames - 1 - i : firstFrame + i;
            const float other = m_gain[kStemOther];
            float left = pBuffer[2 * i] * other;
            float right = pBuffer[2 * i + 1] * other;
            if (f >= 0 && f < pData->frames) {
                const std::int16_t* const p = &pData->pcm[static_cast<std::size_t>(f) * StemData::kChannels];
                const float d = (m_gain[kStemDrums] - other) * StemData::kScale;
                const float b = (m_gain[kStemBass] - other) * StemData::kScale;
                const float v = (m_gain[kStemVocals] - other) * StemData::kScale;
                left += d * p[0] + b * p[2] + v * p[4];
                right += d * p[1] + b * p[3] + v * p[5];
            }
            pBuffer[2 * i] = left;
            pBuffer[2 * i + 1] = right;
        }
    }

  private:
    static constexpr double kRampSec = 0.008; // couper ou remettre un stem : 8 ms, sans clic
    using Clock = std::chrono::steady_clock;

    void swapLocked(std::shared_ptr<const StemData> pData) {
        m_pActive.store(pData.get(), std::memory_order_release);
        if (m_pOwner) {
            m_old.emplace_back(Clock::now(), std::move(m_pOwner));
        }
        m_pOwner = std::move(pData);
        purgeLocked();
    }
    void purgeLocked() {
        const auto limit = Clock::now() - std::chrono::seconds(3);
        m_old.erase(std::remove_if(m_old.begin(), m_old.end(), [&](const auto& o) { return o.first < limit; }), m_old.end());
    }

    std::atomic<const StemData*> m_pActive{nullptr};
    std::array<float, kStemCount> m_target{1.0f, 1.0f, 1.0f, 1.0f};
    std::array<float, kStemCount> m_gain{1.0f, 1.0f, 1.0f, 1.0f};
    std::array<float, kStemCount> m_fxTarget{1.0f, 1.0f, 1.0f, 1.0f};
    std::array<float, kStemCount> m_fx{1.0f, 1.0f, 1.0f, 1.0f};
    bool m_wasSplit = false;
    std::mutex m_mutex;
    std::uint64_t m_expected = 0;
    std::shared_ptr<const StemData> m_pOwner;
    std::vector<std::pair<Clock::time_point, std::shared_ptr<const StemData>>> m_old;
};

} // namespace mondj
