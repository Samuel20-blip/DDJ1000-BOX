#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <vector>

#include "mondj/sectionstore.h"
#include "track/beats.h"
#include "track/track_decl.h"

namespace mondj {

class SectionControl;

// Toutes les corrections de l'editeur (grille de Mixxx, hot cues, sections, phrases),
// avec Undo / Redo. Une session par deck ; aussi utilisee par SHIFT + jog (Slip).
// Les temps sont en secondes depuis le debut de la piste.
class EditSession : public QObject {
    Q_OBJECT
  public:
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
    std::vector<double> beats() const;        // tous les temps de la grille de Mixxx
    std::vector<double> anchors() const;      // ancres posees a la main
    double bpm() const;
    int nearestBeat(const std::vector<double>& b, double sec) const;

    void slip(double sec, bool cuesFollow);   // deplace toute la grille (et les sections)
    void setBpm(double bpm);
    void scaleBpm(double factor);             // 2 ou 0,5
    void tapBpm(double bpm) {
        setBpm(bpm);
    }
    void setDownbeat(double sec, bool cuesFollow); // ce temps devient un « 1 »
    void addAnchor(double sec);
    void moveAnchor(int index, double sec);
    void removeAnchor(int index);

    // ---- hot cues et boucles (index de hot cue 0..7)
    int addHotCue(double sec, int index = -1); // -1 si les 8 sont pris (ou index occupe)
    int addLoop(double sec, double lengthSec);
    void moveCue(int hotcue, double sec);
    void setCueLabel(int hotcue, const QString& label);
    void setCueColor(int hotcue, quint32 rgb);
    void deleteCue(int hotcue);
    void setCueType(int hotcue, bool loop, double lengthSec);

    // ---- sections et phrases
    void moveSectionStart(int index, double sec);
    void setSectionType(int index, const QString& label);
    void addSection(double sec, const QString& label);
    void deleteSection(int index);
    void addPhrase(double sec);
    void movePhrase(int section, int phrase, double sec);
    void deletePhrase(int section, int phrase);

    // ---- historique
    bool canUndo() const {
        return !m_undo.empty();
    }
    bool canRedo() const {
        return !m_redo.empty();
    }
    QStringList history() const;              // du plus recent au plus ancien
    void undo();
    void redo();
    void resetToAnalysis();                   // grille d'origine + sections de l'analyse
    void reanalyze();                         // refait l'analyse de la structure

    // SHIFT + jog : petits Slips groupes en une seule etape d'historique
    void jogSlip(double sec, bool cuesFollow);

  signals:
    void changed();

  private:
    struct CueState {
        int type = 0;
        int hotcue = -1;
        double start = -1.0;
        double end = -1.0;
        QString label;
        quint32 color = 0;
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
    void applySections(SectionData d);
    // apres un changement de grille : temps deplaces par f, puis recales sur la nouvelle grille
    template<typename F>
    void followGrid(F f, bool cuesFollow, SectionData d, std::vector<double> forcedDowns = {});
    void slipImpl(double sec, bool cuesFollow);
    mixxx::BeatsPointer gridFromPositions(const std::vector<double>& secs) const;
    mixxx::BeatsPointer rebuildWithAnchors(const std::vector<double>& anchors,
            int movedIndex = -1,
            double movedFrom = 0.0,
            bool respace = false) const;

    QString m_group;
    std::vector<Snapshot> m_undo;
    std::vector<Snapshot> m_redo;
    qint64 m_lastJogMs = 0;
};

} // namespace mondj
