#pragma once

#include <QObject>
#include <QSet>
#include <QString>
#include <QTimer>
#include <memory>
#include <vector>

#include "mondj/sectionstore.h"
#include "track/track_decl.h"

class ControlProxy;
class ControlPushButton;
class ControlObject;

namespace mondj {

// Un par deck. Garde les sections de la piste chargee, gere les 8 pads de sections
// (SHIFT + HOT CUE sur le DDJ ou clic dans le logiciel) et le flip (ordre de lecture
// modifie en glissant les sections). Les sauts sont faits par le moteur audio a la
// mesure pres (mondj_jump_from / mondj_jump_to dans LoopingControl).
class SectionControl : public QObject {
    Q_OBJECT
  public:
    explicit SectionControl(const QString& group, QObject* pParent = nullptr);
    ~SectionControl() override;

    static SectionControl* forGroup(const QString& group);

    const SectionData& data() const {
        return m_data;
    }
    QString location() const {
        return m_location;
    }
    double positionSec() const;
    bool hasTrack() const {
        return !m_location.isEmpty();
    }

    // saut a la section i (a la fin de la mesure en cours si la piste joue)
    void jumpToSection(int index);
    // corrections de l'editeur de structure : sauvegarde immediate
    void applyEdit(const SectionData& edited);
    // fusionne les voisines de meme type, recompte les mesures, revient a l'ordre naturel
    static void normalizeData(SectionData* d);
    void resetToAnalysis();
    void setOrder(const std::vector<int>& order);
    bool isFlipped() const {
        return m_data.valid && !m_data.order.empty();
    }

    // section choisie pour l'editeur (clic dans la bande) ; -1 = section en cours
    int selected() const {
        return m_selected;
    }
    void setSelected(int index);
    int editTarget() const; // section selectionnee, sinon celle sous la tete de lecture

    // editeur de structure (chaque operation sauvegarde tout de suite)
    void editSetType(int index, const std::string& label);
    void editMoveEnd(int index, int deltaBars);
    void editSplit(int index, double atSec);
    void editRemove(int index);
    void editDownbeatHere(double sec);

    // vue « flippee » : la chanson dessinee dans l'ordre de lecture choisi.
    // Morceau de chanson [srcStart, srcEnd[ affiche a partir de dstStart (en secondes).
    struct Piece {
        int section;
        double srcStart;
        double srcEnd;
        double dstStart;
    };
    std::vector<Piece> displayPieces() const;

    // couleur de la section au temps donne (pour colorer les waveforms) ; sans sections,
    // couleur du deck. Rapide : appelee pour chaque colonne de pixels.
    void colorAt(double sec, float* r, float* g, float* b) const;
    // fraction de la piste (0..1) <-> position d'affichage (0..1)
    double toDisplay(double fraction) const;
    double fromDisplay(double displayFraction) const;

  signals:
    void dataChanged();

  private slots:
    void slotTrackChanged(const QString& group, TrackPointer pNew, TrackPointer pOld);
    void slotStoreChanged(const QString& location);
    void slotTick();
    void slotEnforceCueColors();
    void slotBeatsUpdated();

  private:
    void reload();
    // recale les mesures et les sections de l'analyse sur la grille de Mixxx (une fois)
    bool alignToMixxxGrid();
    bool m_aligning = false;
    int m_alignRetry = 0;
    static constexpr int kAlignVersion = 4; // 4 : grille juste (lecture MP3) + Intro au 1er temps
    void rebuildColors();
    double secToFrames(double sec) const;
    void armJump(double fromSec, double toSec);
    void clearJump();

    QString m_group;
    QString m_location;
    SectionData m_data;
    std::unique_ptr<ControlProxy> m_pPlayPos;
    std::unique_ptr<ControlProxy> m_pDuration;
    std::unique_ptr<ControlProxy> m_pSampleRate;
    std::unique_ptr<ControlProxy> m_pPlay;
    std::unique_ptr<ControlProxy> m_pJumpFrom;
    std::unique_ptr<ControlProxy> m_pJumpTo;
    std::vector<std::unique_ptr<ControlPushButton>> m_pads;
    std::unique_ptr<ControlObject> m_pSectionCount;
    std::vector<std::unique_ptr<ControlObject>> m_padTypes;
    std::unique_ptr<ControlObject> m_pActivePad;
    std::unique_ptr<ControlObject> m_pTrackId; // numero de la chanson, pour l'ecran du jog
    // attente avant le saut d'un pad de section : 0 = 1 temps, 1 = 4, 2 = 16, 3 = 32 temps
    std::unique_ptr<ControlObject> m_pSectionQuant;
    std::unique_ptr<ControlProxy> m_pQuantize;
    // SHIFT + bord de la jog : Slip de la grille en ms (le script remet ensuite 0)
    std::unique_ptr<ControlObject> m_pGridSlip;
    // les hot cues suivent la grille quand on la fait glisser (garde d'une session a l'autre)
    std::unique_ptr<ControlObject> m_pCuesFollow;
    // version restructuree (flip) : decalage (fraction) a ajouter a la position du fichier pour
    // obtenir le temps de la version restructuree, et duree totale (fraction) ; -1 = pas de flip
    std::unique_ptr<ControlObject> m_pFlipDecalage;
    std::unique_ptr<ControlObject> m_pFlipTotal;
    // Active Loops : la boucle est armee juste avant son debut (le moteur la ferme pile)
    std::unique_ptr<ControlProxy> m_pLoopStart;
    std::unique_ptr<ControlProxy> m_pLoopEnd;
    std::unique_ptr<ControlProxy> m_pLoopEnabled;
    std::unique_ptr<ControlProxy> m_pReloop;
    QSet<int> m_armedLoops;
    TrackPointer m_pTrack;
    void checkActiveLoops();
    void watchTrack(const TrackPointer& pTrack);
    // DDJ-1000BOX : remplace la grille de l'analyse de Mixxx par celle d'Engine DJ
    bool applyEngineDjGrid(const TrackPointer& pTrack);
    void calerHotCuesUneFois(const TrackPointer& pTrack);
    QTimer m_timer;
    struct ColorSpan {
        double start;
        double end;
        float r, g, b;
    };
    std::vector<ColorSpan> m_colorSpans;
    float m_deckR = 0.f, m_deckG = 0.f, m_deckB = 0.f;
    int m_selected = -1;
    int m_flipArmedFrom = -1; // section dont la fin est armee pour le flip
    bool m_padJumpPending = false;
    int m_pendingIndex = -1;
    double m_pendingFromSec = -1.0;
    double m_dernierePos = -1.0; // position au tic precedent (40 ms) : detecte un saut
};

} // namespace mondj
