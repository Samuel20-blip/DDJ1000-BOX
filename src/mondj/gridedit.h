#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <functional>
#include <utility>
#include <vector>

#include "mondj/sectionstore.h"
#include "track/beats.h"
#include "track/track_decl.h"

namespace mondj {

class SectionControl;

// Couleur fixe de chaque hot cue (A..H), la meme que sur les pads du DDJ.
quint32 hotcueColor(int index);

// Toutes les corrections de l'editeur (grille de Mixxx, downbeats, hot cues, loops,
// sections, phrases), avec Undo / Redo. Une session par deck ; aussi utilisee par
// SHIFT + jog (Slip). Les temps sont en secondes depuis le debut de la piste.
//
// Downbeats : chacun epingle un temps de la grille a une position et en fait un « 1 ».
// Entre deux downbeats, la grille de base est etiree pour qu'un nombre entier de temps
// tombe pile entre eux ; avant le premier et apres le dernier, elle est seulement decalee.
// Hot cues, loops, sections et phrases restent sur leur temps de la grille.
class EditSession : public QObject {
    Q_OBJECT
  public:
    enum CueKind { KindHotCue = 0, KindSavedLoop = 1, KindActiveLoop = 2 };

    explicit EditSession(const QString& group, QObject* pParent = nullptr);

    static EditSession* forGroup(const QString& group);

    QString group() const {
        return m_group;
    }
    TrackPointer track() const;
    SectionControl* sections() const;
    bool valid() const;
    double sampleRate() const;
    double durationSec() const;

    // ---- grille
    std::vector<double> beats() const;           // tous les temps de la grille de Mixxx
    std::vector<double> downbeatMarkers() const; // downbeats poses a la main
    double bpm() const;
    int nearestBeat(const std::vector<double>& b, double sec) const;

    void slip(double sec);    // deplace toute la grille (et tout ce qui suit)
    void jogSlip(double sec); // SHIFT + jog : une seule etape d'historique par geste
    void setBpm(double bpm);
    void scaleBpm(double factor); // 2 ou 0,5
    void tapBpm(double bpm) {
        setBpm(bpm);
    }
    void addDownbeat(double sec); // « + Set Downbeat »
    void moveDownbeat(int index, double sec);
    void removeDownbeat(int index);
    void analyzeFixed();   // grille a tempo constant, d'apres l'analyse
    void analyzeDynamic(); // grille qui suit chaque temps detecte

    // ---- hot cues et loops (index de hot cue 0..7)
    int addHotCue(double sec, int index = -1); // -1 si les 8 sont pris (ou index occupe)
    int addLoop(double sec, double lengthSec, bool active);
    void moveCue(int hotcue, double sec);
    void setCueLabel(int hotcue, const QString& label);
    void deleteCue(int hotcue);
    void setCueKind(int hotcue, int kind, double loopLengthSec);
    bool isActiveLoop(int hotcue) const;

    // ---- sections et phrases
    void moveSectionStart(int index, double sec);
    void setSectionType(int index, const QString& label);
    // texte vide = ajoutee ; sinon la raison du refus
    QString addSection(double sec, const QString& label);
    // la zone [a, b] devient une section (les voisines sont coupees ou remplacees)
    QString addSectionRange(double a, double b, const QString& label);
    void deleteSection(int index);
    void addPhrase(double sec);
    void movePhrase(int section, int phrase, double sec);
    void deletePhrase(int section, int phrase);

    // ---- historique
    bool canUndo() const;
    bool canRedo() const;
    QString nextUndo() const;
    QString nextRedo() const;
    void undo();
    void redo();
    void resetToAnalysis(); // grille d'origine + sections de l'analyse
    void reanalyze();       // refait l'analyse de la structure

  signals:
    void changed();

  private:
    struct CueState {
        int type = 0;
        int hotcue = -1;
        double start = -1.0;
        double end = -1.0;
        QString label;
    };
    struct Snapshot {
        QString what;
        QString location;
        mixxx::BeatsPointer beats;
        std::vector<CueState> cues;
        double mainCue = -1.0;
        SectionData data;
    };

    Snapshot capture(const QString& what) const;
    void restore(const Snapshot& s);
    void begin(const QString& what);
    bool setGrid(const mixxx::BeatsPointer& pBeats);
    void rememberOriginalGrid(SectionData* d) const;
    SectionData currentData() const;
    void storeData(const SectionData& d);
    mixxx::BeatsPointer gridFromPositions(const std::vector<double>& secs) const;
    std::vector<double> beatsOf(const mixxx::BeatsPointer& pBeats) const;
    mixxx::BeatsPointer baseGrid(const SectionData& d) const;
    void setBase(SectionData* d, const mixxx::BeatsPointer& pBase) const;
    // grille calculee depuis la base et les downbeats ; *pDowns recoit les « 1 »
    using Pins = std::vector<std::pair<int, double>>; // (temps de la base, position)
    std::vector<double> pinnedGrid(const std::vector<double>& base,
            Pins pins,
            std::vector<double>* pDowns) const;
    Pins pinsOf(const SectionData& d, const std::vector<double>& base) const;
    // remplace la grille ; tout ce qui etait sur la grille « oldBeats » suit, temps par temps
    void applyGrid(const std::vector<double>& oldBeats,
            const std::vector<double>& newBeats,
            SectionData d,
            const std::vector<double>& forcedDowns);
    // apres un changement de grille : temps deplaces par f, puis recales sur la nouvelle grille
    void followGrid(const std::function<double(double)>& f,
            SectionData d,
            const std::vector<double>& forcedDowns,
            bool snapCuesToBeats);
    void slipImpl(double sec);
    void rebuildFromPins(Pins pins, SectionData d);

    QString m_group;
    std::vector<Snapshot> m_undo;
    std::vector<Snapshot> m_redo;
    qint64 m_lastJogMs = 0;
};

} // namespace mondj
