#pragma once

// DDJ-1000BOX : changement de hauteur du PITCH (BEAT FX et COLOR FX).
// C++ pur (aucune dependance Mixxx/Qt) : teste hors ligne.
//
// Avant (jusqu'a la 632) : deux tetes de lecture a 30 ms d'ecart, toujours audibles toutes
// les deux -> chaque coup de batterie sortait en double (« deux tunes en meme temps »).
// Maintenant : UNE seule tete. Quand elle s'est trop rapprochee ou eloignee du direct, elle
// saute a un endroit ou l'onde se ressemble (correlation), avec un raccord tres court. Le saut
// evite de repeter ou d'avaler une attaque de batterie quand il a le choix.
// Hauteur normale : le son passe tel quel, sans aucun retard.

#include <algorithm>
#include <cmath>
#include <vector>

namespace mondjfx {

class PitchDsp {
  public:
    void init(double sampleRate) {
        m_sr = sampleRate;
        m_size = 1;
        while (m_size < static_cast<int>(sampleRate * 0.25)) {
            m_size *= 2;
        }
        m_mask = m_size - 1;
        m_buf[0].assign(static_cast<size_t>(m_size), 0.0f);
        m_buf[1].assign(static_cast<size_t>(m_size), 0.0f);
        m_mono.assign(static_cast<size_t>(m_size), 0.0f);
        m_low.assign(static_cast<size_t>(m_size), 0.0f);
        m_onset.assign(static_cast<size_t>(m_size), 0.0f);
        m_lpCoef = 1.0 - std::exp(-2.0 * 3.14159265358979 * 1200.0 / sampleRate);
        reset();
    }

    void reset() {
        for (auto* b : {&m_buf[0], &m_buf[1], &m_mono, &m_low, &m_onset}) {
            std::fill(b->begin(), b->end(), 0.0f);
        }
        m_w = 0;
        m_delay = 0.0;
        m_oldDelay = 0.0;
        m_fade = 0;
        m_fadeLen = 0;
        m_ratio = 1.0;
        m_lp1 = m_lp2 = 0.0;
        m_envFast = m_envSlow = m_hiFast = m_hiSlow = 0.0;
        m_wait = 0;
    }

    // ratio : 1 = hauteur normale, 2 = une octave plus haut
    void process(const float* in, float* out, int frames, double ratioTarget) {
        const double step = (ratioTarget - m_ratio) / std::max(1, frames);
        const double cFast = 1.0 - std::exp(-1.0 / (0.0015 * m_sr));
        const double cSlow = 1.0 - std::exp(-1.0 / (0.030 * m_sr));
        for (int i = 0; i < frames; ++i) {
            m_ratio += step;
            const float l = in[2 * i];
            const float r = in[2 * i + 1];
            const int w = m_w & m_mask;
            m_buf[0][w] = l;
            m_buf[1][w] = r;
            const double mono = 0.5 * (l + r);
            m_mono[w] = static_cast<float>(mono);
            m_lp1 += (mono - m_lp1) * m_lpCoef;
            m_lp2 += (m_lp1 - m_lp2) * m_lpCoef;
            m_low[w] = static_cast<float>(m_lp2);
            // attaques : montee rapide par rapport a la moyenne recente, dans les aigus (caisse,
            // hi-hat, clic du kick) ou dans l'ensemble ; 0 = rien, 4 = tres forte
            const double hi = std::abs(mono - m_lp2);
            const double all = std::abs(mono);
            m_envFast += (all - m_envFast) * cFast;
            m_envSlow += (all - m_envSlow) * cSlow;
            m_hiFast += (hi - m_hiFast) * cFast;
            m_hiSlow += (hi - m_hiSlow) * cSlow;
            const double oAll = (m_envFast - 1.6 * m_envSlow) / (m_envSlow + 0.02);
            const double oHi = (m_hiFast - 1.8 * m_hiSlow) / (m_hiSlow + 0.01);
            m_onset[w] = static_cast<float>(std::clamp(std::max(oAll, oHi), 0.0, 4.0));

            const double drift = m_ratio - 1.0;
            const bool neutral = std::abs(drift) < 1.0e-5;
            m_delay = std::max(0.0, m_delay - drift);
            m_oldDelay = std::max(0.0, m_oldDelay - drift);
            if (m_fade <= 0 && --m_wait <= 0) {
                decide(drift, neutral);
            }
            if (m_fade > 0) {
                const double x = 1.0 - static_cast<double>(m_fade) / m_fadeLen;
                const double a = 0.5 - 0.5 * std::cos(3.14159265358979 * x);
                // niveau constant : gain corrige selon la ressemblance des deux morceaux
                const double g = 1.0 / std::sqrt(std::max(0.25, a * a + (1 - a) * (1 - a) + 2 * a * (1 - a) * m_rho));
                for (int c = 0; c < 2; ++c) {
                    out[2 * i + c] = static_cast<float>(
                            g * (a * read(c, m_delay) + (1.0 - a) * read(c, m_oldDelay)));
                }
                --m_fade;
            } else {
                out[2 * i] = static_cast<float>(read(0, m_delay));
                out[2 * i + 1] = static_cast<float>(read(1, m_delay));
            }
            m_w = (m_w + 1) & m_mask;
        }
        m_ratio = ratioTarget;
    }

    double delayFrames() const {
        return m_delay;
    }
    int splices() const {
        return m_splices;
    }

  private:
    // echantillon a « d » du plus recent (0 = maintenant)
    double read(int c, double d) const {
        const std::vector<float>& b = m_buf[c];
        const int i = static_cast<int>(d);
        const double f = d - i;
        const double x0 = b[(m_w - i) & m_mask];
        if (f < 1.0e-9) {
            return x0;
        }
        const double x1 = b[(m_w - i - 1) & m_mask];
        const double xm = i > 0 ? b[(m_w - i + 1) & m_mask] : x0;
        const double x2 = b[(m_w - i - 2) & m_mask];
        // Hermite 4 points : garde les aigus mieux que l'interpolation lineaire
        const double c1 = 0.5 * (x1 - xm);
        const double c2 = xm - 2.5 * x0 + 2.0 * x1 - 0.5 * x2;
        const double c3 = 0.5 * (x2 - xm) + 1.5 * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }

    // Faut-il sauter maintenant, et ou ?
    void decide(double drift, bool neutral) {
        m_wait = static_cast<int>(0.0008 * m_sr);
        m_tour = (m_tour + 1) & 3; // les sauts facultatifs sont cherches 4 fois moins souvent
        const double fadeSec = 0.007;
        if (neutral) {
            if (m_delay > 0.0) {
                splice(0.0, 0.0, fadeSec); // retour au direct
            }
            return;
        }
        if (drift > 0) {
            // plus aigu : la tete rattrape le direct, il faut reculer. On garde un peu d'avance
            // pour voir venir les attaques.
            const double dMin = kAvance * m_sr + drift * fadeSec * m_sr * 1.1;
            const double from = m_delay + 0.005 * m_sr;
            const double to = std::max(from, m_delay + 0.034 * m_sr);
            if (m_delay < dMin) {
                splice(from, to, fadeSec);
                return;
            }
            if (m_delay < kZone * m_sr) {
                // une attaque arrive, pas encore lue : on recule AVANT, pour qu'elle ne soit
                // jouee qu'une fois et qu'il reste ensuite toute la marge
                const int ahead = nextAttack();
                if (ahead >= 0) {
                    const double fade = std::min(fadeSec, ahead / (m_ratio * m_sr));
                    if (fade > 0.0008) {
                        splice(from, to, fade);
                    }
                    return;
                }
            }
            if (m_tour == 0 && m_delay < dMin + 0.006 * m_sr) {
                splice(from, to, fadeSec, 0.93);
            }
        } else {
            // plus grave : la tete prend du retard, il faut avancer
            const double to = m_delay - 0.003 * m_sr;
            if (m_delay > 0.042 * m_sr) {
                splice(0.0, to, fadeSec);
            } else if (m_tour == 0 && m_delay > 0.018 * m_sr) {
                splice(0.0, to - 0.006 * m_sr, fadeSec, m_delay > 0.030 * m_sr ? 0.75 : 0.93);
            }
        }
    }

    // Distance (echantillons) entre la tete et la prochaine attaque deja recue ; -1 si aucune
    int nextAttack() const {
        for (int k = static_cast<int>(m_delay); k >= 0; k -= 4) {
            if (m_onset[(m_w - k) & m_mask] > kSeuil) {
                return static_cast<int>(m_delay) - k;
            }
        }
        return -1;
    }

    void splice(double from, double to, double fadeSec, double minScore = -1e9) {
        const int cur = static_cast<int>(m_delay);
        // Le raccord dure ~7 ms : on compare le passe recent de chaque endroit (~11 ms)
        const int len = static_cast<int>(0.011 * m_sr);
        int best = static_cast<int>(from);
        double bestScore = -1e9, bestRho = 0.0;
        if (to > from) {
            const int coarse = std::max(1, static_cast<int>(m_sr / 11025.0));
            double curE = 1e-9;
            for (int k = 0; k < len; k += coarse) {
                const double v = m_low[(m_w - cur - k) & m_mask];
                curE += v * v;
            }
            for (int d = static_cast<int>(from); d <= static_cast<int>(to); d += coarse) {
                double xy = 0.0, yy = 1e-9;
                for (int k = 0; k < len; k += coarse) {
                    const double a = m_low[(m_w - cur - k) & m_mask];
                    const double b = m_low[(m_w - d - k) & m_mask];
                    xy += a * b;
                    yy += b * b;
                }
                // (dans le silence les deux morceaux se valent : ressemblance parfaite)
                const double rho = (2 * xy + kSilence) / (curE + yy + kSilence);
                const double score = rho - attackPenalty(cur, d, static_cast<int>(fadeSec * m_sr));
                if (score > bestScore) {
                    bestScore = score;
                    best = d;
                }
            }
            // affinage a l'echantillon pres, sur tout le spectre
            const int lo = std::max(static_cast<int>(from), best - coarse * 2);
            const int hi = std::min(static_cast<int>(to), best + coarse * 2);
            double fineBest = -1e9;
            for (int d = lo; d <= hi; ++d) {
                double xy = 0.0, xx = 1e-9, yy = 1e-9;
                for (int k = 0; k < len; k += 2) {
                    const double a = m_mono[(m_w - cur - k) & m_mask];
                    const double b = m_mono[(m_w - d - k) & m_mask];
                    xy += a * b;
                    xx += a * a;
                    yy += b * b;
                }
                const double rho = (2 * xy + kSilence) / (xx + yy + kSilence);
                if (rho > fineBest) {
                    fineBest = rho;
                    best = d;
                    bestRho = rho;
                }
            }
            if (bestScore < minScore) {
                return; // pas encore un bon endroit : on attend un peu
            }
        }
        m_oldDelay = m_delay;
        m_delay = best + (m_delay - cur);
        if (to <= from) {
            m_delay = from;
        }
        m_rho = std::clamp(bestRho, 0.0, 1.0);
        m_fadeLen = std::max(8, static_cast<int>(fadeSec * m_sr));
        m_fade = m_fadeLen;
        ++m_splices;
    }

    // Une attaque entre les deux endroits serait repetee (plus aigu) ou avalee (plus grave)
    double attackPenalty(int a, int b, int fade) const {
        const int lo = std::max(0, std::min(a, b) - fade), hi = std::max(a, b);
        double peak = 0.0;
        const int st = std::max(1, static_cast<int>(m_sr / 2205.0));
        for (int k = lo; k <= hi; k += st) {
            peak = std::max(peak, static_cast<double>(m_onset[(m_w - k) & m_mask]));
        }
        return kAttack * peak;
    }

  public:
    double kAttack = 0.6;
    double kSilence = 1.0e-4;
    double kSeuil = 0.5;
    double kAvance = 0.005; // s
    double kZone = 0.022;   // s

  private:
    double m_sr = 44100;
    int m_size = 0;
    int m_mask = 0;
    int m_w = 0;
    std::vector<float> m_buf[2];
    std::vector<float> m_mono, m_low, m_onset;
    double m_lpCoef = 0.1;
    double m_lp1 = 0, m_lp2 = 0;
    double m_envFast = 0, m_envSlow = 0, m_hiFast = 0, m_hiSlow = 0;
    double m_ratio = 1.0;
    double m_delay = 0, m_oldDelay = 0;
    double m_rho = 0;
    int m_fade = 0, m_fadeLen = 0;
    int m_wait = 0;
    int m_tour = 0;
    int m_splices = 0;
};

} // namespace mondjfx
