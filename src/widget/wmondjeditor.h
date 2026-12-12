#pragma once

#include <QColor>
#include <QPointer>
#include <QString>
#include <QWidget>
#include <memory>
#include <vector>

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
    void setCuesFollow(bool on) {
        m_cuesFollow = on;
    }
    void setSpanBars(double bars);
    double spanBars() const;
    void centerOn(double sec);
    double snapTime(double sec, bool bypass = false) const;
    double accuracyMs() const {
        return m_accuracyMs;
    }

  signals:
    void selected(const MondjSelection& sel);
    void seekRequested(double sec);
    void zoomChanged();

  protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void mouseDoubleClickEvent(QMouseEvent* e) override;
    void wheelEvent(QWheelEvent* e) override;

  private:
    enum class Drag { None, Pan, Overview, Marker, SectionStart, Slip, Scrub };
    struct Rects {
        QRect overview, ruler, sections, cues, wave, accuracy;
    };
    Rects rects() const;
    double secAtX(double x) const;
    double xAtSec(double sec) const;
    double playheadSec() const;
    double durationSec() const;
    void ensureView();
    void computeAccuracy(const std::vector<double>& beats);
    MondjSelection hit(const QPoint& p, double* pTime) const;
    QString describe(double sec) const;

    QString m_group;
    mondj::EditSession* m_pSession;
    std::vector<MondjMarker> m_markers;
    MondjSelection m_sel;
    Snap m_snap = Snap::Bar;
    bool m_cuesFollow = true;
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
    std::unique_ptr<ControlProxy> m_pPrevPos;
    std::unique_ptr<ControlProxy> m_pPrevDuration;
};

// Fenetre de l'editeur de grille et de structure (bouton ✎ ÉDITER du deck).
class WMondjEditor : public QWidget {
    Q_OBJECT
  public:
    static void openFor(const QString& group, QWidget* pAnyWidget);

  protected:
    void keyPressEvent(QKeyEvent* e) override;
    void closeEvent(QCloseEvent* e) override;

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
    void setMetronome(bool on);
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
    TrackPointer m_pTrack;
    bool m_updating = false;

    QLabel* m_pTitle = nullptr;
    QLabel* m_pArtist = nullptr;
    QLabel* m_pDeckTag = nullptr;
    QLabel* m_pSaved = nullptr;
    QButtonGroup* m_pSnapGroup = nullptr;
    QDoubleSpinBox* m_pBpm = nullptr;
    QCheckBox* m_pFollow = nullptr;
    QPushButton* m_pMetronome = nullptr;
    QSlider* m_pZoom = nullptr;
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
    std::vector<QPushButton*> m_swatches;
    std::vector<QPushButton*> m_nudges;
    QPushButton* m_pSnapBeat = nullptr;
    QPushButton* m_pGoTo = nullptr;
    QPushButton* m_pDelete = nullptr;
    QPushButton* m_pUndo = nullptr;
    QPushButton* m_pRedo = nullptr;
    QLabel* m_pHistory = nullptr;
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
};
