// DDJ-1000BOX : le moteur audio demarre, charge une chanson et la joue.
// MondjMoteurTest bloque la publication d'une version (voir .github/workflows/build.yml).
// Panne des versions 604 et 629 : sans deck maitre du tempo, applyMainEffects lisait la
// place vide (nullptr) de la liste des decks et le moteur mourait au premier bloc.

#include <gtest/gtest.h>

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QTemporaryDir>
#include <QTest>
#include <algorithm>
#include <cmath>
#include <complex>
#include <iostream>
#include <random>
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
#include "mondj/stemcache.h"
#include "mondj/stemkey.h"
#include "mondj/stemmanager.h"
#include "mondj/stemmixer.h"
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
    // Sous Windows, qWait(1) dure 15 ms : ici on attend le lecteur de fichiers un bloc sur 8.
    void vite(int nombre) {
        for (int i = 0; i < nombre; ++i) {
            ProcessBuffer();
            if (++m_blocsVite % 8 == 0) {
                QTest::qWait(1);
            } else {
                QCoreApplication::processEvents();
            }
        }
    }
    int m_blocsVite = 0;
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

// ---- STEMS --------------------------------------------------------------

namespace {
// Faux stems : drums = chanson x .5, bass = chanson x .3, vocals = chanson x .2 (donc other = 0).
std::shared_ptr<mondj::StemData> fauxStems(std::uint64_t key, const std::vector<float>& chanson) {
    auto pData = std::make_shared<mondj::StemData>();
    pData->key = key;
    pData->frames = static_cast<std::int64_t>(chanson.size() / 2);
    for (std::size_t f = 0; f < chanson.size() / 2; ++f) {
        for (const float part : {0.5f, 0.3f, 0.2f}) {
            for (int c = 0; c < 2; ++c) {
                pData->pcm.push_back(static_cast<std::int16_t>(std::lround(chanson[2 * f + c] * part / mondj::StemData::kScale)));
            }
        }
    }
    return pData;
}
} // namespace

// Le melange : original intact quand tout est la, bonne partie retiree, a l'endroit et a l'envers.
TEST_F(MondjMoteurTest, StemsMelange) {
    constexpr int kFrames = 20000;
    std::vector<float> chanson(kFrames * 2);
    for (int i = 0; i < kFrames * 2; ++i) {
        chanson[i] = 0.8f * std::sin(0.013f * i * (1.0f + i * 1e-5f));
    }
    mondj::StemMixer melange;
    melange.expect(7);
    EXPECT_FALSE(melange.publish(fauxStems(8, chanson))); // le deck a change de chanson
    ASSERT_TRUE(melange.publish(fauxStems(7, chanson)));
    std::vector<float> bloc = chanson;
    melange.process(bloc.data(), 0, kFrames, 0, kFrames, false, 44100);
    EXPECT_EQ(bloc, chanson); // bit a bit
    melange.setGain(mondj::kStemVocals, 0.0f);
    melange.process(bloc.data(), 0, kFrames, 0, kFrames, false, 44100);
    float saut = 0;
    for (int f = 1; f < kFrames; ++f) {
        if (f > 1000) {
            ASSERT_NEAR(bloc[2 * f], chanson[2 * f] * 0.8f, 2e-4f) << f; // instrumental
        }
        saut = std::max(saut, std::abs((bloc[2 * f] - bloc[2 * f - 2]) - (chanson[2 * f] - chanson[2 * f - 2])));
    }
    EXPECT_LT(saut, 0.02f); // aucun clic
    // a l'envers, avec le debut du bloc deja rempli de silence (bout de la chanson)
    std::vector<float> envers(4000);
    for (int i = 0; i < 2000; ++i) {
        const int f = 5000 + 1999 - i;
        envers[2 * i] = i < 100 ? 0.0f : chanson[2 * f];
        envers[2 * i + 1] = i < 100 ? 0.0f : chanson[2 * f + 1];
    }
    melange.process(envers.data(), 5000, 2000, 100, 2000, true, 44100);
    EXPECT_EQ(envers[0], 0.0f);
    for (int i = 100; i < 2000; ++i) {
        ASSERT_NEAR(envers[2 * i + 1], chanson[2 * (6999 - i) + 1] * 0.8f, 2e-4f);
    }
    // acapella
    for (int s = 0; s < 3; ++s) {
        melange.setGain(s, 0.0f);
    }
    melange.setGain(mondj::kStemVocals, 1.0f);
    bloc = chanson;
    melange.process(bloc.data(), 0, kFrames, 0, kFrames, false, 44100);
    EXPECT_NEAR(bloc[30001], chanson[30001] * 0.2f, 2e-4f);
}

// Dans un vrai deck : les stems arrivent pendant que la chanson joue ; couper et remettre s'entend.
TEST_F(MondjMoteurTest, StemsDansLeDeck) {
    TrackPointer pTrack = chanson();
    ASSERT_TRUE(loadTrack(m_pMixerDeck1.get(), pTrack));
    mondj::StemMixer* const pStems = m_pChannel1->getEngineBuffer()->mondjStemMixer();
    EXPECT_EQ(pStems->expected(), mondj::stemKey(pTrack->getLocation()));
    ControlObject::set(ConfigKey(m_sGroup1, "play"), 1.0);
    ControlObject::set(ConfigKey(QStringLiteral("[Channel1_Stem1]"), "mute"), 1.0);
    const auto niveau = [&] {
        blocs(10);
        float pic = 0;
        for (int i = 0; i < 10; ++i) {
            blocs(1);
            pic = std::max(pic, niveauMaster());
        }
        return pic;
    };
    const float avant = niveau();
    ASSERT_GT(avant, 0.001f); // pas encore de stems : couper ne change rien
    // stems silencieux : tout est dans OTHER
    auto pData = std::make_shared<mondj::StemData>();
    pData->key = pStems->expected();
    pData->frames = 30 * 44100;
    pData->pcm.assign(static_cast<std::size_t>(pData->frames) * mondj::StemData::kChannels, 0);
    ASSERT_TRUE(pStems->publish(pData));
    m_pChannel1->mondjSetStemsState(2, false);
    EXPECT_EQ(4.0, ControlObject::get(ConfigKey(m_sGroup1, "stem_count")));
    EXPECT_NEAR(niveau(), avant, 0.02f * avant);
    ControlObject::set(ConfigKey(QStringLiteral("[Channel1_Stem3]"), "mute"), 1.0);
    EXPECT_LT(niveau(), 0.001f * avant);
    ControlObject::set(ConfigKey(QStringLiteral("[Channel1_Stem3]"), "mute"), 0.0);
    EXPECT_NEAR(niveau(), avant, 0.02f * avant);
    // une autre chanson : plus de stems, son complet
    ControlObject::set(ConfigKey(m_sGroup1, "play"), 0.0);
    blocs(5);
    ASSERT_TRUE(loadTrack(m_pMixerDeck1.get(), chanson()));
    EXPECT_FALSE(pStems->ready());
    QTest::qWait(20);
    EXPECT_EQ(0.0, ControlObject::get(ConfigKey(m_sGroup1, "stem_count")));
}

// Effets sur un stem : les deux sons redonnent la chanson, et chaque stem va au bon endroit.
TEST_F(MondjMoteurTest, StemsEffetsMelange) {
    constexpr int kFrames = 6000;
    std::vector<float> chanson(kFrames * 2);
    for (int i = 0; i < kFrames * 2; ++i) {
        chanson[i] = 0.7f * std::sin(0.02f * i);
    }
    for (const bool envers : {false, true}) {
        mondj::StemMixer melange;
        melange.expect(3);
        ASSERT_TRUE(melange.publish(fauxStems(3, chanson)));
        for (int s = 0; s < 4; ++s) {
            melange.setFx(s, s == mondj::kStemVocals);
        }
        melange.setGain(mondj::kStemBass, 0.0f);
        std::vector<float> lu(kFrames * 2);
        for (int i = 0; i < kFrames; ++i) {
            const int src = envers ? kFrames - 1 - i : i;
            lu[2 * i] = chanson[2 * src];
            lu[2 * i + 1] = chanson[2 * src + 1];
        }
        std::vector<float> deux(kFrames * 4);
        melange.processSplit(lu.data(), deux.data(), 0, kFrames, 0, kFrames, envers, 44100);
        for (int i = 0; i < kFrames; ++i) {
            ASSERT_NEAR(deux[4 * i], lu[2 * i] * 0.2f, 2e-4f) << i;          // voix, vers les effets
            ASSERT_NEAR(deux[4 * i + 3], lu[2 * i + 1] * 0.5f, 2e-4f) << i; // drums ; bass coupee
        }
    }
}

// Dans un vrai deck, avec un vrai effet (passe-bas sur l'unite 1) : 3000 Hz = voix, 200 Hz = bass.
TEST_F(MondjMoteurTest, StemsEffetsDansLeDeck) {
    QTemporaryDir dossier;
    const QString fichier = dossier.filePath(QStringLiteral("deux.wav"));
    constexpr int kFrames = 40 * 44100;
    const auto partie = [](int f, double hz, double force) {
        return static_cast<float>(force * std::sin(2 * 3.14159265358979 * hz * f / 44100.0));
    };
    {
        QFile wav(fichier);
        ASSERT_TRUE(wav.open(QIODevice::WriteOnly));
        QByteArray donnees(kFrames * 4, Qt::Uninitialized);
        auto* const p = reinterpret_cast<qint16*>(donnees.data());
        for (int i = 0; i < kFrames; ++i) {
            p[2 * i] = p[2 * i + 1] = static_cast<qint16>(std::lround(32767 * (partie(i, 3000, 0.2) + partie(i, 200, 0.3))));
        }
        const auto u32 = [](quint32 v) { return QByteArray(reinterpret_cast<const char*>(&v), 4); };
        wav.write("RIFF" + u32(36 + donnees.size()) + "WAVEfmt " + u32(16) + u32(0x00020001) + u32(44100) + u32(176400) + u32(0x00100004) + "data" + u32(donnees.size()) + donnees);
    }
    m_pEffectsManager->setup();
    const auto pUnite = m_pEffectsManager->getStandardEffectChain(0);
    pUnite->getEffectSlot(0)->loadEffectWithDefaults(
            m_pEffectsManager->getBackendManager()->getManifest(QStringLiteral("org.mixxx.effects.filter"), EffectBackendType::BuiltIn));
    const QString unite = QStringLiteral("[EffectRack1_EffectUnit1]");
    ControlObject::set(ConfigKey(unite, "mix"), 1.0);
    ControlObject::set(ConfigKey(unite, "group_[Channel1]_enable"), 1.0);
    ControlObject::set(ConfigKey(QStringLiteral("[EffectRack1_EffectUnit1_Effect1]"), "enabled"), 1.0);
    ControlObject::set(ConfigKey(QStringLiteral("[EffectRack1_EffectUnit1_Effect1]"), "parameter1"), 300.0);
    const auto stem = [&](int s, const char* cle, double v) { ControlObject::set(ConfigKey(QStringLiteral("[Channel1_Stem%1]").arg(s), cle), v); };

    struct Son {
        double grave, voix, saut;
    };
    // force de 200 Hz et de 3000 Hz (canal gauche) pendant `nombre` blocs, et le plus grand ecart entre deux echantillons
    const double rythme = ControlObject::get(ConfigKey(QStringLiteral("[App]"), "samplerate"));
    const auto ecouter = [&](int nombre, double vitesse, double hauteur) {
        std::vector<float> x;
        for (int b = 0; b < nombre; ++b) {
            vite(1);
            const auto bloc = m_pEngineMixer->getMainBuffer();
            for (std::size_t i = 0; i < static_cast<std::size_t>(kProcessBufferSize); i += 2) {
                x.push_back(bloc[i]);
            }
        }
        Q_UNUSED(vitesse);
        const auto force = [&](double hz) {
            std::complex<double> z;
            for (std::size_t i = 0; i < x.size(); ++i) {
                const double hann = 0.5 - 0.5 * std::cos(2 * 3.14159265358979 * i / x.size());
                z += hann * x[i] * std::polar(1.0, -2 * 3.14159265358979 * hz * hauteur * i / rythme);
            }
            return std::abs(z) * 4 / x.size();
        };
        double saut = 0;
        for (std::size_t i = 1; i < x.size(); ++i) {
            saut = std::max(saut, static_cast<double>(std::abs(x[i] - x[i - 1])));
        }
        return Son{force(200), force(3000), saut};
    };

    for (const double moteur : {0.0, 2.0}) { // SoundTouch, puis Rubber Band
        for (const bool keylock : {false, true}) {
            SCOPED_TRACE(testing::Message() << "moteur " << moteur << " keylock " << keylock);
            ControlObject::set(ConfigKey(QStringLiteral("[App]"), "keylock_engine"), moteur);
            ControlObject::set(ConfigKey(m_sGroup1, "keylock"), keylock);
            ControlObject::set(ConfigKey(m_sGroup1, "rate"), 0.5);
            ASSERT_TRUE(loadTrack(m_pMixerDeck1.get(), Track::newTemporary(fichier)));
            const double hauteur = keylock ? 1.0 : ControlObject::get(ConfigKey(m_sGroup1, "rate_ratio"));
            mondj::StemMixer* const pStems = m_pChannel1->getEngineBuffer()->mondjStemMixer();
            auto pData = std::make_shared<mondj::StemData>();
            pData->key = pStems->expected();
            pData->frames = kFrames;
            pData->pcm.assign(static_cast<std::size_t>(kFrames) * mondj::StemData::kChannels, 0);
            for (int i = 0; i < kFrames; ++i) {
                pData->pcm[i * 6 + 2] = pData->pcm[i * 6 + 3] = static_cast<std::int16_t>(std::lround(partie(i, 200, 0.3) * 16384));
                pData->pcm[i * 6 + 4] = pData->pcm[i * 6 + 5] = static_cast<std::int16_t>(std::lround(partie(i, 3000, 0.2) * 16384));
            }
            ASSERT_TRUE(pStems->publish(pData));
            m_pChannel1->mondjSetStemsState(2, false);
            QTest::qWait(20);
            ControlObject::set(ConfigKey(unite, "enabled"), 0.0);
            ControlObject::set(ConfigKey(m_sGroup1, "play"), 1.0);
            vite(40);
            const Son normal = ecouter(60, 0, hauteur);
            ASSERT_GT(normal.voix, 0.02);

            // effets eteints, on choisit la voix pendant que ca joue : on ne doit RIEN entendre
            EXPECT_EQ(2, m_pChannel1->getEngineBuffer()->getChannelCount());
            stem(4, "mondj_fx", 1);
            const Son passage = ecouter(6, 0, hauteur);
            EXPECT_EQ(4, m_pChannel1->getEngineBuffer()->getChannelCount());
            EXPECT_LT(passage.saut, 1.6 * normal.saut);
            vite(20);
            const Son choisi = ecouter(60, 0, hauteur);
            EXPECT_NEAR(choisi.voix, normal.voix, 0.05 * normal.voix);
            EXPECT_NEAR(choisi.grave, normal.grave, 0.05 * normal.grave);

            // passe-bas ON : la voix part, la bass reste
            ControlObject::set(ConfigKey(unite, "enabled"), 1.0);
            vite(20);
            const Son voix = ecouter(60, 0, hauteur);
            EXPECT_LT(voix.voix, 0.1 * normal.voix);
            EXPECT_NEAR(voix.grave, normal.grave, 0.05 * normal.grave);
            // seulement la bass : la voix revient intacte
            stem(4, "mondj_fx", 0);
            stem(2, "mondj_fx", 1);
            vite(20);
            const Son bass = ecouter(60, 0, hauteur);
            EXPECT_NEAR(bass.voix, normal.voix, 0.05 * normal.voix);
            // aucun stem choisi : toute la chanson dans l'effet
            stem(2, "mondj_fx", 0);
            vite(20);
            const Son tout = ecouter(60, 0, hauteur);
            EXPECT_LT(tout.voix, 0.1 * normal.voix);
            // couper un stem marche toujours, l'autre continue
            ControlObject::set(ConfigKey(unite, "enabled"), 0.0);
            stem(2, "mute", 1);
            vite(20);
            const Son coupe = ecouter(60, 0, hauteur);
            EXPECT_LT(coupe.grave, 0.01 * normal.grave);
            EXPECT_NEAR(coupe.voix, normal.voix, 0.05 * normal.voix);
            stem(2, "mute", 0);
            stem(4, "mondj_fx", 1);
            // saut dans la chanson, boucle : toujours la
            ControlObject::set(ConfigKey(m_sGroup1, "playposition"), 0.6);
            vite(20);
            EXPECT_NEAR(ecouter(60, 0, hauteur).grave, normal.grave, 0.05 * normal.grave);
            EXPECT_NEAR(ControlObject::get(ConfigKey(m_sGroup1, "playposition")), 0.6, 0.1);

            ControlObject::set(ConfigKey(m_sGroup1, "play"), 0.0);
            vite(5);
        }
    }
    // nouvelle chanson : plus rien de choisi, chemin normal
    ASSERT_TRUE(loadTrack(m_pMixerDeck1.get(), chanson()));
    QTest::qWait(20);
    EXPECT_EQ(2, m_pChannel1->getEngineBuffer()->getChannelCount());
    EXPECT_EQ(0.0, ControlObject::get(ConfigKey(QStringLiteral("[Channel1_Stem4]"), "mondj_fx")));
}

// 1500 gestes au hasard : rien d'infini, rien de trop fort, rien ne plante.
TEST_F(MondjMoteurTest, StemsGestesAuHasard) {
    std::mt19937 hasard(12);
    const auto de = [&](int n) { return static_cast<int>(hasard() % n); };
    const auto regler = [&](const QString& g, const char* cle, double v) { ControlObject::set(ConfigKey(g, cle), v); };
    TrackPointer pTrack = chanson();
    for (int tour = 0; tour < 6; ++tour) {
        regler(m_sGroup1, "play", 0);
        vite(2);
        ASSERT_TRUE(loadTrack(m_pMixerDeck1.get(), pTrack));
        mondj::StemMixer* const pStems = m_pChannel1->getEngineBuffer()->mondjStemMixer();
        auto pData = std::make_shared<mondj::StemData>();
        pData->key = pStems->expected();
        pData->frames = 29 * 44100; // un peu plus court que la chanson
        pData->pcm.resize(static_cast<std::size_t>(pData->frames) * mondj::StemData::kChannels);
        for (std::size_t i = 0; i < pData->pcm.size(); i += 5) {
            pData->pcm[i] = static_cast<std::int16_t>(de(8000) - 4000);
        }
        regler(QStringLiteral("[App]"), "keylock_engine", tour % 2 ? 2 : 0);
        for (int geste = 0; geste < 250; ++geste) {
            if (geste == 20) {
                ASSERT_TRUE(pStems->publish(pData));
                m_pChannel1->mondjSetStemsState(2, false);
            }
            const QString stem = QStringLiteral("[Channel1_Stem%1]").arg(1 + de(4));
            switch (de(12)) {
            case 0: regler(m_sGroup1, "play", de(4) ? 1 : 0); break;
            case 1: regler(m_sGroup1, "playposition", de(1100) / 1000.0 - 0.05); break;
            case 2: regler(m_sGroup1, "reverse", de(3) ? 0 : 1); break;
            case 3: regler(m_sGroup1, "keylock", de(2)); break;
            case 4: regler(m_sGroup1, "rate", de(200) / 100.0 - 1); break;
            case 5: regler(stem, "mute", de(2)); break;
            case 6: regler(stem, "volume", de(100) / 100.0); break;
            case 7:
            case 8: regler(stem, "mondj_fx", de(2)); break;
            case 9: regler(m_sGroup1, "beatloop_activate", 1); break;
            case 10: regler(m_sGroup1, "slip_enabled", de(2)); break;
            case 11:
                regler(m_sGroup1, "scratch2_enable", 1);
                regler(m_sGroup1, "scratch2", de(800) / 100.0 - 4);
                vite(2);
                regler(m_sGroup1, "scratch2_enable", 0);
                break;
            }
            vite(1 + de(3));
            for (const CSAMPLE v : m_pEngineMixer->getMainBuffer()) {
                ASSERT_TRUE(std::isfinite(v)) << tour << " " << geste;
                ASSERT_LT(std::abs(v), 4.0f) << tour << " " << geste;
            }
        }
    }
}

// La reserve : ecrire, relire a l'identique, fichier abime, place maximum.
TEST_F(MondjMoteurTest, StemsReserve) {
    QTemporaryDir dossier;
    std::vector<float> chanson(40000);
    for (std::size_t i = 0; i < chanson.size(); ++i) {
        chanson[i] = std::sin(0.03f * i);
    }
    const auto pData = fauxStems(5, chanson);
    const QString dir = dossier.filePath(QStringLiteral("é & 100% #1"));
    const QString a = mondj::StemCache::fileFor(dir, QStringLiteral("a.mp3"), 10.0, 44100);
    const QString b = mondj::StemCache::fileFor(dir, QStringLiteral("b.mp3"), 10.0, 44100);
    EXPECT_NE(a, b);
    ASSERT_TRUE(mondj::StemCache::save(a, *pData, 44100));
    const auto pRelu = mondj::StemCache::load(a, 5);
    ASSERT_TRUE(pRelu);
    EXPECT_EQ(pRelu->pcm, pData->pcm);
    QTest::qWait(1100);
    ASSERT_TRUE(mondj::StemCache::save(b, *pData, 44100));
    EXPECT_EQ(2, mondj::StemCache::count(dir));
    QTest::qWait(1100);
    mondj::StemCache::touch(a); // a vient de servir : c'est b qui part
    EXPECT_EQ(1, mondj::StemCache::prune(dir, mondj::StemCache::used(dir) - 1));
    EXPECT_TRUE(QFile::exists(a));
    QFile abime(b);
    ASSERT_TRUE(abime.open(QIODevice::WriteOnly));
    abime.write("n'importe quoi");
    abime.close();
    EXPECT_FALSE(mondj::StemCache::load(b, 5));
    EXPECT_FALSE(QFile::exists(b));
}

// Toute la chaine avec le vrai moteur. Seulement si MONDJ_TEST_PYTHON est donne (et MONDJ_TEST_CHANSONS : fichiers, un par ligne).
// En mode « copie », la voix rendue est la chanson entiere : la couper doit donner le silence, donc tout est aligne.
TEST_F(MondjInfoTest, StemsChaineComplete) {
    const QString python = qEnvironmentVariable("MONDJ_TEST_PYTHON");
    if (python.isEmpty()) {
        GTEST_SKIP();
    }
    qputenv("MONDJ_STEMS_ESSAI", "copie");
    QTemporaryDir dossier;
    const QString reserve = dossier.filePath(QStringLiteral("Stems é"));
    config()->setValue(ConfigKey("[MonDJStems]", "python"), python);
    config()->setValue(ConfigKey("[MonDJStems]", "folder"), reserve);
    const auto decks = [this] { return QList<EngineDeck*>{m_pChannel1, m_pChannel2, m_pChannel3}; };
    const auto etat = [&](const QString& g) { return ControlObject::get(ConfigKey(g, "mondj_stems_etat")); };
    const auto attendre = [&](const QString& g, double voulu, int sec) {
        for (int i = 0; i < sec * 50 && etat(g) != voulu; ++i) {
            ProcessBuffer();
            QTest::qWait(20);
        }
        return etat(g) == voulu;
    };
    const auto niveau = [&] {
        blocs(20);
        float pic = 0;
        for (int i = 0; i < 60; ++i) {
            blocs(1);
            pic = std::max(pic, niveauMaster());
        }
        return pic;
    };
    const ConfigKey voix("[Channel1_Stem4]", "mute");
    const QStringList chansons = qEnvironmentVariable("MONDJ_TEST_CHANSONS", getTestDir().filePath("sine-30.wav")).split('\n');
    for (int tour = 0; tour < 2; ++tour) {
        auto pManager = std::make_unique<mondj::StemManager>(config(), decks);
        // chansons changees tres vite : celles qui ne sont plus la sont abandonnees, la derniere arrive
        if (tour == 0 && chansons.size() > 3) {
            QElapsedTimer chrono;
            chrono.start();
            for (const int i : {1, 2, 3}) {
                ASSERT_TRUE(loadTrack(m_pMixerDeck3.get(), Track::newTemporary(chansons[i])));
                ASSERT_TRUE(attendre(m_sGroup3, 1, 60));
                QTest::qWait(i == 1 ? 1500 : 200);
            }
            ASSERT_TRUE(attendre(m_sGroup3, 2, 60));
            std::cout << "changees vite : " << chrono.elapsed() << " ms, " << mondj::StemCache::count(reserve) << " separee(s)\n";
            m_pMixerDeck3->slotEjectTrack(1.0);
        }
        for (const QString& fichier : chansons) {
            QElapsedTimer chrono;
            chrono.start();
            TrackPointer pTrack = Track::newTemporary(fichier);
            ASSERT_TRUE(loadTrack(m_pMixerDeck1.get(), pTrack));
            ControlObject::set(ConfigKey(m_sGroup1, "play"), 1.0);
            ASSERT_TRUE(attendre(m_sGroup1, 1, 60) || etat(m_sGroup1) == 2) << qPrintable(fichier);
            ControlObject::set(voix, 1.0); // trop tot : sans effet quand les stems arrivent
            ASSERT_TRUE(attendre(m_sGroup1, 2, 120)) << qPrintable(fichier);
            EXPECT_EQ(0.0, ControlObject::get(voix));
            EXPECT_EQ(4.0, ControlObject::get(ConfigKey(m_sGroup1, "stem_count")));
            const qint64 duree = chrono.elapsed();
            // chemin normal, puis chemin en deux sons (effets sur la voix)
            for (const double fx : {0.0, 1.0})
            for (const double place : {0.1, 0.5, 0.8}) {
                for (const double sens : {0.0, 1.0}) {
                    ControlObject::set(ConfigKey(QStringLiteral("[Channel1_Stem4]"), "mondj_fx"), fx);
                    ControlObject::set(ConfigKey(m_sGroup1, "reverse"), sens);
                    ControlObject::set(ConfigKey(m_sGroup1, "playposition"), place);
                    const float plein = niveau();
                    ControlObject::set(voix, 1.0);
                    const float coupe = niveau();
                    ControlObject::set(voix, 0.0);
                    EXPECT_GT(plein, 0.01f) << qPrintable(fichier) << place;
                    EXPECT_LT(coupe, 0.003f * plein) << qPrintable(fichier) << place << " a l'envers " << sens << " fx " << fx;
                }
            }
            ControlObject::set(ConfigKey(m_sGroup1, "reverse"), 0.0);
            // meme chanson sur le deck 2 : tout de suite
            ASSERT_TRUE(loadTrack(m_pMixerDeck2.get(), pTrack));
            EXPECT_TRUE(attendre(m_sGroup2, 2, 1));
            std::cout << "tour " << tour << " : " << qPrintable(fichier) << " prets en " << duree << " ms\n";
            ControlObject::set(ConfigKey(m_sGroup1, "play"), 0.0);
            blocs(5);
            m_pMixerDeck2->slotEjectTrack(1.0);
            m_pMixerDeck1->slotEjectTrack(1.0);
            EXPECT_TRUE(attendre(m_sGroup1, 0, 2));
        }
        QTest::qWait(500);
        QElapsedTimer fin;
        fin.start();
        pManager.reset();
        EXPECT_LT(fin.elapsed(), 4000);
    }
    EXPECT_EQ(chansons.size(), mondj::StemCache::count(reserve));
}
