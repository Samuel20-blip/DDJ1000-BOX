// DDJ-1000BOX : le moteur audio demarre, charge une chanson et la joue.
// MondjMoteurTest bloque la publication d'une version (voir .github/workflows/build.yml).
// Panne des versions 604 et 629 : sans deck maitre du tempo, applyMainEffects lisait la
// place vide (nullptr) de la liste des decks et le moteur mourait au premier bloc.

#include <gtest/gtest.h>

#include <QTest>
#include <algorithm>
#include <cmath>
#include <vector>

#include "control/controlobject.h"
#include "controllers/midi/mondjrekordboxlink.h"
#include "effects/backends/builtin/mondjbeatfxdsp.h"
#include "effects/backends/builtin/mondjbeatfxeffect.h"
#include "effects/backends/builtin/mondjeq31effect.h"
#include "effects/backends/effectsbackendmanager.h"
#include "effects/effectchain.h"
#include "effects/effectparameterslotbase.h"
#include "effects/effectslot.h"
#include "effects/effectsmanager.h"
#include "effects/visibleeffectslist.h"
#include "engine/controls/cuecontrol.h"
#include "effects/backends/builtin/mondjpitchdsp.h"
#include "recording/mondjrecstart.h"
#include "test/signalpathtest.h"
#include "util/mondjecran.h"

class MondjMoteurTest : public BaseSignalPathTest {
  protected:
    TrackPointer chanson() {
        return Track::newTemporary(getTestDir().filePath(QStringLiteral("sine-30.wav")));
    }
    void blocs(int nombre) {
        for (int i = 0; i < nombre; ++i) {
            ProcessBuffer();
            QTest::qWait(1); // laisse le lecteur de fichiers travailler
        }
    }
    float niveauMaster() {
        float pic = 0.0f;
        for (const CSAMPLE v : m_pEngineMixer->getMainBuffer()) {
            pic = std::max(pic, std::abs(v));
        }
        return pic;
    }
};

class MondjInfoTest : public MondjMoteurTest {};

// Rien de charge, aucun deck maitre : le moteur doit simplement tourner.
TEST_F(MondjMoteurTest, TourneSansChansonNiMaitre) {
    blocs(50);
    EXPECT_EQ(1.0, ControlObject::get(ConfigKey(m_sMainGroup, "mondj_master_tempo")));
}

// Charger une chanson dans chaque deck, la jouer, et entendre du son sur le master.
TEST_F(MondjMoteurTest, ChargeEtJoueUneChanson) {
    blocs(10);
    Deck* const decks[] = {m_pMixerDeck1.get(), m_pMixerDeck2.get(), m_pMixerDeck3.get()};
    for (Deck* pDeck : decks) {
        const QString groupe = pDeck->getGroup();
        ASSERT_TRUE(loadTrack(pDeck, chanson()));
        ControlObject::set(ConfigKey(groupe, "play"), 1.0);
        float pic = 0.0f;
        for (int i = 0; i < 20; ++i) {
            blocs(5);
            pic = std::max(pic, niveauMaster());
        }
        EXPECT_GT(ControlObject::get(ConfigKey(groupe, "playposition")), 0.0) << qPrintable(groupe);
        EXPECT_GT(pic, 0.001f) << qPrintable(groupe);
        ControlObject::set(ConfigKey(groupe, "play"), 0.0);
        blocs(10);
    }
}

// Effets : rien d'infini ni de trop fort, et le son d'origine intact quand le bouton est a 0.
TEST_F(MondjMoteurTest, EffetsSains) {
    constexpr int kFrames = 256;
    std::vector<float> in(kFrames * 2);
    std::vector<float> out(kFrames * 2);
    const auto remplir = [&](int bloc) {
        for (int i = 0; i < kFrames; ++i) {
            const double t = (bloc * kFrames + i) / 44100.0;
            in[2 * i] = static_cast<float>(0.5 * std::sin(2 * 3.14159265 * 110.0 * t));
            in[2 * i + 1] = static_cast<float>(0.5 * std::sin(2 * 3.14159265 * 1500.0 * t));
        }
    };
    for (const int mode : {0, 1, 3, 5, 6, 14}) {
        for (const double level : {0.0, 0.5, 1.0}) {
            mondjfx::BeatFx fx;
            fx.init(44100);
            for (int b = 0; b < 400; ++b) {
                remplir(b);
                fx.process(in.data(), out.data(), kFrames, mode, 1.0, level, 0.47, b * kFrames / 44100.0 / 0.47, true);
                for (int i = 0; i < kFrames * 2; ++i) {
                    ASSERT_TRUE(std::isfinite(out[i])) << mode;
                    ASSERT_LT(std::abs(out[i]), 2.5f) << mode; // +souffle de l'ENIGMA JET
                    if (level == 0.0) {
                        ASSERT_NEAR(in[i], out[i], 1.0e-4f) << mode;
                    }
                }
            }
        }
    }
    // ECHO a 100 % : ce qui jouait avant l'appui ne ressort pas ; le beat d'apres se repete.
    {
        mondjfx::BeatFx fx;
        fx.init(44100);
        const auto energie = [&](int de, int a, float niveau, bool on) {
            double somme = 0;
            for (int b = de; b < a; ++b) {
                std::fill(in.begin(), in.end(), niveau);
                fx.process(in.data(), out.data(), kFrames, 1, 1.0, 1.0, 0.5, -1.0, on);
                for (const float v : out) {
                    somme += std::abs(v);
                }
            }
            return somme / ((a - de) * kFrames * 2);
        };
        energie(0, 200, 0.5f, false);                   // avant l'appui
        EXPECT_LT(energie(0, 200, 0.0f, true), 1.0e-3); // ON sur du silence : rien ne revient
        energie(0, 200, 0.0f, false);
        energie(0, 86, 0.5f, true);                  // ON : ce beat-la est ramasse
        EXPECT_GT(energie(0, 200, 0.0f, true), 0.3); // et se repete
    }
    for (const double ratio : {1.0, 1.335, 0.749}) {
        mondjfx::PitchDsp pitch;
        pitch.init(44100);
        for (int b = 0; b < 400; ++b) {
            remplir(b);
            pitch.process(in.data(), out.data(), kFrames, ratio);
            for (int i = 0; i < kFrames * 2; ++i) {
                ASSERT_TRUE(std::isfinite(out[i]));
                ASSERT_LT(std::abs(out[i]), 1.5f);
                if (ratio == 1.0) {
                    ASSERT_EQ(in[i], out[i]);
                }
            }
        }
    }
}

// Mixxx construit les effets a 96000 Hz puis joue a 44100 : l'echo doit revenir pile sur le temps
// (panne des versions jusqu'a 642 : 2,18 fois trop tard).
TEST_F(MondjMoteurTest, EchoRevientSurLeTemps) {
    constexpr int kFrames = 512;
    MondjBeatFxState etat(mixxx::EngineParameters(mixxx::audio::SampleRate(96000), 4096));
    MondjBeatFxEffect effet; // sans parametres : ECHO, 1/2 temps, LEVEL 50 %, ON
    const mixxx::EngineParameters audio(mixxx::audio::SampleRate(44100), kFrames);
    GroupFeatureState deck;
    deck.beat_length = {60.0 / 132.0, 1.0};
    std::vector<float> in(kFrames * 2);
    std::vector<float> out(kFrames * 2);
    int retour = -1;
    for (int b = 0; b < 100 && retour < 0; ++b) {
        std::fill(in.begin(), in.end(), 0.0f);
        if (b == 0) {
            std::fill(in.begin() + 400, in.begin() + 500, 0.5f);
        }
        effet.processChannel(&etat, in.data(), out.data(), audio, EffectEnableState::Enabled, deck);
        for (int i = 0; i < kFrames && b > 0; ++i) {
            if (std::abs(out[2 * i]) > 0.1f) {
                retour = b * kFrames + i - 200;
                break;
            }
        }
    }
    EXPECT_NEAR(retour, 0.5 * 60.0 / 132.0 * 44100.0, 3.0);
}

// Le DDJ decroche (annonces 0x11) : la connexion se refait seule. Connecte, rien n'est envoye.
TEST_F(MondjMoteurTest, DdjSeReconnecte) {
    using Link = mondj::RekordboxLink;
    Link link;
    const std::array<std::uint8_t, 8> hasard{1, 2, 3, 4, 5, 6, 7, 8};
    const auto recoit = [&](const Link::Bytes& m, std::int64_t ms) {
        return link.feed(m.data(), m.size(), ms, hasard);
    };
    const Link::Bytes annonce = Link::message(0x11, {});
    EXPECT_TRUE(recoit(annonce, 1000).empty()); // une seule : on ne bouge pas
    auto envoi = recoit(annonce, 1500);
    ASSERT_EQ(envoi.size(), 1u);
    EXPECT_EQ(envoi[0][9], 0x12);
    EXPECT_TRUE(recoit(annonce, 1700).empty()); // pas deux bonjours de suite
    // la reponse d'un vrai DDJ
    const Link::Bytes graineDdj{9, 8, 7, 6, 5, 4, 3, 2};
    const Link::Bytes graine(hasard.begin(), hasard.end());
    const Link::Bytes secret = Link::u32(0x09080706u ^ 0x680131FBu);
    Link::Bytes args;
    Link::add(&args, 0x03, Link::spread(graineDdj));
    Link::add(&args, 0x04, Link::spread(Link::u32(Link::hash(graine, secret))));
    envoi = recoit(Link::message(0x13, args), 1800);
    ASSERT_EQ(envoi.size(), 1u);
    EXPECT_EQ(envoi[0][9], 0x14);
    EXPECT_FALSE(link.takeConnected());
    recoit(Link::message(0x15, {}), 1900);
    EXPECT_TRUE(link.takeConnected());
    EXPECT_FALSE(link.takeConnected());
}

// Egaliseur 31 bandes : les 31 curseurs existent dans l'egaliseur principal, et il ne decale pas
// les numeros d'effets du mapping. A plat le son est intact, une bande montee ne sature pas.
TEST_F(MondjMoteurTest, Egaliseur31Bandes) {
    m_pEffectsManager->setup();
    const auto pManifest = m_pEffectsManager->getBackendManager()->getManifest(
            MondjEq31Effect::getId(), EffectBackendType::BuiltIn);
    ASSERT_TRUE(pManifest);
    EXPECT_EQ(m_pEffectsManager->getVisibleEffectsList()->indexOf(pManifest), -1);
    auto pSlot = m_pEffectsManager->getOutputEffectChain()->getEffectSlot(0);
    pSlot->loadEffectWithDefaults(pManifest);
    const auto pLast = pSlot->getEffectParameterSlot(EffectManifestParameter::ParameterType::Knob, 30);
    ASSERT_TRUE(pLast);
    EXPECT_TRUE(pLast->isLoaded());

    std::vector<float> in(1024);
    std::vector<float> out(1024);
    for (std::size_t i = 0; i < in.size(); ++i) {
        in[i] = std::sin(2.0f * 3.14159265f * 63.0f * static_cast<float>(i / 2) / 44100.0f);
    }
    mondjeq::Eq31 eq;
    eq.reset();
    mondjeq::Gains gains{};
    eq.process(in.data(), out.data(), 512, 44100.0, gains);
    EXPECT_EQ(in, out);
    gains[5] = 6.0; // 63 Hz
    double phase = 0.0;
    float peak = 0.0f;
    for (int b = 0; b < 200; ++b) {
        for (int i = 0; i < 512; ++i) {
            phase += 2.0 * 3.14159265358979 * 63.0 / 44100.0;
            in[2 * i] = in[2 * i + 1] = static_cast<float>(std::sin(phase));
        }
        eq.process(in.data(), out.data(), 512, 44100.0, gains);
        for (float v : out) {
            peak = b > 100 ? std::max(peak, std::abs(v)) : 0.0f;
        }
    }
    EXPECT_NEAR(peak, 1.0f, 0.02f);
}

// TV 4K : la skin a toujours la place d'un 1080p ; les ecrans habituels ne changent pas.
TEST_F(MondjMoteurTest, EcranTv4k) {
    EXPECT_NEAR(mondj::screenFactor(3840, 1280, 720), 2.0 / 3.0, 1e-9);  // 4K a 300 %
    EXPECT_NEAR(mondj::screenFactor(1920, 1280, 720), 2.0 / 3.0, 1e-9);  // 1080p a 150 %
    EXPECT_EQ(mondj::screenFactor(1920, 1920, 1080), 1.0);
    EXPECT_EQ(mondj::screenFactor(1920, 1536, 864), 1.0); // 1080p a 125 %
    EXPECT_EQ(mondj::screenFactor(3840, 1920, 1080), 1.0); // 4K a 200 %
    EXPECT_EQ(mondj::screenFactor(1366, 1366, 768), 1.0); // petit portable : jamais sous 100 %
}

// Bouton CUE : le mode Pioneer fait exactement les memes gestes que le mode Mixxx.
TEST_F(MondjMoteurTest, CuePioneerMemesGestes) {
    ASSERT_TRUE(loadTrack(m_pMixerDeck1.get(), chanson()));
    blocs(10);
    const auto co = [this](const char* nom) { return ConfigKey(m_sGroup1, QString::fromLatin1(nom)); };
    const auto gestes = [&](CueMode mode) {
        std::vector<double> etats;
        const auto noter = [&] {
            blocs(30);
            for (const char* nom : {"play", "playposition", "cue_point"}) {
                const double v = ControlObject::get(co(nom));
                etats.push_back(qstrcmp(nom, "cue_point") == 0
                                ? v / ControlObject::get(co("track_samples"))
                                : v);
            }
        };
        const auto bouton = [&](const char* nom, double v) {
            ControlObject::set(co(nom), v);
            noter();
        };
        ControlObject::set(co("cue_mode"), static_cast<double>(mode));
        ControlObject::set(co("play"), 0.0);
        ControlObject::set(co("playposition"), 0.1);
        blocs(30);
        ControlObject::set(co("cue_set"), 1.0);
        ControlObject::set(co("cue_set"), 0.0);
        bouton("play", 1.0);
        bouton("cue_default", 1.0); // en lecture : arrete et revient au point
        bouton("cue_default", 0.0);
        ControlObject::set(co("playposition"), 0.5);
        noter();
        bouton("cue_default", 1.0); // en pause ailleurs : pose le point
        bouton("cue_default", 0.0);
        bouton("cue_default", 1.0); // sur le point : joue tant qu'il est tenu
        bouton("cue_default", 0.0);
        bouton("cue_default", 1.0); // tenu + PLAY : la lecture continue
        bouton("play", 1.0);
        bouton("cue_default", 0.0);
        ControlObject::set(co("play"), 0.0);
        blocs(10);
        return etats;
    };
    const std::vector<double> mixxx = gestes(CueMode::Mixxx);
    const std::vector<double> pioneer = gestes(CueMode::Pioneer);
    ASSERT_EQ(mixxx.size(), pioneer.size());
    for (std::size_t i = 0; i < mixxx.size(); ++i) {
        // la position affichee n'est publiee que 15 fois par seconde
        EXPECT_NEAR(mixxx[i], pioneer[i], 0.005) << "geste " << i / 3 << ", valeur " << i % 3;
    }
}

// Bouton REC : rien ne part dans le silence, l'attaque du premier son est complete, et si la musique
// joue deja l'enregistrement part avec le premier bloc.
TEST_F(MondjMoteurTest, RecPartAvecLaMusique) {
    const std::vector<float> silence(6000, 0.0002f);
    std::vector<float> kick(6000, 0.0f);
    std::fill(kick.begin() + 2001, kick.end(), 0.5f);
    std::vector<float> premier;
    mondj::RecStart rec;
    for (int i = 0; i < 5; ++i) {
        EXPECT_FALSE(rec.feed(silence.data(), silence.size(), &premier));
    }
    ASSERT_TRUE(rec.feed(kick.data(), kick.size(), &premier));
    ASSERT_EQ(premier.size(), mondj::RecStart::kBefore + 4000);
    EXPECT_EQ(std::count(premier.begin(), premier.end(), 0.5f), 3999); // tout le kick y est
    rec.reset();
    ASSERT_TRUE(rec.feed(kick.data() + 3000, 3000, &premier));
    EXPECT_EQ(premier.size(), 3000u);
}

// Slip allume, deck arrete : un deplacement garde sa place quand on eteint le slip.
TEST_F(MondjInfoTest, SlipSuitLesDeplacementsArrete) {
    ASSERT_TRUE(loadTrack(m_pMixerDeck1.get(), chanson()));
    blocs(5);
    ControlObject::set(ConfigKey(m_sGroup1, "slip_enabled"), 1.0);
    blocs(5);
    ControlObject::set(ConfigKey(m_sGroup1, "playposition"), 0.5);
    blocs(5);
    ControlObject::set(ConfigKey(m_sGroup1, "slip_enabled"), 0.0);
    blocs(5);
    EXPECT_NEAR(0.5, ControlObject::get(ConfigKey(m_sGroup1, "playposition")), 0.01);
}
