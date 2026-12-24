#pragma once

// DDJ-1000BOX (24 dec.) : bouton REC. L'enregistrement commence quand la musique sort au MASTER.
// Si elle joue deja, il part tout de suite ; sinon on attend le premier son. Un dixieme de
// seconde d'avant est garde en memoire, l'attaque du premier kick n'est jamais coupee.
// C++ pur : teste dans mondjmoteur_test.cpp.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace mondj {

class RecStart {
  public:
    static constexpr float kThreshold = 0.001f;    // -60 dB : plus bas, c'est du silence
    static constexpr std::size_t kBefore = 2 * 4410; // echantillons stereo gardes d'avance

    void reset() {
        m_before.clear();
    }

    // Donne un bloc stereo entrelace. Rend false tant que c'est du silence. Au premier son, rend
    // true et met dans pOut ce qu'il faut ecrire en premier (l'avance et le reste du bloc).
    bool feed(const float* pIn, std::size_t size, std::vector<float>* pOut) {
        std::size_t first = 0;
        while (first < size && !(std::abs(pIn[first]) > kThreshold)) {
            ++first;
        }
        if (first == size) {
            m_before.insert(m_before.end(), pIn, pIn + size);
            if (m_before.size() > kBefore) {
                m_before.erase(m_before.begin(), m_before.end() - kBefore);
            }
            return false;
        }
        first -= first % 2; // toujours un nombre entier de paires gauche / droite
        const std::size_t inBlock = std::min(first, kBefore);
        const std::size_t older = std::min(m_before.size(), kBefore - inBlock);
        pOut->assign(m_before.end() - static_cast<std::ptrdiff_t>(older), m_before.end());
        pOut->insert(pOut->end(), pIn + (first - inBlock), pIn + size);
        m_before.clear();
        return true;
    }

  private:
    std::vector<float> m_before;
};

} // namespace mondj
