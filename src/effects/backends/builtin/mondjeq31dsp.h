#pragma once

// DDJ-1000BOX : egaliseur principal 31 bandes (tiers d'octave ISO, 20 Hz a 20 kHz), place APRES
// le limiteur (choix du DJ, 24 dec. 12 h 02). C++ pur : teste dans mondj/banc-eq et dans les tests.
//
// Deux choses qu'un egaliseur graphique simple fait mal :
// - les bandes voisines debordent l'une sur l'autre : trois curseurs a +6 donnent +9. Ici, les
//   filtres sont calcules ensemble pour que la courbe passe VRAIMENT par les curseurs ;
// - apres le limiteur, une bande montee peut saturer la sortie. Le volume general baisse juste
//   de la hauteur du sommet de la courbe. Que des baisses = volume inchange.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace mondjeq {

constexpr int kBands = 31;
constexpr double kPi = 3.14159265358979323846;
constexpr double kRangeDb = 12.0;
constexpr std::array<double, kBands> kFrequencies{20, 25, 31.5, 40, 50, 63, 80, 100, 125, 160,
        200, 250, 315, 400, 500, 630, 800, 1000, 1250, 1600, 2000, 2500, 3150, 4000, 5000, 6300,
        8000, 10000, 12500, 16000, 20000};
using Gains = std::array<double, kBands>;

struct Biquad {
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
};

class Curve {
  public:
    void setSampleRate(double sampleRate) {
        m_sampleRate = sampleRate;
        for (int i = 0; i < kBands; ++i) {
            const double w = 2.0 * kPi * std::min(kFrequencies[i], 0.46 * sampleRate) / sampleRate;
            m_cos[i] = std::cos(w);
            m_alpha[i] = std::sin(w) / (2.0 * kQ);
            m_tan[i] = point(w);
            m_centre[i] = point(w);
        }
        for (int i = 0; i < kGrid; ++i) {
            const double hz = 18.0 * std::pow(0.47 * sampleRate / 18.0, i / (kGrid - 1.0));
            m_grid[i] = point(2.0 * kPi * hz / sampleRate);
        }
        // ce que chaque filtre fait chez ses voisins, puis l'inverse de ce tableau
        std::array<std::array<double, 2 * kBands>, kBands> m{};
        for (int j = 0; j < kBands; ++j) {
            for (int i = 0; i < kBands; ++i) {
                m[i][j] = 10.0 * std::log10(power(j, kProbeDb, m_centre[i])) / kProbeDb;
            }
        }
        for (int i = 0; i < kBands; ++i) {
            m[i][kBands + i] = 1.0;
        }
        for (int c = 0; c < kBands; ++c) {
            int best = c;
            for (int r = c + 1; r < kBands; ++r) {
                if (std::abs(m[r][c]) > std::abs(m[best][c])) {
                    best = r;
                }
            }
            std::swap(m[c], m[best]);
            const double inv = 1.0 / m[c][c];
            for (double& v : m[c]) {
                v *= inv;
            }
            for (int r = 0; r < kBands; ++r) {
                if (r != c) {
                    const double k = m[r][c];
                    for (int x = 0; x < 2 * kBands; ++x) {
                        m[r][x] -= k * m[c][x];
                    }
                }
            }
        }
        for (int i = 0; i < kBands; ++i) {
            for (int j = 0; j < kBands; ++j) {
                m_inverse[i][j] = m[i][kBands + j];
            }
        }
    }

    double sampleRate() const {
        return m_sampleRate;
    }

    // Les curseurs (dB) -> les filtres. Une memoire allouee nulle part.
    void solve(const Gains& wanted) {
        Gains gain{};
        apply(wanted, &gain);
        for (int pass = 0; pass < 2; ++pass) {
            build(gain);
            Gains error{};
            for (int i = 0; i < kBands; ++i) {
                error[i] = wanted[i] - total(m_centre[i]);
            }
            apply(error, &gain);
        }
        for (double& g : gain) {
            g = std::clamp(g, -24.0, 24.0);
        }
        build(gain);
        double top = 0.0;
        for (double t : m_grid) {
            top = std::max(top, total(t));
        }
        for (double t : m_centre) {
            top = std::max(top, total(t));
        }
        m_volumeDb = top > 0.01 ? -top - 0.05 : 0.0;
    }

    const Biquad& band(int i) const {
        return m_filters[static_cast<std::size_t>(i)];
    }
    // Baisse du volume general (0 ou moins)
    double volumeDb() const {
        return m_volumeDb;
    }
    // Hauteur de la courbe, sans la baisse de volume
    double responseDb(double hz) const {
        return total(point(2.0 * kPi * hz / m_sampleRate));
    }

  private:
    static constexpr double kQ = 4.318;     // tiers d'octave
    static constexpr double kProbeDb = 6.0;
    static constexpr int kGrid = 256;
    // Hauteur d'un filtre, par sa formule analogique : exacte a toutes les vitesses (la formule
    // directe sur les coefficients perd toute precision dans les graves a 96 kHz).
    static double point(double w) {
        return std::tan(0.5 * w);
    }
    double power(int i, double gainDb, double t) const {
        const double a = std::pow(10.0, gainDb / 40.0);
        return power(t / m_tan[static_cast<std::size_t>(i)], a);
    }
    static double power(double x, double a) {
        const double u = (1.0 - x * x) * (1.0 - x * x);
        const double v = x * x / (kQ * kQ);
        return (u + v * a * a) / (u + v / (a * a));
    }
    Biquad filter(int i, double gainDb) const {
        const std::size_t n = static_cast<std::size_t>(i);
        const double a = std::pow(10.0, gainDb / 40.0);
        const double inv = 1.0 / (1.0 + m_alpha[n] / a);
        Biquad f;
        f.b0 = (1.0 + m_alpha[n] * a) * inv;
        f.b1 = -2.0 * m_cos[n] * inv;
        f.b2 = (1.0 - m_alpha[n] * a) * inv;
        f.a1 = f.b1;
        f.a2 = (1.0 - m_alpha[n] / a) * inv;
        return f;
    }
    void apply(const Gains& in, Gains* pOut) const {
        for (int i = 0; i < kBands; ++i) {
            for (int j = 0; j < kBands; ++j) {
                (*pOut)[i] += m_inverse[i][j] * in[j];
            }
        }
    }
    void build(const Gains& gain) {
        for (int i = 0; i < kBands; ++i) {
            m_filters[i] = filter(i, gain[i]);
            m_amp[i] = std::pow(10.0, gain[i] / 40.0);
        }
    }
    double total(double t) const {
        double product = 1.0;
        for (std::size_t i = 0; i < kBands; ++i) {
            product *= power(t / m_tan[i], m_amp[i]);
        }
        return 10.0 * std::log10(product);
    }

    double m_sampleRate = 0.0;
    std::array<double, kBands> m_cos{}, m_alpha{}, m_tan{}, m_amp{}, m_centre{};
    std::array<double, kGrid> m_grid{};
    std::array<std::array<double, kBands>, kBands> m_inverse{};
    std::array<Biquad, kBands> m_filters{};
    double m_volumeDb = 0.0;
};

class Eq31 {
  public:
    void reset() {
        m_state = {};
        m_gains.fill(0.0);
        m_volume = 1.0;
        m_flat = true;
    }

    // Un bloc stereo entrelace. pIn et pOut peuvent etre le meme bloc.
    void process(const float* pIn, float* pOut, int frames, double sampleRate, const Gains& wanted) {
        bool changed = false;
        if (sampleRate != m_curve.sampleRate()) {
            m_curve.setSampleRate(sampleRate);
            changed = true;
        }
        // les curseurs glissent en 40 ms environ : pas de craquement
        const double slide = 1.0 - std::exp(-frames / (0.040 * sampleRate));
        bool flat = true;
        for (int i = 0; i < kBands; ++i) {
            const double target = std::clamp(wanted[i], -kRangeDb, kRangeDb);
            const double gap = target - m_gains[i];
            if (gap != 0.0) {
                m_gains[i] = std::abs(gap) < 0.01 ? target : m_gains[i] + gap * slide;
                changed = true;
            }
            flat = flat && m_gains[i] == 0.0;
        }
        if (flat && m_flat && m_volume == 1.0) {
            if (pIn != pOut) {
                std::copy(pIn, pIn + 2 * frames, pOut); // a plat : le son est intact
            }
            return;
        }
        if (changed) {
            m_curve.solve(m_gains);
        }
        const double volumeEnd = std::pow(10.0, m_curve.volumeDb() / 20.0);
        const double volumeStep = (volumeEnd - m_volume) / frames;
        for (int n = 0; n < frames; ++n) {
            m_volume += volumeStep;
            for (int c = 0; c < 2; ++c) {
                double x = pIn[2 * n + c] * m_volume;
                for (int i = 0; i < kBands; ++i) {
                    const Biquad& f = m_curve.band(i);
                    auto& z = m_state[c][i];
                    const double y = f.b0 * x + z[0];
                    z[0] = f.b1 * x - f.a1 * y + z[1];
                    z[1] = f.b2 * x - f.a2 * y;
                    x = y;
                }
                pOut[2 * n + c] = static_cast<float>(x);
            }
        }
        m_volume = volumeEnd;
        m_flat = flat;
        if (flat) {
            m_state = {}; // tous les filtres sont neutres : rien a garder
        }
    }

  private:
    Curve m_curve;
    std::array<std::array<std::array<double, 2>, kBands>, 2> m_state{};
    Gains m_gains{};
    double m_volume = 1.0;
    bool m_flat = true;
};

} // namespace mondjeq
