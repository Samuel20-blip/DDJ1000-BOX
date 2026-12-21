#pragma once

// DDJ-1000BOX : traitement des BEAT FX de la roulette, reproduits d'apres des
// enregistrements de Virtual DJ (meme son de test, memes reglages).
// C++ pur (aucune dependance Mixxx/Qt) : teste hors ligne contre ces enregistrements.
//
// Mesures de reference (Virtual DJ, BEAT 1/2 sauf indication, LEVEL/DEPTH a 50 %) :
//  ECHO         repetitions exactement au BEAT, -6 dB chacune, la 1re a -6 dB ; meme son G/D.
//               A 100 % : la musique est remplacee par une boucle qui ne s'eteint jamais.
//  LOW CUT ECHO comme ECHO, repetitions sans basses ; a 100 % le son d'origine est coupe et
//               les echos s'eteignent lentement (~0,7 dB/s).
//  MT DELAY     7 repetitions rapprochees (1/4 du BEAT), -6,5 a -13 dB, pas de retour ;
//               plus fort vers 100 %, silence complet a 100 %.
//  SPIRAL       repetitions diffuses avec resonance 300-600 Hz ; a 100 % la boucle tient
//               puis s'eteint (~5 dB/s).
//  REVERB       queue ~1,8 s des le debut, large en stereo.
//  TRANS        coupure carree : ouvert la 1re moitie de chaque BEAT (sur le temps), coupure
//               totale, bords < 10 ms, +3 dB quand c'est ouvert (a 100 %).
//  FLANGER      un balayage par BEAT, retard 0,15 -> 8 ms, creux -19 dB, pics +5 dB.
//  PHASER       un balayage par BEAT, creux de 0,5 a 9 kHz, -22 dB, pics +6 dB.
//  ENIGMA JET   resonance etroite qui balaie 0,6-2 kHz (un cycle = BEAT/4), le reste atteint.
//  ROLL / SLIP ROLL  vraie boucle exacte de la longueur du BEAT, captee a l'appui.
//  MOBIUS SAW/TRI  (mesure 21 dec.) : un son qui monte sans fin (ton de Shepard) AJOUTE a la
//               musique, partiels a l'octave (~300/600/1200/2400 Hz), une octave en 5 s (SAW)
//               ou 2,5 s (TRI) ; a 50 % environ -10 dB sous la musique.

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace mondjfx {

#ifndef MONDJ_ENIGMA_DRYPOW
#define MONDJ_ENIGMA_DRYPOW 5.0
#endif
constexpr double kEnigmaDryPow = MONDJ_ENIGMA_DRYPOW;

enum Mode {
    kLowCutEcho = 0,
    kEcho = 1,
    kMtDelay = 2,
    kSpiral = 3,
    kReverb = 4,
    kTrans = 5,
    kEnigmaJet = 6,
    kFlanger = 7,
    kPhaser = 8,
    kSlipRoll = 9,
    kRoll = 10,
    kMobiusSaw = 11,
    kMobiusTri = 12,
    kVinyl = 13, // bruit de vinyle (craquements + souffle) qui suit la vitesse du deck
    kNumModes = 14,
};

constexpr double kPi = 3.14159265358979323846;

inline double dbToGain(double db) {
    return std::pow(10.0, db / 20.0);
}

// filtre biquad (RBJ), un par canal
struct Biquad {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double z1 = 0, z2 = 0;
    void reset() {
        z1 = z2 = 0;
    }
    inline double process(double x) {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void setHighPass(double f, double q, double sr) {
        const double w = 2 * kPi * f / sr, c = std::cos(w), s = std::sin(w), al = s / (2 * q);
        const double a0 = 1 + al;
        b0 = (1 + c) / 2 / a0;
        b1 = -(1 + c) / a0;
        b2 = (1 + c) / 2 / a0;
        a1 = -2 * c / a0;
        a2 = (1 - al) / a0;
    }
    void setPeak(double f, double q, double gainDb, double sr) {
        const double A = std::pow(10.0, gainDb / 40.0);
        const double w = 2 * kPi * f / sr, c = std::cos(w), s = std::sin(w), al = s / (2 * q);
        const double a0 = 1 + al / A;
        b0 = (1 + al * A) / a0;
        b1 = -2 * c / a0;
        b2 = (1 - al * A) / a0;
        a1 = -2 * c / a0;
        a2 = (1 - al / A) / a0;
    }
    void setHighShelf(double f, double gainDb, double sr) {
        const double A = std::pow(10.0, gainDb / 40.0);
        const double w = 2 * kPi * f / sr, c = std::cos(w), s = std::sin(w);
        const double al = s / 2 * std::sqrt(2.0);
        const double sa = 2 * std::sqrt(A) * al;
        const double a0 = (A + 1) - (A - 1) * c + sa;
        b0 = A * ((A + 1) + (A - 1) * c + sa) / a0;
        b1 = -2 * A * ((A - 1) + (A + 1) * c) / a0;
        b2 = A * ((A + 1) + (A - 1) * c - sa) / a0;
        a1 = 2 * ((A - 1) - (A + 1) * c) / a0;
        a2 = ((A + 1) - (A - 1) * c - sa) / a0;
    }
    void setBandPass(double f, double q, double sr) { // gain 0 dB au centre
        const double w = 2 * kPi * f / sr, c = std::cos(w), s = std::sin(w), al = s / (2 * q);
        const double a0 = 1 + al;
        b0 = al / a0;
        b1 = 0;
        b2 = -al / a0;
        a1 = -2 * c / a0;
        a2 = (1 - al) / a0;
    }
};

// ligne a retard d'un canal, lecture fractionnaire
struct DelayLine {
    std::vector<float> buf;
    int w = 0;
    void init(int size) {
        buf.assign(static_cast<size_t>(std::max(size, 4)), 0.0f);
        w = 0;
    }
    void clear() {
        std::fill(buf.begin(), buf.end(), 0.0f);
        w = 0;
    }
    inline void write(double x) {
        buf[static_cast<size_t>(w)] = static_cast<float>(x);
        w = (w + 1) % static_cast<int>(buf.size());
    }
    // retard en echantillons (>= 1), lu AVANT l'ecriture de l'echantillon courant
    inline double read(double d) const {
        const int n = static_cast<int>(buf.size());
        d = std::clamp(d, 1.0, static_cast<double>(n - 2));
        double pos = w - d;
        while (pos < 0) {
            pos += n;
        }
        const int i0 = static_cast<int>(pos);
        const double fr = pos - i0;
        const int i1 = (i0 + 1) % n;
        return buf[static_cast<size_t>(i0)] * (1.0 - fr) + buf[static_cast<size_t>(i1)] * fr;
    }
};

// passe-tout du 1er ordre (phaser)
struct AllPass1 {
    double z = 0;
    inline double process(double x, double a) {
        const double y = -a * x + z;
        z = x + a * y;
        return y;
    }
};

class BeatFx {
  public:
    void init(double sampleRate) {
        m_sr = sampleRate;
        const int big = static_cast<int>(sampleRate * kMaxSeconds) + 8;
        for (int c = 0; c < 2; ++c) {
            m_delay[c].init(big);
            for (int i = 0; i < 8; ++i) {
                m_fdn[c][i].init(static_cast<int>(sampleRate * 0.12) + 8);
            }
            m_diff1[c].init(static_cast<int>(sampleRate * 0.05) + 8);
            m_diff2[c].init(static_cast<int>(sampleRate * 0.05) + 8);
            m_comb[c].init(static_cast<int>(sampleRate * 0.1) + 8);
        }
        configureFilters();
        for (int c = 0; c < 2; ++c) {
            for (int k = 0; k < 8; ++k) {
                m_fdnLen[c][k] = kFdnMs[k] * (1.0 + 0.013 * c) * 0.001 * sampleRate;
                m_fdnGain[c][k] = std::pow(10.0, -3.0 * m_fdnLen[c][k] / (kRt60 * sampleRate));
            }
        }
        reset();
    }

    void reset() {
        for (int c = 0; c < 2; ++c) {
            m_delay[c].clear();
            m_hp[c].reset();
            m_peak[c].reset();
            m_bp[c].reset();
            m_bp2[c].reset();
            for (auto& ap : m_ap[c]) {
                ap.z = 0;
            }
            for (int i = 0; i < 8; ++i) {
                m_fdn[c][i].clear();
                m_fdnLp[c][i] = 0;
            }
            m_diff1[c].clear();
            m_diff2[c].clear();
            m_comb[c].clear();
            m_phFb[c] = 0;
        }
        m_delaySmooth = -1;
        m_lfoPhase = 0;
        m_freePos = 0;
        m_gateGain = 1;
        m_loopLen = 0;
        m_loopRec = 0;
        m_loopPos = 0;
        m_loopBeats = -1;
        m_levelSmooth = -1;
    }

    // Traite un bloc stereo entrelace.
    //  mode     : Mode
    //  beats    : valeur BEAT (1/16 ... 32)
    //  level    : LEVEL/DEPTH 0..1
    //  beatSec  : duree d'un temps (s) ; <= 0 -> 120 BPM
    //  beatPos  : position dans les temps au debut du bloc (en temps, >= 0) ; < 0 si inconnue
    //  on       : effet audible. Eteint, l'effet tourne quand meme : la memoire des echos
    //             continue d'enregistrer la musique (comme Virtual DJ : a 100 %, l'echo gele
    //             aussitot le dernier temps entendu).
    void process(const float* in, float* out, int frames, int mode, double beats, double level,
            double beatSec, double beatPos, bool on = true) {
        if (on && !m_wasOn && (mode == kSlipRoll || mode == kRoll)) {
            m_loopBeats = -1; // nouvelle boucle a chaque appui
        }
        const bool tailMode = mode == kEcho || mode == kLowCutEcho || mode == kSpiral ||
                mode == kMtDelay || mode == kReverb;
        if (on != m_wasOn) {
            m_wasOn = on;
            // DDJ-1000BOX (21 dec.) : a l'arret, les echos et la reverb ne coupent plus sec :
            // la memoire n'est plus nourrie mais ce qui y est deja continue de s'eteindre
            m_tailActive = !on && tailMode;
            m_tailQuiet = 0;
            m_tailTime = 0;
        }
        if (!tailMode) {
            m_tailActive = false;
        }
        // eteint et fondu termine : la memoire enregistre, le son passe tel quel
        if (!on && m_onGain <= 1e-4 && !m_tailActive) {
            m_onGain = 0.0;
            const bool history = mode == kEcho || mode == kLowCutEcho || mode == kSpiral || mode == kMtDelay;
            if (beatSec <= 0.01) {
                beatSec = 0.5;
            }
            for (int i = 0; i < frames; ++i) {
                if (history) {
                    for (int c = 0; c < 2; ++c) {
                        double v = in[2 * i + c];
                        if (mode == kLowCutEcho) {
                            v = m_hp[c].process(v);
                        }
                        m_delay[c].write(v);
                    }
                }
                out[2 * i] = in[2 * i];
                out[2 * i + 1] = in[2 * i + 1];
            }
            m_freePos += frames / (beatSec * m_sr);
            m_levelSmooth = level;
            return;
        }
        if (beatSec <= 0.01) {
            beatSec = 0.5;
        }
        beats = std::clamp(beats, 1.0 / 32.0, 32.0);
        if (m_levelSmooth < 0) {
            m_levelSmooth = level;
        }
        const double levelCoef = 1.0 - std::exp(-1.0 / (0.02 * m_sr));
        const double onCoef = 1.0 - std::exp(-1.0 / (0.004 * m_sr)); // fondu ~5 ms (pas de clic)
        const double onTarget = on ? 1.0 : 0.0;
        const double periodSec = beats * beatSec;
        const double framesPerBeat = beatSec * m_sr;
        for (int i = 0; i < frames; ++i) {
            m_levelSmooth += (level - m_levelSmooth) * levelCoef;
            const double L = m_levelSmooth;
            const double xl = in[2 * i];
            const double xr = in[2 * i + 1];
            double yl = xl, yr = xr;
            // position musicale de cet echantillon (temps), pour les effets cales
            double pos;
            if (beatPos >= 0) {
                pos = beatPos + i / framesPerBeat;
            } else {
                pos = m_freePos + i / framesPerBeat;
            }
            if (m_tailActive && !on) {
                // queue : on fait tourner l'effet sans entree, et on l'ajoute au son
                double tl = 0.0, tr = 0.0;
                m_inTail = true;
                runMode(mode, 0.0, 0.0, tl, tr, L, periodSec, pos, beats);
                m_inTail = false;
                double g = 1.0;
                const double t = m_tailTime / m_sr;
                if (t > kTailMaxSec) { // a 100 % l'echo est gele : on l'eteint doucement
                    g = std::max(0.0, 1.0 - (t - kTailMaxSec) / 0.8);
                }
                ++m_tailTime;
                if (std::abs(tl) + std::abs(tr) < 1.0e-5 || g <= 0.0) {
                    if (++m_tailQuiet > static_cast<int>(0.3 * m_sr)) {
                        m_tailActive = false;
                        m_onGain = 0.0;
                    }
                } else {
                    m_tailQuiet = 0;
                }
                out[2 * i] = static_cast<float>(xl + tl * g);
                out[2 * i + 1] = static_cast<float>(xr + tr * g);
                continue;
            }
            runMode(mode, xl, xr, yl, yr, L, periodSec, pos, beats);
            m_onGain += (onTarget - m_onGain) * onCoef;
            out[2 * i] = static_cast<float>(xl + (yl - xl) * m_onGain);
            out[2 * i + 1] = static_cast<float>(xr + (yr - xr) * m_onGain);
        }
        m_freePos += frames / framesPerBeat;
        if (m_freePos > 1e6) {
            m_freePos = std::fmod(m_freePos, 1024.0);
        }
    }

    // vitesse du deck (1 = normale, 0 = arrete), pour le bruit de vinyle
    void setSpeed(double speed) {
        m_speed = std::abs(speed);
    }

  private:
    void runMode(int mode, double xl, double xr, double& yl, double& yr, double L,
            double periodSec, double pos, double beats) {
            switch (mode) {
            case kEcho:
            case kLowCutEcho:
                echo(mode, xl, xr, yl, yr, L, periodSec);
                break;
            case kSpiral:
                spiral(xl, xr, yl, yr, L, periodSec);
                break;
            case kMtDelay:
                mtDelay(xl, xr, yl, yr, L, periodSec);
                break;
            case kReverb:
                reverb(xl, xr, yl, yr, L);
                break;
            case kTrans:
                trans(xl, xr, yl, yr, L, pos, beats);
                trim(yl, yr, L, kTransTrimDb);
                break;
            case kFlanger:
                flanger(xl, xr, yl, yr, L, pos, beats);
                trim(yl, yr, L, kFlangerTrimDb);
                break;
            case kPhaser:
                phaser(xl, xr, yl, yr, L, pos, beats);
                trim(yl, yr, L, kPhaserTrimDb);
                break;
            case kEnigmaJet:
                enigma(xl, xr, yl, yr, L, pos, beats);
                break;
            case kSlipRoll:
            case kRoll:
                roll(xl, xr, yl, yr, L, periodSec, beats);
                break;
            case kMobiusSaw:
            case kMobiusTri:
                mobius(mode == kMobiusTri, xl, xr, yl, yr, L);
                break;
            case kVinyl:
                vinyl(xl, xr, yl, yr, L);
                break;
            default:
                break;
            }
    }

    // VINYL : souffle + craquements de disque, ajoutes a la musique. Leur nombre et leur
    // hauteur suivent la vitesse du deck : au freinage ils ralentissent avec le disque et
    // se taisent a l'arret.
    double rnd() { // 0..1
        m_rng = m_rng * 1664525u + 1013904223u;
        return (m_rng >> 8) * (1.0 / 16777216.0);
    }
    void vinyl(double xl, double xr, double& yl, double& yr, double L) {
        const double v = std::clamp(m_speed, 0.0, 1.5);
        const double amt = std::min(1.0, 2.0 * L) * std::min(1.0, v * 1.5);
        // souffle : bruit blanc adouci (passe-bas qui descend avec la vitesse)
        const double cut = std::clamp(0.08 + 0.25 * v, 0.02, 0.45);
        for (int c = 0; c < 2; ++c) {
            m_hiss[c] += ((rnd() * 2.0 - 1.0) - m_hiss[c]) * cut;
        }
        // craquements : ~9 par seconde a vitesse normale
        if (rnd() < 9.0 * v / m_sr) {
            m_crackAmp = (0.06 + 0.26 * rnd() * rnd()) * (rnd() < 0.5 ? -1.0 : 1.0);
            m_crackLen = std::max(8, static_cast<int>((0.0004 + 0.0012 * rnd()) * m_sr / std::max(0.25, v)));
            m_crackPos = 0;
            m_crackSide = rnd();
        }
        double crack = 0.0;
        if (m_crackPos < m_crackLen) {
            const double t = static_cast<double>(m_crackPos) / m_crackLen;
            crack = m_crackAmp * (1.0 - t) * (1.0 - t) * (rnd() * 2.0 - 1.0);
            ++m_crackPos;
        }
        // grondement leger (tour du disque a 33 tours)
        m_rumblePhase += 0.55 * v / m_sr;
        if (m_rumblePhase > 1.0) {
            m_rumblePhase -= 1.0;
        }
        const double rumble = 0.004 * std::sin(2.0 * kPi * m_rumblePhase) * v;
        const double hissGain = 0.02;
        yl = xl + amt * (m_hiss[0] * hissGain + crack * (0.6 + 0.4 * m_crackSide) + rumble);
        yr = xr + amt * (m_hiss[1] * hissGain + crack * (1.0 - 0.4 * m_crackSide) + rumble);
    }

  private:
    // 4 s : echo jusqu'a 4 temps a 60 BPM (8 temps a 120) ; la boucle des Roll utilise
    // la meme memoire (une seule par voie, comme l'echo de Mixxx)
    static constexpr double kMaxSeconds = 4.0;

    // retard lisse (pas de craquement quand le BEAT ou le tempo change)
    double smoothDelay(double target) {
        if (m_delaySmooth < 0) {
            m_delaySmooth = target;
        }
        m_delaySmooth += (target - m_delaySmooth) * (1.0 - std::exp(-1.0 / (0.03 * m_sr)));
        return m_delaySmooth;
    }

    void echo(int mode, double xl, double xr, double& yl, double& yr, double L, double periodSec) {
        const double d = smoothDelay(periodSec * m_sr);
        double dry, send, fb, wet;
        // 0 -> 50 % : l'echo monte jusqu'a -6 dB ; 50 -> 100 % : le son d'origine part et
        // l'echo prend toute la place (gel, ou longue queue pour le Low Cut Echo)
        if (L <= 0.5) {
            dry = 1.0;
            send = 1.0;
            fb = 0.5;
            wet = L;
        } else {
            const double u = (L - 0.5) / 0.5;
            dry = 1.0 - u;
            if (mode == kEcho) {
                send = 1.0 - u;
                fb = 0.5 + 0.5 * u;
                wet = 0.5 + 0.7 * u;
            } else if (mode == kLowCutEcho) {
                send = 1.0 - u;
                const double fbEnd = dbToGain(-0.5 * periodSec);
                fb = 0.5 + (fbEnd - 0.5) * u;
                wet = 0.5 + 0.2 * u;
            } else { // spiral : l'entree continue, la queue s'allonge
                send = 1.0;
                const double fbEnd = dbToGain(-5.0 * periodSec);
                fb = 0.5 + (fbEnd - 0.5) * u;
                wet = 0.5 + 0.5 * u;
            }
        }
        const double in[2] = {xl, xr};
        double outv[2];
        for (int c = 0; c < 2; ++c) {
            const double v = m_delay[c].read(d);
            double s = in[c] * send;
            if (mode == kLowCutEcho) {
                s = m_hp[c].process(s);
            }
            double w = v;
            if (mode == kSpiral) {
                // repetitions diffuses + resonance 300-600 Hz (sur la sortie seulement)
                const double a1 = m_diff1[c].read(0.013 * m_sr);
                const double t1 = w + 0.5 * a1;
                m_diff1[c].write(t1);
                const double o1 = a1 - 0.5 * t1;
                const double a2 = m_diff2[c].read(0.029 * m_sr);
                const double t2 = o1 + 0.5 * a2;
                m_diff2[c].write(t2);
                const double o2 = a2 - 0.5 * t2;
                w = m_peak[c].process(o2);
            }
            m_delay[c].write(s + fb * v);
            outv[c] = in[c] * dry + w * wet;
        }
        yl = outv[0];
        yr = outv[1];
    }

    // SPIRAL (mesure) : reflets proches a +49 ms (-15 dB) et +81 ms (-25 dB), puis une
    // repetition principale toutes les ~2 BEAT (-15 dB, puis -9 dB a chaque tour), chacune
    // suivie d'un reflet a +32 ms (-10 dB) ; couleur dans les medium.
    void spiral(double xl, double xr, double& yl, double& yr, double L, double periodSec) {
        const double d = smoothDelay(2.08 * periodSec * m_sr);
        double dry = 1.0, send = 1.0, fb = dbToGain(-9.0), wet;
        if (L <= 0.5) {
            wet = L / 0.5;
        } else {
            const double u = (L - 0.5) / 0.5;
            dry = 1.0 - u;
            const double fbEnd = dbToGain(-3.3 * 2.08 * periodSec);
            fb = dbToGain(-9.0) + (fbEnd - dbToGain(-9.0)) * u;
            wet = 1.0 + 0.8 * u;
        }
        const double in[2] = {xl, xr};
        double outv[2];
        for (int c = 0; c < 2; ++c) {
            const double e1 = m_comb[c].read(0.049 * m_sr);
            const double e2 = m_comb[c].read(0.081 * m_sr);
            m_comb[c].write(in[c]);
            const double v = m_delay[c].read(d);
            m_delay[c].write(in[c] * send + fb * v);
            const double r = m_diff1[c].read(0.032 * m_sr);
            m_diff1[c].write(v);
            // (la couleur ajoute ~6 dB sur un son percussif : gains d'avant-couleur)
            // DDJ-1000BOX (mesure 21 dec.) : +3 dB de plus dans les medium, comme Virtual DJ
            const double w = (e1 * dbToGain(-20.0) + e2 * dbToGain(-30.0) +
                    v * dbToGain(-21.0) + r * dbToGain(-31.0)) * kSpiralBoost;
            outv[c] = in[c] * dry + m_bp2[c].process(m_peak[c].process(w)) * wet;
        }
        yl = outv[0];
        yr = outv[1];
    }

    void mtDelay(double xl, double xr, double& yl, double& yr, double L, double periodSec) {
        static constexpr double kTapDb[7] = {-11.5, -6.5, -8.8, -6.7, -12.0, -9.5, -13.1};
        const double step = smoothDelay(periodSec * m_sr / 4.0);
        double dry = 1.0, wet;
        if (L <= 0.5) {
            wet = L / 0.5;
        } else {
            const double u = (L - 0.5) / 0.5;
            dry = 1.0 - u;
            wet = 1.0 + 0.6 * u;
        }
        // tout au bout : silence complet (comme Virtual DJ)
        const double mute = L > 0.95 ? std::max(0.0, 1.0 - (L - 0.95) / 0.04) : 1.0;
        const double in[2] = {xl, xr};
        double outv[2];
        for (int c = 0; c < 2; ++c) {
            double acc = 0;
            for (int k = 0; k < 7; ++k) {
                acc += m_delay[c].read(step * (k + 1)) * dbToGain(kTapDb[k]);
            }
            // queue apres l'arret (21 dec. : finissait sec) : les repetitions se renourrissent
            // et s'eteignent en ~2 s
            m_delay[c].write(in[c] + (m_inTail ? acc * kMtTailFb : 0.0));
            outv[c] = (in[c] * dry + acc * wet) * mute;
        }
        yl = outv[0];
        yr = outv[1];
    }

    void reverb(double xl, double xr, double& yl, double& yr, double L) {
        // reseau de 8 retards (FDN), temps de reverberation ~1,8 s
        double wet, dry = 1.0;
        if (L <= 0.5) {
            wet = L / 0.5;
        } else {
            const double u = (L - 0.5) / 0.5;
            wet = 1.0 + 1.5 * u;
            dry = 1.0 - 0.5 * u;
        }
        const double in[2] = {xl, xr};
        double outv[2];
        for (int c = 0; c < 2; ++c) {
            // diffusion d'entree
            const double a1 = m_diff1[c].read((0.0047 + 0.0011 * c) * m_sr);
            const double t1 = in[c] + 0.6 * a1;
            m_diff1[c].write(t1);
            const double o1 = a1 - 0.6 * t1;
            const double a2 = m_diff2[c].read((0.0119 + 0.0017 * c) * m_sr);
            const double t2 = o1 + 0.6 * a2;
            m_diff2[c].write(t2);
            const double o2 = a2 - 0.6 * t2;
            std::array<double, 8> v{};
            for (int k = 0; k < 8; ++k) {
                const double s = m_fdn[c][k].read(m_fdnLen[c][k]);
                // amortissement leger des aigus
                m_fdnLp[c][k] += (s - m_fdnLp[c][k]) * 0.85;
                v[k] = m_fdnLp[c][k] * m_fdnGain[c][k];
            }
            // matrice de Hadamard 8x8 (normalisee)
            std::array<double, 8> h{};
            for (int r = 0; r < 8; ++r) {
                double acc = 0;
                for (int k = 0; k < 8; ++k) {
                    acc += (parity(r & k) ? -v[k] : v[k]);
                }
                h[r] = acc / std::sqrt(8.0);
            }
            double sum = 0;
            for (int k = 0; k < 8; ++k) {
                m_fdn[c][k].write(h[k] + o2 * 0.35);
                sum += (k % 2 == c ? v[k] : -v[k]);
            }
            outv[c] = in[c] * dry + sum * kReverbWet * wet;
        }
        yl = outv[0];
        yr = outv[1];
    }

    void trans(double xl, double xr, double& yl, double& yr, double L, double pos, double beats) {
        double ph = std::fmod(pos / beats, 1.0);
        if (ph < 0) {
            ph += 1.0;
        }
        const double open = dbToGain(3.0 * L);
        const double closed = 1.0 - L;
        const double target = ph < 0.5 ? open : closed;
        m_gateGain += (target - m_gateGain) * (1.0 - std::exp(-1.0 / (0.0015 * m_sr)));
        yl = xl * m_gateGain;
        yr = xr * m_gateGain;
    }

    static bool parity(int v) {
        bool p = false;
        while (v) {
            p = !p;
            v &= v - 1;
        }
        return p;
    }

    static double triangle(double ph) {
        ph = ph - std::floor(ph);
        return ph < 0.5 ? ph * 2.0 : 2.0 - ph * 2.0;
    }

    void flanger(double xl, double xr, double& yl, double& yr, double L, double pos, double beats) {
        const double t = triangle(pos / beats);
        const double dMs = kFlangerMinMs * std::pow(kFlangerMaxMs / kFlangerMinMs, t);
        const double d = std::max(1.0, dMs * 0.001 * m_sr); // lecture fractionnaire, >= 1 echantillon
        const double fb = 0.25, a = 1.0, c0 = 0.6;
        const double in[2] = {xl, xr};
        double outv[2];
        for (int c = 0; c < 2; ++c) {
            const double v = m_comb[c].read(d);
            m_comb[c].write(in[c] + fb * v);
            const double wetv = c0 * (in[c] + a * v);
            outv[c] = in[c] * (1.0 - L) + wetv * L;
        }
        yl = outv[0];
        yr = outv[1];
    }

    void phaser(double xl, double xr, double& yl, double& yr, double L, double pos, double beats) {
        if ((m_coefTick++ & 15) == 0) {
            // comme Virtual DJ : en haut sur le temps, descend puis remonte
            const double t = triangle(pos / beats + 0.5);
            const double f = kPhaserLo * std::pow(kPhaserHi / kPhaserLo, t);
            const double tn = std::tan(kPi * std::min(f, 0.45 * m_sr) / m_sr);
            m_apCoef = (1.0 - tn) / (1.0 + tn); // cassure a f (forme y = -a x + ...)
        }
        const double a = m_apCoef;
        const double in[2] = {xl, xr};
        double outv[2];
        for (int c = 0; c < 2; ++c) {
            double s = in[c] + kPhaserFb * m_phFb[c];
            for (int k = 0; k < kPhaserStages; ++k) {
                s = m_ap[c][k].process(s, a);
            }
            m_phFb[c] = s;
            const double wetv = kPhaserGain * 0.5 * (in[c] + s);
            outv[c] = in[c] * (1.0 - L) + wetv * L;
        }
        yl = outv[0];
        yr = outv[1];
    }

    void enigma(double xl, double xr, double& yl, double& yr, double L, double pos, double beats) {
        const double t = triangle(pos / std::max(1.0 / 16.0, beats / 2.0));
        const double f = 600.0 * std::pow(2000.0 / 600.0, t);
        const double dMs = 0.6 + 1.4 * t;
        const double in[2] = {xl, xr};
        double outv[2];
        if ((m_coefTick++ & 15) == 0) {
            for (int c = 0; c < 2; ++c) {
                const double z1 = m_bp[c].z1, z2 = m_bp[c].z2;
                m_bp[c].setBandPass(f, 3.0, m_sr);
                m_bp[c].z1 = z1;
                m_bp[c].z2 = z2;
            }
        }
        for (int c = 0; c < 2; ++c) {
            const double band = m_bp[c].process(in[c]);
            const double v = m_comb[c].read(std::max(1.0, dMs * 0.001 * m_sr));
            m_comb[c].write(band + 0.6 * v);
            const double wetv = kEnigmaGain * (band + 0.5 * v) + 0.03 * in[c];
            // DDJ-1000BOX (mesure 21 dec.) : a 50 % Virtual DJ ne garde presque plus rien hors
            // de la resonance (-20 dB) ; le sec part vite, la resonance prend la place
            const double dry = std::pow(1.0 - L, kEnigmaDryPow);
            const double wl = std::min(1.0, 2.0 * L);
            outv[c] = in[c] * dry + wetv * wl;
        }
        yl = outv[0];
        yr = outv[1];
    }

    void roll(double xl, double xr, double& yl, double& yr, double L, double periodSec, double beats) {
        std::vector<float>* loop[2] = {&m_delay[0].buf, &m_delay[1].buf};
        const int n = std::clamp(static_cast<int>(periodSec * m_sr), 16,
                static_cast<int>(loop[0]->size()) - 1);
        if (m_loopBeats != beats) { // nouvelle longueur : on recapte a partir d'ici
            m_loopBeats = beats;
            m_loopLen = n;
            m_loopRec = 0;
            m_loopPos = 0;
        }
        const double in[2] = {xl, xr};
        double outv[2];
        if (m_loopRec < m_loopLen) {
            // premier passage : on enregistre, et on entend la musique (c'est la meme)
            for (int c = 0; c < 2; ++c) {
                (*loop[c])[static_cast<size_t>(m_loopRec)] = static_cast<float>(in[c]);
                outv[c] = in[c];
            }
            ++m_loopRec;
        } else {
            // fondu de 2 ms a la jointure de la boucle (pas de clic)
            const int fade = std::min(static_cast<int>(0.002 * m_sr), m_loopLen / 4);
            double g = 1.0;
            if (m_loopPos < fade) {
                g = static_cast<double>(m_loopPos) / fade;
            } else if (m_loopPos > m_loopLen - fade) {
                g = static_cast<double>(m_loopLen - m_loopPos) / fade;
            }
            const int tail = (m_loopPos + m_loopLen - fade) % m_loopLen;
            for (int c = 0; c < 2; ++c) {
                double v = (*loop[c])[static_cast<size_t>(m_loopPos)];
                if (m_loopPos < fade) {
                    v = v * g + (*loop[c])[static_cast<size_t>(std::min(m_loopLen - 1, m_loopLen - fade + m_loopPos))] * (1.0 - g);
                }
                (void)tail;
                outv[c] = in[c] * (1.0 - L) + v * L;
            }
            m_loopPos = (m_loopPos + 1) % m_loopLen;
        }
        yl = outv[0];
        yr = outv[1];
    }

    // DDJ-1000BOX (mesure 21 dec.) : Virtual DJ sort Trans, Flanger et Phaser un peu plus bas
    // que le son sec ; on applique le meme ecart, en proportion du LEVEL (rien a 0 %)
    void trim(double& yl, double& yr, double L, double db) {
        const double g = dbToGain(db * std::min(1.0, 2.0 * L));
        yl *= g;
        yr *= g;
    }

    // MOBIUS : ton de Shepard. 8 partiels a l'octave au-dessus de 75 Hz qui montent ensemble ;
    // a la fin d'une octave chaque partiel reprend la place de celui du dessus (pas de saut).
    // Volume des partiels : cloche sur l'echelle des octaves, centree vers 800 Hz.
    void mobius(bool tri, double xl, double xr, double& yl, double& yr, double L) {
        const double periode = tri ? kMobiusTriSec : kMobiusSawSec;
        m_mobPhase += 1.0 / (periode * m_sr);
        if (m_mobPhase >= 1.0) {
            m_mobPhase -= 1.0;
            for (int k = kMobPartials - 1; k > 0; --k) {
                m_mobOsc[k] = m_mobOsc[k - 1];
            }
            m_mobOsc[0] = 0.0;
        }
        double s = 0.0;
        for (int k = 0; k < kMobPartials; ++k) {
            const double oct = k + m_mobPhase;                 // octaves au-dessus de 75 Hz
            const double f = 75.0 * std::pow(2.0, oct);
            m_mobOsc[k] += f / m_sr;
            m_mobOsc[k] -= std::floor(m_mobOsc[k]);
            const double d = (oct - kMobCentreOct) / kMobLargeurOct;
            const double a = std::exp(-0.5 * d * d);
            double w = std::sin(2.0 * kPi * m_mobOsc[k]);
            if (tri) {
                // un peu plus brillant (onde plus triangulaire)
                w += 0.11 * std::sin(6.0 * kPi * m_mobOsc[k]);
            }
            s += a * w;
        }
        const double g = kMobiusGain * 2.0 * L;    // 50 % = niveau mesure, 100 % = +6 dB
        yl = xl + g * s;
        yr = xr + g * s;
    }
    static constexpr int kMobPartials = 8;
    double m_mobPhase = 0.0;
    double m_mobOsc[kMobPartials] = {};

  public:
    // MOBIUS (mesure sur Virtual DJ)
    double kMobiusSawSec = 5.0;
    double kMobiusTriSec = 2.5;
    double kMobCentreOct = 4.3;   // 75 Hz * 2^4.3 ~ 1,5 kHz (21 dec. : trop etouffe a 800 Hz)
    double kMobLargeurOct = 1.4;
    double kMobiusGain = 0.03;
    // reglages calibres hors ligne contre Virtual DJ
    double kReverbWet = 0.25;
    double kPhaserFb = 0.5;
    double kPhaserGain = 1.1;
    double kEnigmaGain = 2.5;
    double kSpiralBoost = 2.2;
    double kTransTrimDb = -1.6;
    double kFlangerTrimDb = -2.2;
    double kPhaserTrimDb = -1.0;
    double kFlangerMinMs = 0.05;
    double kFlangerMaxMs = 2.6;
    double kPhaserLo = 480.0;
    double kPhaserHi = 3100.0;
    int kPhaserStages = 4;

    void configureFilters() {
        for (int c = 0; c < 2; ++c) {
            m_hp[c].setHighPass(350.0, 0.707, m_sr);
            m_peak[c].setPeak(400.0, 1.2, 12.0, m_sr);
            m_bp2[c].setHighShelf(4000.0, 12.0, m_sr);
        }
    }

  private:
    static constexpr double kFdnMs[8] = {29.7, 37.1, 41.1, 43.7, 53.0, 59.9, 67.7, 73.1};
    static constexpr double kRt60 = 2.3;
    double m_fdnLen[2][8] = {};
    double m_fdnGain[2][8] = {};
    unsigned m_coefTick = 0;
    double m_apCoef = 0;
    double m_sr = 44100;
    DelayLine m_delay[2];
    Biquad m_hp[2];
    Biquad m_peak[2];
    Biquad m_bp[2];
    Biquad m_bp2[2];
    AllPass1 m_ap[2][6];
    double m_phFb[2] = {0, 0};
    DelayLine m_fdn[2][8];
    double m_fdnLp[2][8] = {};
    DelayLine m_diff1[2];
    DelayLine m_diff2[2];
    DelayLine m_comb[2];
    double m_delaySmooth = -1;
    double m_lfoPhase = 0;
    double m_freePos = 0;
    double m_gateGain = 1;
    int m_loopLen = 0;
    int m_loopRec = 0;
    int m_loopPos = 0;
    double m_loopBeats = -1;
    double m_levelSmooth = -1;
    bool m_wasOn = false;
    double m_onGain = 0.0;
    // queue des echos / reverb apres l'arret
    bool m_tailActive = false;
    bool m_inTail = false;
    static constexpr double kMtTailFb = 0.3; // 7 prises (~2,4 au total) x 0,3 : gain de boucle ~0,7, stable
    int m_tailQuiet = 0;
    long m_tailTime = 0;
    static constexpr double kTailMaxSec = 6.0;
    // vinyle
    double m_speed = 1.0;
    unsigned m_rng = 22222u;
    double m_hiss[2] = {0, 0};
    double m_crackAmp = 0;
    int m_crackLen = 0;
    int m_crackPos = 0;
    double m_crackSide = 0.5;
    double m_rumblePhase = 0;
};

} // namespace mondjfx
