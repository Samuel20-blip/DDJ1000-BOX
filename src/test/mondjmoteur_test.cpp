// DDJ-1000BOX : le moteur audio demarre, charge une chanson et la joue.
// MondjMoteurTest bloque la publication d'une version (voir .github/workflows/build.yml).
// Panne des versions 604 et 629 : sans deck maitre du tempo, applyMainEffects lisait la
// place vide (nullptr) de la liste des decks et le moteur mourait au premier bloc.

#include <gtest/gtest.h>

#include <QTest>
#include <algorithm>
#include <cmath>

#include "control/controlobject.h"
#include "test/signalpathtest.h"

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
