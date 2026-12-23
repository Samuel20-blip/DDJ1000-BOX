#pragma once

#include <QColor>
#include <QPixmap>
#include <QPointer>
#include <QString>
#include <QWidget>
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <vector>

#include "mondj/sectionstore.h"
#include "track/track_decl.h"

class ControlProxy;
class QButtonGroup;
class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QTreeWidget;
class QTimer;
class QPushButton;
class QPainter;
class QResizeEvent;
class QSlider;

namespace mondj {
class EditSession;
class SectionControl;
} // namespace mondj

// Un repere affiche dans l'editeur (liste, pistes et waveform).
struct MondjMarker {
    enum Kind { HotCue = 0, Loop = 1, Section = 2, Phrase = 3, Anchor = 4, Downbeat = 5 };
    int kind = HotCue;
    int idx = -1; // hot cue 0..7, section, ancre
    int sub = -1; // phrase dans la section
    double t = 0.0;
    double end = -1.0;
    QString tag;
    QString name;
    QString type;
    QColor color;
    bool active = false; // Active Loop (s'enclenche toute seule)
};

struct MondjSelection {
    int kind = -1;
    int idx = -1;
    int sub = -1;
    bool operator==(const MondjSelection& o) const {
        return kind == o.kind && idx == o.idx && sub == o.sub;
    }
    bool valid() const {
        return kind >= 0;
    }
};

// Zone de travail : vue d'ensemble, regle des mesures, pistes Sections et Cues & Loops,
// grande waveform zoomable avec la grille, bande Grid accuracy.
class MondjEditorView : public QWidget {
    Q_OBJECT
  public:
    enum class Snap { Off = 0, Beat = 1, Bar = 2, Phrase = 3 };

    MondjEditorView(const QString& group, QWidget* pParent);

    void setMarkers(const std::vector<MondjMarker>& markers);
    void setSelection(const MondjSelection& sel);
    void setSnap(Snap s) {
        m_snap = s;
    }
    Snap snap() const {
        return m_snap;
    }
    // pendant la lecture, la vue suit la tete (sauf juste apres un defilement a la main)
    void followPlayhead(bool playing);
    void setSpanBars(double bars);
    double spanBars() const;
    void centerOn(double sec);
    double snapTime(double sec, bool bypass = false) const;
    double accuracyMs() const {
        return m_accuracyMs;
    }
    // zone choisie en glissant depuis une ligne de la grille
    bool hasRange() const {
        return m_rangeA >= 0.0 && m_rangeB >= 0.0 && std::abs(m_rangeB - m_rangeA) > 0.05;
    }
    double rangeStart() const {
        return std::min(m_rangeA, m_rangeB);
    }
    double rangeEnd() const {
        return std::max(m_rangeA, m_rangeB);
    }
    void clearRange();
    // zoom par crans de molette (boutons - / +) : autour de la tete de lecture si elle est
    // visible, sinon autour du centre
    void zoomSteps(double steps);
    // court message affiche dans la waveform (2,5 s)
    void flash(const QString& text);
    // MonDJ : vue de la version restructuree (flip) au lieu de l'ordre du fichier
    void setRestructured(bool on);
    bool restructured() const {
        return m_restructured;
    }
    // vraie seulement si la vue restructuree est choisie ET que la chanson est flippee
    bool restructuredActive() const;

  signals:
    void selected(const MondjSelection& sel);
    void seekRequested(double sec);
    void zoomChanged();
    void rangeChanged();

  protected:
    void paintEvent(QPaintEvent*) override;
    void resizeEvent(QResizeEvent*) override {
        ++m_staticRev;
    }
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void mouseDoubleClickEvent(QMouseEvent* e) override;
    void wheelEvent(QWheelEvent* e) override;

  private:
    enum class Drag { None, Pan, Overview, Marker, SectionStart, Slip, Scrub, Range };
    struct Rects {
        QRect overview, ruler, sections, cues, wave, accuracy;
    };
    Rects rects() const;
    double secAtX(double x) const;
    double xAtSec(double sec) const;
    // MonDJ : temps du fichier <-> temps de la vue (identiques sauf en vue restructuree)
    double toView(double fileSec) const;
    double toFile(double viewSec) const;
    // fin d'un morceau continu [start, end[ du fichier (reste colle a son debut dans la vue)
    double xAtEnd(double start, double end) const;
    bool m_restructured = false;
    double playheadSec() const;
    double durationSec() const;
    void ensureView();
    void zoomAround(double steps, double viewSec);
    void computeAccuracy(const std::vector<double>& beats);
    MondjSelection hit(const QPoint& p, double* pTime) const;
    QString describe(double sec) const;
    // lignes de la grille qu'on peut saisir selon le Snap (temps, mesures ou phrases)
    std::vector<double> grabLines() const;
    double lineNear(const QPoint& p) const; // -1 si aucune
    QString rangeLength(double a, double b) const;
    void autoScrollTick();
    void paintStatic(QPainter& p);
    void paintDynamic(QPainter& p);

    QString m_group;
    mondj::EditSession* m_pSession;
    std::vector<MondjMarker> m_markers;
    MondjSelection m_sel;
    Snap m_snap = Snap::Bar;
    qint64 m_lastUserMoveMs = 0;
    double m_t0 = 0.0;   // debut de la fenetre visible (s)
    double m_span = 30.0; // largeur de la fenetre visible (s)
    bool m_viewInit = false;
    Drag m_drag = Drag::None;
    QPoint m_pressPos;
    double m_pressT0 = 0.0;
    double m_pressTime = 0.0;
    double m_dragTime = 0.0;
    bool m_moved = false;
    MondjSelection m_dragSel;
    std::vector<double> m_accuracy; // ecart moyen par mesure (ms, signe)
    double m_accuracyMs = 0.0;
    int m_accuracyKey = 0;
    QPixmap m_cache;
    std::array<double, 13> m_cacheKey{};
    int m_staticRev = 0;
    double m_rangeA = -1.0;
    double m_rangeB = -1.0;
    double m_hoverLine = -1.0;
    QPoint m_lastPos;
    QTimer* m_pAutoScroll = nullptr;
    QString m_flash;
    qint64 m_flashUntil = 0;
    std::unique_ptr<ControlProxy> m_pPrevPos;
    std::unique_ptr<ControlProxy> m_pPrevDuration;
};

// Fenetre de l'editeur de grille et de structure (bouton ✎ ÉDITER du deck).
class WMondjEditor : public QWidget {
    Q_OBJECT
  public:
    static void openFor(const QString& group, QWidget* pAnyWidget);
    // MonDJ : ouvre l'editeur sur une chanson de la bibliotheque, sans la charger sur un
    // deck (elle est chargee dans la pre-ecoute, qui sort dans le casque)
    static void openForLocation(const QString& location, QWidget* pAnyWidget);

  protected:
    void keyPressEvent(QKeyEvent* e) override;
    void closeEvent(QCloseEvent* e) override;
    bool eventFilter(QObject* pObj, QEvent* e) override;

  private slots:
    void refresh();
    void slotTrackChanged(const QString& group, TrackPointer pNew, TrackPointer pOld);

  private:
    WMondjEditor(const QString& group, QWidget* pParent);
    void build();
    void loadPreview();
    void connectTrack(const TrackPointer& pTrack);
    void select(const MondjSelection& sel);
    void updateInspector();
    void updateList();
    void nudge(double beatsOrMs, bool isMs);
    void moveSelectedTo(double sec);
    void addAtPlayhead(int what, const QString& label = QString());
    double playheadSec() const;
    void seek(double sec);
    void stepMarker(int dir);
    QString filterKind() const;

    QString m_group;
    mondj::EditSession* m_pSession;
    MondjEditorView* m_pView = nullptr;
    std::vector<MondjMarker> m_markers;
    MondjSelection m_sel;
    QString m_filter = QStringLiteral("all");
    // ce que le tick affiche, recalcule seulement quand les donnees changent
    std::vector<double> m_tickBeats;
    std::vector<double> m_tickDowns;
    mondj::SectionData m_tickData;
    double m_lastTickT = -1.0;
    bool m_tickDirty = true;
    int m_accuracyClass = -1;
    TrackPointer m_pTrack;
    bool m_updating = false;

    QLabel* m_pTitle = nullptr;
    QLabel* m_pArtist = nullptr;
    QLabel* m_pDeckTag = nullptr;
    QLabel* m_pSaved = nullptr;
    QButtonGroup* m_pSnapGroup = nullptr;
    // MonDJ : VIEW Original | Restructured
    QButtonGroup* m_pVueGroup = nullptr;
    QWidget* m_pVueBox = nullptr;
    int m_vueEtat = -1; // -1 inconnu, 0 pas de flip (grise), 1 flip
    // en vue restructuree, la grille et les limites des sections ne se modifient pas :
    // petit message et rien ne se passe
    bool bloqueEnRestructure();
    QDoubleSpinBox* m_pBpm = nullptr;
    QLabel* m_pZoomLabel = nullptr;
    QLabel* m_pPosition = nullptr;
    QLabel* m_pPositionInfo = nullptr;
    QLabel* m_pAccuracy = nullptr;
    QPushButton* m_pPlay = nullptr;
    QPushButton* m_pLoop = nullptr;
    QTreeWidget* m_pList = nullptr;
    QLabel* m_pCount = nullptr;
    QButtonGroup* m_pFilterGroup = nullptr;
    std::vector<QPushButton*> m_filterButtons;
    QWidget* m_pInspector = nullptr;
    QLabel* m_pSelTag = nullptr;
    QLabel* m_pSelName = nullptr;
    QLabel* m_pSelWhere = nullptr;
    QComboBox* m_pType = nullptr;
    QLineEdit* m_pName = nullptr;
    std::vector<QPushButton*> m_nudges;
    QPushButton* m_pSnapBeat = nullptr;
    QPushButton* m_pRestaurer = nullptr; // MonDJ : « Restore my sections »
    bool confirmerEcrasement(bool reanalyse);
    QPushButton* m_pGoTo = nullptr;
    QPushButton* m_pDelete = nullptr;
    QPushButton* m_pUndo = nullptr;
    QPushButton* m_pRedo = nullptr;
    std::vector<qint64> m_taps;
    QTimer* m_pTapTimer = nullptr;
    double m_pendingSeek = -1.0;
    QString m_previewLocation;

    std::unique_ptr<ControlProxy> m_pPrevPlay;
    std::unique_ptr<ControlProxy> m_pPrevPos;
    std::unique_ptr<ControlProxy> m_pPrevDuration;
    std::unique_ptr<ControlProxy> m_pPrevEject;
    std::unique_ptr<ControlProxy> m_pPrevLoop;
    std::unique_ptr<ControlProxy> m_pPrevLoopOn;
    // MonDJ : lecture de la version restructuree dans l'editeur (sauts programmes)
    std::unique_ptr<ControlProxy> m_pPrevJumpFrom;
    std::unique_ptr<ControlProxy> m_pPrevJumpTo;
    int m_prevArmedFrom = -1;
    void suivreRestructure(double t, bool playing);
};
