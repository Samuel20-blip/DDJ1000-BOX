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
//  SPIRAL       (refait le 23 dec., facon Pioneer, voir spiral()) reverberation en boucle au
//               BEAT, hauteur qui glisse quand le BEAT change.
//  TRANS        (refait le 23 dec., facon Pioneer, voir trans()) ouvert la 1re moitie de chaque
//               BEAT a 100 %, +3 dB quand c'est ouvert ; doux en bas du bouton.
//  ENIGMA JET   (refait le 23 dec., facon Pioneer, voir enigma()) flanger qui monte sans fin.
//  ROLL / SLIP ROLL  vraie boucle exacte de la longueur du BEAT, captee a l'appui.
//  MOBIUS SAW/TRI  (mesure 21 dec.) : un son qui monte sans fin (ton de Shepard) AJOUTE a la
//               musique, partiels a l'octave (~300/600/1200/2400 Hz), une octave en 5 s (SAW)
//               ou 2,5 s (TRI) ; a 50 % environ -10 dB sous la musique.

#include "effects/backends/builtin/mondjcycleclock.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace mondjfx {

enum Mode {
    kLowCutEcho = 0,
    kEcho = 1,
    kMtDelay = 2,
    kSpiral = 3,
    // 4, 7 et 8 (Reverb, Flanger, Phaser) retires le 22 dec. : le Beat FX utilise les memes
    // effets que les pads. Les autres numeros ne changent pas (le mapping s'en sert).
    kTrans = 5,
    kEnigmaJet = 6,
    kSlipRoll = 9,
    kRoll = 10,
    kMobiusSaw = 11,
    kMobiusTri = 12,
    kVinyl = 13, // bruit de vinyle (craquements + souffle) qui suit la vitesse du deck
    kEnigmaJetDown = 14, // ENIGMA JET qui descend (valeurs BEAT negatives, comme Pioneer)
    kNumModes = 15,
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

class BeatFx {
  public:
    // Reserve la memoire. Mixxx construit les effets AVANT d'ouvrir la carte de son, toujours a
    // 96000 Hz : la vraie vitesse arrive avec le premier bloc, voir setSampleRate().
    void init(double sampleRate) {
        m_initRate = sampleRate;
        const int big = static_cast<int>(sampleRate * kMaxSeconds) + 8;
        for (int c = 0; c < 2; ++c) {
            m_delay[c].init(big);
            m_diff1[c].init(static_cast<int>(sampleRate * 0.05) + 8);
            m_diff2[c].init(static_cast<int>(sampleRate * 0.05) + 8);
            m_comb[c].init(static_cast<int>(sampleRate * 0.1) + 8);
            for (auto& line : m_jet[c]) {
                line.init(static_cast<int>(sampleRate * 0.012) + 8);
            }
        }
        setSampleRate(sampleRate);
        reset();
    }

    double sampleRate() const {
        return m_sr;
    }

    // (23 dec. 23 h 53 : « c'est l'ecart entre les echos ») Les effets gardaient 96000 Hz alors
    // que la musique jouait a 44100 : tous les temps etaient 2,18 fois trop longs. Aucune
    // allocation si la vitesse est plus basse que celle de init() (cas normal).
    void setSampleRate(double sampleRate) {
        if (sampleRate > m_initRate) {
            init(sampleRate);
            return;
        }
        m_sr = sampleRate;
        // TRANS (« super, on n'y touche plus ») et le bruit de vinyle du pad ont ete approuves a
        // l'oreille avec l'ancienne vitesse : ils gardent exactement ce son-la.
        m_srOreille = sampleRate * (96000.0 / 44100.0);
        m_tap = -1;
        m_spiralDelay = -1.0;
        m_spiralCoef = 1.0 - std::exp(-1.0 / (0.10 * sampleRate));
        m_spiralLpCoef = 1.0 - std::exp(-2.0 * kPi * 5000.0 / sampleRate);
        m_jetEnvUp = 1.0 - std::exp(-1.0 / (0.020 * sampleRate));
        m_jetEnvDown = 1.0 - std::exp(-1.0 / (0.250 * sampleRate));
        m_jetGainCoef = 1.0 - std::exp(-1.0 / (0.0015 * sampleRate));
        m_jetLpCoef = 1.0 - std::exp(-2.0 * kPi * 6500.0 / sampleRate);
        m_tapCoef = 1.0 - std::exp(-1.0 / (0.03 * sampleRate));
        m_echoInDecay = std::exp(-1.0 / (8.0 * sampleRate));
        m_spiralRefUp = 1.0 - std::exp(-1.0 / (0.3 * sampleRate));
        m_spiralRefDown = 1.0 - std::exp(-1.0 / (2.0 * sampleRate));
        m_spiralMeterCoef = 1.0 - std::exp(-1.0 / (0.2 * sampleRate));
        m_spiralLiftCoef = 1.0 - std::exp(-1.0 / (0.03 * sampleRate));
        m_spiralInDecay = std::exp(-1.0 / (0.07 * sampleRate));
        m_echoLoopDecay = std::exp(-1.0 / (0.15 * sampleRate));
        m_echoDown = 1.0 - std::exp(-1.0 / (0.002 * sampleRate));
        m_echoUp = 1.0 - std::exp(-1.0 / (0.15 * sampleRate));
        configureFilters();
    }

    void reset() {
        for (int c = 0; c < 2; ++c) {
            m_delay[c].clear();
            m_hp[c].reset();
            m_peak[c].reset();
            m_bp2[c].reset();
            m_jetHp[c].reset();
            m_mtTone[c].reset();
            m_spinTop[c].reset();
            m_diff1[c].clear();
            m_diff2[c].clear();
            m_comb[c].clear();
            for (int v = 0; v < kJetVoices; ++v) {
                m_jet[c][v].clear();
                m_jetLp[c][v] = 0.0;
            }
        }
        m_tap = -1;
        m_freePos = 0;
        m_gateGain = 1;
        m_spiralDelay = -1.0;
        m_spiralLp[0] = m_spiralLp[1] = 0.0;
        m_spiralIn = m_spiralQuiet = m_spiralHush = m_spiralRef = m_spiralMeter = 0.0;
        m_spiralLift = 1.0;
        m_spinS1[0] = m_spinS1[1] = m_spinS2[0] = m_spinS2[1] = 0.0;
        m_spinPhase = 0.0;
        m_spinTick = 0;
        m_spinFast = m_spinSlow = 0.0;
        m_since = 0.0;
        m_memory = 0.0;
        m_firstBeat = false;
        m_echoIn = 0.0;
        m_echoLoop = 0.0;
        m_echoGain = 1.0;
        m_jetClock.restart();
        m_mobClock.restart();
        m_jetGain = 1.0;
        m_jetEnv = 0.0;
        m_jetFast = 0.0;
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
                mode == kMtDelay;
        if (on != m_wasOn) {
            // ECHO, LOW CUT ECHO et SPIRAL (23 dec., comme le pad ECHO OUT) : a ON, l'echo part vide et
            // ramasse au complet le premier BEAT joue APRES l'appui, meme a 100 %.
            // Compte des echantillons depuis ce ON : rien de plus vieux ne ressort.
            if (on) {
                m_since = 0.0;
                m_firstBeat = true;
                m_biteStart = -1.0;
                m_biteDone = false;
                m_jetClock.restart();
                m_mobClock.restart();
                if (!m_tailActive) {
                    m_memory = 0.0;
                }
            }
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
            const bool history = mode == kMtDelay;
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
        const double posStep = 1.0 / (beatSec * (mode == kTrans ? m_srOreille : m_sr));
        for (int i = 0; i < frames; ++i) {
            m_levelSmooth += (level - m_levelSmooth) * levelCoef;
            const double L = m_levelSmooth;
            const double xl = in[2 * i];
            const double xr = in[2 * i + 1];
            double yl = xl, yr = xr;
            // position musicale de cet echantillon (temps), pour les effets cales
            double pos;
            if (beatPos >= 0) {
                pos = beatPos + i * posStep;
            } else {
                pos = m_freePos + i * posStep;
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

    double m_jetMusic = 0.4, m_jetSweep = 3.0; // dosage du jet : musique, souffle (version B, choisie le 24 dec. 0 h 19)
    double m_mtCut = -10.0; // MT DELAY : baisse des mids et des aigus (dB)
    double m_biteGain = 0.8, m_biteFade = 1.2; // SPIRAL : force et fondu de la premiere repetition
    double m_biteBeats = 1.0;   // SPIRAL : nombre de repetitions nettes
    double m_spiralLong = 0.8;  // SPIRAL : duree de la queue (0 = comme avant)
    double m_spiralLevel = 0.8; // SPIRAL : volume tenu, par rapport a la musique d'avant
    double m_spiralHold = 4.0, m_spiralFall = 6.0; // SPIRAL : temps tenus, puis temps de descente
    double m_spinOct = 3.0, m_spinCut = -9.0; // SPIRAL : octaves au-dessus de 130 Hz, coupe des mids (dB)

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
                spiral(xl, xr, yl, yr, L, periodSec, beats);
                break;
            case kMtDelay:
                mtDelay(xl, xr, yl, yr, L, periodSec);
                break;
            case kTrans:
                trans(xl, xr, yl, yr, L, pos, beats, periodSec);
                trim(yl, yr, L, kTransTrimDb);
                break;
            case kEnigmaJet:
            case kEnigmaJetDown:
                enigma(mode == kEnigmaJetDown, xl, xr, yl, yr, L, pos, beats, periodSec / beats * m_sr);
                break;
            case kSlipRoll:
            case kRoll:
                roll(xl, xr, yl, yr, L, periodSec, beats);
                break;
            case kMobiusSaw:
            case kMobiusTri:
                mobius(mode == kMobiusTri, xl, xr, yl, yr, L, pos, beats, periodSec / beats * m_sr);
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
        if (rnd() < 9.0 * v / m_srOreille) {
            m_crackAmp = (0.06 + 0.26 * rnd() * rnd()) * (rnd() < 0.5 ? -1.0 : 1.0);
            m_crackLen = std::max(8, static_cast<int>((0.0004 + 0.0012 * rnd()) * m_srOreille / std::max(0.25, v)));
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
        m_rumblePhase += 0.55 * v / m_srOreille;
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

    // ECHO, LOW CUT ECHO, MT DELAY (24 dec. 0 h 06 : « quand je raccourcis l'echo pendant qu'il
    // joue, le son devient laid, metallique, aigu ») : la lecture GLISSAIT vers la nouvelle
    // longueur, donc le son accelerait, et ce son aigu restait dans la boucle. Un changement de
    // BEAT passe maintenant par un fondu de 20 ms entre l'ancienne et la nouvelle lecture ; seul
    // un petit changement de tempo (moins de 3 %) glisse encore.
    void moveTap(double target) {
        if (m_tap < 0) {
            m_tap = m_tapNext = target;
            m_tapFade = 1.0;
        }
        if (m_tapFade >= 1.0 && std::abs(target - m_tap) > 0.03 * m_tap) {
            m_tapNext = target;
            m_tapFade = 0.0;
        }
        if (m_tapFade < 1.0) {
            m_tapFade = std::min(1.0, m_tapFade + 1.0 / (0.020 * m_sr));
            if (m_tapFade >= 1.0) {
                m_tap = m_tapNext;
            }
        } else {
            m_tap += (target - m_tap) * m_tapCoef;
        }
    }
    double readTap(const DelayLine& line, double times = 1.0) const {
        if (m_tapFade >= 1.0) {
            return line.read(m_tap * times);
        }
        const double f = 0.5 - 0.5 * std::cos(kPi * m_tapFade);
        return line.read(m_tap * times) * (1.0 - f) + line.read(m_tapNext * times) * f;
    }

    // ECHO, LOW CUT ECHO, SPIRAL : pendant le premier BEAT apres l'appui, tout entre dans la
    // boucle et la musique reste entiere. Rend le gain de ce qui sort de la memoire.
    double captureFirstBeat(double d, double& dry, double& send, double& fb) {
        if (m_inTail) {
            // OFF avant la fin du beat ramasse : ce qui date d'avant l'appui reste muet, et ce
            // qui est deja entre ressort a son tour
            const bool old = m_since < d;
            if (old) {
                fb = 0.0;
            }
            m_since += 1.0;
            m_firstBeat = false;
            return old ? 0.0 : 1.0;
        }
        const double fade = 0.003 * m_sr;
        if (m_since < d) {
            // Une queue encore audible du ON precedent s'efface en 5 ms.
            m_memory = std::max(0.0, m_memory - 1.0 / (0.005 * m_sr));
            fb = 0.0; // elle ne rentre pas dans la nouvelle boucle
            send = std::min(1.0, m_since / fade);
            dry = 1.0;
        } else {
            // le beat ramasse revient : plein volume tout de suite, son attaque reste nette
            m_memory = m_firstBeat ? 1.0 : std::min(1.0, m_memory + 1.0 / fade);
            m_firstBeat = false;
            if (m_since < d + fade) {
                const double k = 1.0 - (m_since - d) / fade; // raccord de la boucle
                send += (1.0 - send) * k;
                dry += (1.0 - dry) * k;
            }
        }
        m_since += 1.0;
        return m_memory;
    }

    void echo(int mode, double xl, double xr, double& yl, double& yr, double L, double periodSec) {
        const double d = std::min(periodSec * m_sr, m_delay[0].buf.size() - 2.0);
        moveTap(d);
        // (23 dec. 23 h 42 : « un coup de CUE sur le kick, le pad et le Beat FX sont bien
        // differents ») 50 % = EXACTEMENT le pad ECHO : tout le son entre, TOUT LE TEMPS (plus
        // seulement pendant le premier beat), retour 0,55, dosage 1 (lu sur son PC). Au-dela, ca dure et
        // ressort de plus en plus.
        double dry = 1.0, send = 1.0, fb, wet;
        double u = 0.0;
        if (L <= 0.5) {
            const double v = L / 0.5;
            wet = std::sin(0.5 * kPi * v);
            fb = 0.35 + 0.20 * v;
        } else {
            u = (L - 0.5) / 0.5;
            wet = 1.0; // (23 h 48 : « a 100 % ca part en couille »)
            fb = 0.55 + 0.25 * u; // 100 % : -1,9 dB par temps
        }
        const double memory = captureFirstBeat(d, dry, send, fb);
        const double in[2] = {xl, xr};
        double w[2], outv[2];
        for (int c = 0; c < 2; ++c) {
            const double v = readTap(m_delay[c]) * memory;
            const double s = mode == kLowCutEcho ? m_hp[c].process(in[c] * send) : in[c] * send;
            w[c] = s + fb * v;
            outv[c] = in[c] * dry + v * wet;
        }
        // Garde-fou : la boucle ne monte pas plus haut que la musique qui y entre (x 2,3 a 50 %,
        // le maximum du pad ; x 1,3 a 100 %). Un coup isole n'est jamais touche.
        const double lin = std::max(std::abs(xl), std::abs(xr));
        m_echoIn = lin > m_echoIn ? lin : m_echoIn * m_echoInDecay;
        const double lw = std::max(std::abs(w[0]), std::abs(w[1]));
        m_echoLoop = lw > m_echoLoop ? lw : m_echoLoop * m_echoLoopDecay;
        const double top = (2.3 - 1.0 * u) * m_echoIn;
        const double g = m_echoLoop > top && m_echoLoop > 1.0e-6 ? top / m_echoLoop : 1.0;
        m_echoGain += (g - m_echoGain) * (g < m_echoGain ? m_echoDown : m_echoUp);
        for (int c = 0; c < 2; ++c) {
            m_delay[c].write(std::clamp(w[c] * m_echoGain, -1.0, 1.0));
        }
        yl = outv[0];
        yr = outv[1];
    }

    // SPIRAL (refait le 23 dec. au soir : « mediocre » ; l'ancien repetait a 2 BEAT, a -15 dB).
    // Comme le decrit Pioneer : une reverberation dans une boucle de la longueur du BEAT, dont
    // la hauteur glisse quand on change le BEAT. Chaque tour est plus diffus et plus sombre.
    void spiral(double xl, double xr, double& yl, double& yr, double L, double periodSec, double beats) {
        // la boucle glisse vers sa nouvelle longueur (~0,15 s) : la hauteur part en spirale
        const double target = std::min(periodSec * m_sr, m_delay[0].buf.size() - 2.0);
        if (m_spiralDelay < 0 || m_since <= 0.0) {
            m_spiralDelay = target;
        }
        m_spiralDelay += (target - m_spiralDelay) * m_spiralCoef;
        const double d = m_spiralDelay;
        // graduel : 25 % se devine, 50 % s'entend, 100 % tourne partout
        double dry = 1.0, send = 1.0;
        double fb = 0.45 + 0.30 * L;
        const double wet = 1.6 * std::pow(L, 1.6);
        // (24 dec. 19 h 26 : « il disparait trop vite ») : quand la musique se tait (fader ferme ou
        // OFF), la boucle perd moins a chaque tour. Pendant que la musique joue, rien ne change.
        const double lin = std::max(std::abs(xl), std::abs(xr));
        m_spiralIn = lin > m_spiralIn ? lin : m_spiralIn * m_spiralInDecay;
        const double quiet = m_spiralIn < 0.01 ? 1.0 : 0.0;
        m_spiralQuiet += (quiet - m_spiralQuiet) * (quiet > 0.5 ? m_spiralCoef * 2.0 : m_spiralCoef * 20.0);
        // (19 h 33 : « ca fade trop rapidement et ca laisse un son faible jusqu'a la fin » : -20 dB en 3
        // temps, puis une trainee) : la tornade TIENT son volume, puis elle descend d'un trait et finit.
        const double beatLen = periodSec / beats * m_sr;
        if (quiet > 0.5) {
            m_spiralHush += 1.0 / beatLen;
        } else {
            m_spiralHush = 0.0;
            m_spiralRef += (lin * lin - m_spiralRef) * (lin * lin > m_spiralRef ? m_spiralRefUp : m_spiralRefDown);
        }
        const double hold = std::max(m_spiralHold, 1.5 * beats); // BEAT long : au moins un tour et demi
        const double fall = std::max(m_spiralFall, 1.5 * beats);
        const double after = std::max(0.0, m_spiralHush - hold);
        fb += m_spiralLong * (1.0 - fb) * m_spiralQuiet * std::max(0.0, 1.0 - after / fall);
        double shape = 1.0;
        if (after > 0.0) { // -30 dB en ligne droite, puis plus rien
            shape = after >= fall ? 0.0 : std::pow(10.0, -1.5 * after / fall) *
                            std::min(1.0, 4.0 * (1.0 - after / fall));
        }
        const double memory = captureFirstBeat(d, dry, send, fb);
        // les diffuseurs retardent le son : on lit un peu plus tot pour rester sur le temps
        const double early = std::max(1.0, d - std::min(0.25 * d, 0.016 * m_sr));
        const double in[2] = {xl, xr};
        double rev[2];
        for (int c = 0; c < 2; ++c) {
            // legere difference gauche / droite : la reverberation s'ouvre
            const double side = c == 0 ? 1.0 : 1.13;
            const double v = m_delay[c].read(early) * memory;
            const double a1 = m_diff1[c].read(0.0113 * side * m_sr);
            const double t1 = v + 0.5 * a1;
            m_diff1[c].write(t1);
            const double a2 = m_diff2[c].read(0.0271 * side * m_sr);
            const double t2 = (a1 - 0.5 * t1) + 0.5 * a2;
            m_diff2[c].write(t2);
            const double w = a2 - 0.5 * t2;
            m_spiralLp[c] += (w - m_spiralLp[c]) * m_spiralLpCoef;
            m_delay[c].write(in[c] * send + fb * m_spiralLp[c]);
            rev[c] = w;
        }
        // (24 dec. 0 h 06 : « ca spirale pas assez ; un peu comme du pan, et les mid-high qui vont
        // vers les basses et reviennent » ; 0 h 13 : « inverser ca : partir des basses, monter, et
        // pas trop haut ») : le son de la boucle TOURNE. Grave au centre, il monte en passant a
        // droite, plus clair au centre, puis redescend en passant a gauche. Un tour
        // = 2 BEAT (entre 2 et 8 temps).
        const double turn = std::clamp(2.0 * beats, 2.0, 8.0) * periodSec / beats * m_sr;
        if (m_since <= 1.0 && !m_inTail) {
            m_spinPhase = 0.0;
        }
        m_spinPhase += 1.0 / turn;
        m_spinPhase -= std::floor(m_spinPhase);
        if (--m_spinTick <= 0) {
            m_spinTick = 16;
            const double up = 0.5 - 0.5 * std::cos(2.0 * kPi * m_spinPhase); // 0 grave, 1 clair
            const double f = std::min(0.45 * m_sr, 130.0 * std::exp2(m_spinOct * up));
            m_spinG = std::tan(kPi * f / m_sr);
            const double side = 0.92 * std::sin(2.0 * kPi * m_spinPhase); // + a droite
            m_spinL = std::cos(0.25 * kPi * (1.0 + side)) * std::sqrt(2.0);
            m_spinR = std::sin(0.25 * kPi * (1.0 + side)) * std::sqrt(2.0);
            m_spinComp = 1.0 + 0.25 * up;
        }
        // (0 h 19 : « couper beaucoup plus dans les mids ; des frequences attaquent trop ») : plus de
        // son direct a cote du filtre, un passe-bas de plus, et les attaques sont arrondies.
        const double peak = std::max(std::abs(rev[0]), std::abs(rev[1]));
        m_spinFast += (peak - m_spinFast) * (peak > m_spinFast ? m_jetGainCoef : m_jetEnvUp);
        m_spinSlow += (peak - m_spinSlow) * (peak > m_spinSlow ? m_jetEnvUp : m_jetEnvDown);
        const double calm = std::min(1.0, 1.25 * m_spinSlow / std::max(1.0e-5, m_spinFast));
        const double mid = 0.5 * (rev[0] + rev[1]);
        double spin[2];
        for (int c = 0; c < 2; ++c) {
            const double x = (0.6 * mid + 0.4 * rev[c]) * calm;
            // passe-bande large (filtre a etats, stable quand il bouge)
            const double kq = 1.3;
            const double a1 = 1.0 / (1.0 + m_spinG * (m_spinG + kq));
            const double v3 = x - m_spinS2[c];
            const double v1 = a1 * (m_spinS1[c] + m_spinG * v3);
            const double v2 = m_spinS2[c] + m_spinG * v1;
            m_spinS1[c] = 2.0 * v1 - m_spinS1[c];
            m_spinS2[c] = 2.0 * v2 - m_spinS2[c];
            spin[c] = m_spinTop[c].process(kq * v1 * m_spinComp);
        }
        const double out[2] = {spin[0] * m_spinL * wet, spin[1] * m_spinR * wet};
        // volume de la tornade, compare a celui de la musique qui vient de se taire
        const double now = std::max(out[0] * out[0], out[1] * out[1]);
        m_spiralMeter += (now - m_spiralMeter) * m_spiralMeterCoef;
        const double wish = m_spiralLevel * std::min(1.0, wet) * std::sqrt(m_spiralRef / std::max(1.0e-10, m_spiralMeter));
        const double lift = 1.0 + (std::clamp(wish, 1.0, 5.0) * shape - 1.0) * m_spiralQuiet;
        m_spiralLift += (lift - m_spiralLift) * m_spiralLiftCoef;
        yl = xl * dry + out[0] * m_spiralLift;
        yr = xr * dry + out[1] * m_spiralLift;
        // (24 dec. 19 h 18 : « il manque un peu de mordant sur le premier beat », il s'en sert comme
        // d'un echo out) : la PREMIERE repetition sort aussi nette, avec son attaque, puis elle fond
        // dans la spirale. Rien n'entre dans la boucle : les tours suivants ne changent pas.
        if (!m_biteDone && m_since > d) {
            if (m_biteStart < 0.0) {
                m_biteStart = m_since;
                m_biteLen = d * m_biteBeats;
                m_biteLow[0] = m_biteLow[1] = 0.0;
            }
            const double t = (m_since - m_biteStart) / m_biteLen; // 0 a 1 pendant ce beat
            if (t >= 1.0) {
                m_biteDone = true;
            } else {
                const double attack = std::min(1.0, (m_since - m_biteStart) / (0.002 * m_sr));
                const double g = m_biteGain * std::pow(std::min(1.0, wet), 0.6) * attack *
                        std::pow(1.0 - t, m_biteFade) * memory;
                const double clean[2] = {m_delay[0].read(d) * g, m_delay[1].read(d) * g};
                const double lowCoef = 1.0 - std::exp(-2.0 * kPi * 140.0 / m_sr);
                for (int c = 0; c < 2; ++c) { // sans l'extreme grave : il reste a l'autre chanson
                    m_biteLow[c] += (clean[c] - m_biteLow[c]) * lowCoef;
                }
                yl += clean[0] - 0.7 * m_biteLow[0];
                yr += clean[1] - 0.7 * m_biteLow[1];
            }
        }
    }

    void mtDelay(double xl, double xr, double& yl, double& yr, double L, double periodSec) {
        static constexpr double kTapDb[7] = {-11.5, -6.5, -8.8, -6.7, -12.0, -9.5, -13.1};
        moveTap(std::min(periodSec * m_sr / 4.0, (m_delay[0].buf.size() - 2.0) / 7.0));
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
                acc += readTap(m_delay[c], k + 1) * dbToGain(kTapDb[k]);
            }
            // (24 dec. 0 h 52 : « un peu trop fort dans les mids, peut-etre dans les high »)
            const double tone = m_mtTone[c].process(acc);
            // queue apres l'arret (21 dec. : finissait sec) : les repetitions se renourrissent
            // et s'eteignent en ~2 s
            m_delay[c].write(in[c] + (m_inTail ? acc * kMtTailFb : 0.0));
            outv[c] = (in[c] * dry + tone * wet) * mute;
        }
        yl = outv[0];
        yr = outv[1];
    }

    // TRANS (refait le 23 dec., d'apres les manuels Pioneer : LEVEL/DEPTH regle la profondeur
    // ET la duree des coupures). En bas du bouton : une vague douce ; en haut : ouvert la 1re
    // moitie, coupe la 2e. La reouverture se termine PILE sur le temps, l'attaque du kick
    // passe donc entiere. Les bords durent au moins 9 ms : a 1/16 et 1/8 la coupure devient
    // une vague ronde au lieu d'un bourdonnement metallique.
    void trans(double xl, double xr, double& yl, double& yr, double L, double pos, double beats, double periodSec) {
        double ph = std::fmod(pos / beats, 1.0);
        if (ph < 0) {
            ph += 1.0;
        }
        const double depth = 1.0 - std::pow(1.0 - L, 2.5);
        const double duty = 0.70 - 0.20 * L; // part ouverte du cycle, bords compris au milieu
        const double soft = 0.5 * std::pow(1.0 - L, 1.3);
        const double edge = std::clamp(std::max(soft, 0.009 / std::max(1e-3, periodSec)),
                0.0,
                (1.0 - duty) / 1.5);
        double g; // 1 = ouvert, 0 = coupe
        if (ph < duty - 0.5 * edge) {
            g = 1.0;
        } else if (ph < duty + 0.5 * edge) {
            g = 0.5 + 0.5 * std::cos(kPi * (ph - duty + 0.5 * edge) / edge);
        } else if (ph < 1.0 - edge) {
            g = 0.0;
        } else {
            g = 0.5 - 0.5 * std::cos(kPi * (ph - 1.0 + edge) / edge);
        }
        const double target = dbToGain(3.0 * L) * g * depth + dbToGain(3.0 * L) * (1.0 - depth);
        m_gateGain += (target - m_gateGain) * (1.0 - std::exp(-1.0 / (0.0007 * m_srOreille)));
        yl = xl * m_gateGain;
        yr = xr * m_gateGain;
    }

    // ENIGMA JET (refait le 23 dec.) : un flanger qui monte (ou descend) sans fin. Trois
    // voix de flanger a une octave d'ecart balaient ensemble 8 ms -> 1 ms ; chacune apparait
    // et disparait en douceur au bout de sa course (illusion de Shepard ; methode « barberpole »
    // d'Esqueda, Valimaki et Parker, DAFx-15). BEAT = duree d'une octave. LEVEL/DEPTH :
    // l'effet et sa resonance montent ensemble, la musique reste pleine.
    void enigma(bool down, double xl, double xr, double& yl, double& yr, double L, double pos, double beats, double framesPerBeat) {
        const double in[2] = {xl, xr};
        // changer le SENS deplace le balayage d'un coup : l'effet s'efface un instant,
        // change, puis revient (pas de clic)
        beats = std::max(1.0 / 16.0, beats);
        if (m_jetClock.beats < 0) {
            m_jetDown = down;
        }
        const double count = m_jetClock.next(pos, beats, framesPerBeat, m_speed > 0.1);
        const bool change = m_jetDown != down;
        m_jetGain += ((change || m_jetHold > 0 ? 0.0 : 1.0) - m_jetGain) * m_jetGainCoef;
        m_jetHold = std::max(0, m_jetHold - 1);
        if (change && m_jetGain < 0.002) {
            m_jetDown = down;
            m_jetHold = static_cast<int>(0.010 * m_sr); // la memoire du flanger se vide
        }
        double cycle = count / kJetVoices;
        cycle -= std::floor(cycle);
        if (m_jetDown) {
            cycle = 1.0 - cycle;
        }
        // (24 dec. 0 h 06 : « j'aime 75 % ; je veux la meme sonorite plus bas, a 25 % on dirait plus
        // un flanger ») : le jet garde TOUJOURS le caractere du 75 % (resonance, souffle). En bas du
        // bouton, seule sa quantite change : 50 % = le 75 % d'avant ; de 50 a 100 % il grossit.
        // (11 h 13 : « de 50 a 100 % il n'y a plus une grosse difference ») au-dessus de 50 %, le jet
        // monte aussi de volume et sa resonance se creuse ; 50 % et moins ne changent pas.
        const double more = std::max(0.0, (L - 0.5) / 0.5);
        const double amount = std::sin(0.5 * kPi * std::min(1.0, L / 0.5)) * (1.0 + kJetMore * more);
        L = 0.75 + 0.25 * std::max(0.0, (L - 0.5) / 0.5);
        const double wet = kJetWet * m_jetGain;
        const double fb = L * (kJetFb + 0.07 * more);
        const double comp = std::sqrt(1.0 - fb * fb);
        // Le SOUFFLE du jet (22 h 19 : « il suit le temps, il part et il revient ») : un bruit d'air
        // qui grossit et s'ouvre dans les aigus, puis redescend, une fois par BEAT. Il suit le
        // volume de la musique (silence = pas de souffle) et passe aussi dans le flanger.
        const double level = 0.5 * (std::abs(xl) + std::abs(xr));
        m_jetEnv += (level - m_jetEnv) * (level > m_jetEnv ? m_jetEnvUp : m_jetEnvDown);
        const double b = count - std::floor(count);
        const double swell = 0.5 - 0.5 * std::cos(2.0 * kPi * b); // 0 au temps, 1 au milieu
        const double fc = 350.0 * std::exp2(4.2 * swell);         // 350 Hz -> 6,4 kHz -> 350 Hz
        const double f1 = 2.0 * std::sin(kPi * std::min(0.2, fc / m_sr));
        const double air = kJetAir * std::pow(L, 1.3) * (0.12 + 0.88 * swell) * m_jetEnv * m_jetGain;
        double noise[2];
        for (int c = 0; c < 2; ++c) {
            m_jetSeed ^= m_jetSeed << 13;
            m_jetSeed ^= m_jetSeed >> 17;
            m_jetSeed ^= m_jetSeed << 5;
            const double white = static_cast<double>(m_jetSeed) / 2147483648.0 - 1.0;
            // filtre passe-bande (variable d'etat), large : un souffle, pas un sifflement
            m_jetLow[c] += f1 * m_jetBand[c];
            const double high = white - m_jetLow[c] - 1.1 * m_jetBand[c];
            m_jetBand[c] += f1 * high;
            noise[c] = m_jetBand[c] * air * std::sqrt(6400.0 / (fc + 400.0));
        }
        // (24 dec. 0 h 13 : « ca attaque trop la musique ; le jet doit etre PAR-DESSUS, sans creer
        // d'artefacts dedans ») : la musique sort intacte, au complet. Le jet est ajoute a cote :
        // c'est surtout le souffle qui passe dans le flanger, avec un peu de musique, sans ses
        // basses ni ses attaques (elles creusaient et claquaient dans le mix).
        const double peak = std::max(std::abs(xl), std::abs(xr));
        m_jetFast += (peak - m_jetFast) * (peak > m_jetFast ? m_jetGainCoef : m_jetEnvUp);
        const double calm = std::min(1.0, 1.4 * m_jetEnv / std::max(1.0e-5, m_jetFast));
        double feed[2];
        for (int c = 0; c < 2; ++c) {
            feed[c] = m_jetHp[c].process(in[c]) * calm * m_jetMusic + noise[c] * m_jetSweep;
        }
        double sum[2] = {0.0, 0.0};
        for (int v = 0; v < kJetVoices; ++v) {
            double p = cycle + static_cast<double>(v) / kJetVoices;
            p -= std::floor(p);
            const double s = std::sin(kPi * p);
            const double amp = s * s;
            const double delay = std::max(1.0, 0.008 * std::exp2(-p * kJetVoices) * m_sr);
            for (int c = 0; c < 2; ++c) {
                DelayLine& line = m_jet[c][v];
                const double d = line.read(delay);
                // la resonance perd un peu d'aigus a chaque tour : chaud, pas metallique
                m_jetLp[c][v] += (d - m_jetLp[c][v]) * m_jetLpCoef;
                const double back = feed[c] + fb * m_jetGain * amp * m_jetLp[c][v];
                line.write(back / (1.0 + 0.08 * std::abs(back))); // plafond doux
                sum[c] += amp * d;
            }
        }
        const double g = 1.0 / std::sqrt(1.0 + kJetNorm * wet * wet);
        yl = in[0] + (noise[0] + wet * comp * sum[0]) * g * amount;
        yr = in[1] + (noise[1] + wet * comp * sum[1]) * g * amount;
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
    void mobius(bool tri, double xl, double xr, double& yl, double& yr, double L, double pos, double beats, double framesPerBeat) {
        // (24 dec. 0 h 52 : « ils ne repondent pas au temps » ; 1 h 22 : « la vitesse a 8 temps est la
        // bonne, je la veux sur les temps d'avant ») : BEAT 1 = une octave en 8 temps ; les autres
        // vont un peu plus vite ou plus lentement. TRI deux fois plus vite que SAW.
        const double length = beats < 0.1 ? 2.0
                : beats < 0.2 ? 3.0
                : beats < 0.4 ? 4.0
                : beats < 0.9 ? 6.0
                : beats < 1.5 ? 8.0
                : beats < 3.0 ? 12.0
                : beats < 6.0 ? 16.0
                : beats < 12.0 ? 24.0
                : beats < 24.0 ? 32.0
                               : 48.0; // en temps, par octave
        const double count = m_mobClock.next(pos, tri ? 0.5 * length : length, framesPerBeat, m_speed > 0.1);
        const double before = m_mobPhase;
        m_mobPhase = count - std::floor(count);
        if (m_mobPhase < before - 0.5) {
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
    double kMobCentreOct = 4.3;   // 75 Hz * 2^4.3 ~ 1,5 kHz (21 dec. : trop etouffe a 800 Hz)
    double kMobLargeurOct = 1.4;
    double kMobiusGain = 0.03;
    // reglages calibres hors ligne contre Virtual DJ
    static constexpr int kJetVoices = 3;
    double kJetWet = 1.4;
    double kJetFb = 0.84;
    double kJetNorm = 0.7;
    double kJetDry = 0.5;
    double kJetMakeup = 0.4;
    double kJetAir = 0.4;
    double kJetMore = 0.9;
    double kTransTrimDb = -1.6;

    void configureFilters() {
        for (int c = 0; c < 2; ++c) {
            m_hp[c].setHighPass(350.0, 0.707, m_sr);
            m_peak[c].setPeak(450.0, 0.9, 5.0, m_sr);
            m_bp2[c].setHighShelf(4000.0, 12.0, m_sr);
            m_mtTone[c].setHighShelf(420.0, m_mtCut, m_sr);
            m_jetHp[c].setHighPass(500.0, 0.6, m_sr);
            m_spinTop[c].setHighShelf(900.0, m_spinCut, m_sr);
        }
    }

  private:
    unsigned m_coefTick = 0;
    double m_sr = 44100;
    double m_initRate = 44100;
    double m_srOreille = 96000;
    DelayLine m_delay[2];
    Biquad m_hp[2];
    Biquad m_peak[2];
    Biquad m_bp2[2];
    DelayLine m_diff1[2];
    DelayLine m_diff2[2];
    DelayLine m_comb[2];
    DelayLine m_jet[2][kJetVoices];
    double m_jetLp[2][kJetVoices] = {};
    double m_jetLpCoef = 0.6;
    CycleClock m_jetClock, m_mobClock;
    bool m_jetDown = false;
    double m_jetGain = 1.0;
    int m_jetHold = 0;
    double m_jetEnv = 0.0;
    double m_jetEnvUp = 0.01;
    double m_jetEnvDown = 0.0002;
    double m_jetLow[2] = {};
    double m_jetBand[2] = {};
    std::uint32_t m_jetSeed = 0x1234567;
    double m_spiralDelay = -1.0;
    double m_spiralHush = 0.0, m_spiralRef = 0.0, m_spiralMeter = 0.0, m_spiralLift = 1.0;
    double m_spiralRefUp = 1.0, m_spiralRefDown = 1.0, m_spiralMeterCoef = 1.0, m_spiralLiftCoef = 1.0;
    double m_spiralInDecay = 1.0, m_spiralIn = 0.0, m_spiralQuiet = 0.0; // SPIRAL : la musique s'est tue ?
    double m_biteStart = -1.0, m_biteLen = 1.0; // SPIRAL : premiere repetition nette
    double m_biteLow[2] = {};
    bool m_biteDone = true;
    double m_spiralCoef = 0.0002;
    double m_spiralLp[2] = {};
    double m_spiralLpCoef = 0.5;
    Biquad m_jetHp[2];
    Biquad m_mtTone[2];
    Biquad m_spinTop[2];
    double m_spinFast = 0.0, m_spinSlow = 0.0;
    double m_jetFast = 0.0;
    double m_spinPhase = 0.0, m_spinG = 0.1, m_spinL = 1.0, m_spinR = 1.0, m_spinComp = 1.0;
    double m_spinS1[2] = {0.0, 0.0}, m_spinS2[2] = {0.0, 0.0};
    int m_spinTick = 0;
    double m_echoIn = 0.0, m_echoLoop = 0.0, m_echoGain = 1.0; // garde-fou de la boucle d'echo
    double m_echoInDecay = 1.0, m_echoLoopDecay = 1.0, m_echoDown = 1.0, m_echoUp = 1.0;
    double m_since = 0.0;   // ECHO : echantillons depuis le dernier ON
    double m_memory = 1.0;  // ECHO : 0 = ce qui date d'avant l'appui reste muet
    bool m_firstBeat = false;
    double m_jetGainCoef = 0.02;
    double m_tap = -1, m_tapNext = -1, m_tapFade = 1.0, m_tapCoef = 0.001; // lecture de l'echo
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
