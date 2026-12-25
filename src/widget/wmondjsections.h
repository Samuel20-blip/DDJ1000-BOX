#pragma once

#include <QPoint>
#include <QString>
#include <QElapsedTimer>
#include <QPixmap>
#include <QTimer>
#include <QEnterEvent>

#include "widget/wwidget.h"

class ControlProxy;

namespace mondj {
class SectionControl;
}

// DDJ-1000BOX : widgets des sections (bande coloree + editeur, compteur de phrase,
// platine, pads de sections). Tous suivent le deck donne par <Channel>.
class WMondjBase : public WWidget {
    Q_OBJECT
  public:
    WMondjBase(QWidget* pParent, const QString& group, int refreshMs);

  protected:
    mondj::SectionControl* control() const;
    /// Appele par la minuterie : faux si rien de visible n'a change (inutile de redessiner).
    virtual bool changed() {
        return true;
    }
    /// Se redessine avec chaque image des waveforms, dans le meme envoi a l'ecran.
    void followWaveforms();
    /// Avec followWaveforms : faux quand rien ne bouge.
    virtual bool moving() {
        return true;
    }
    QString m_group;
    QTimer m_refresh;
};

// Bande des sections sous la vue d'ensemble : clic = saut, glisser = flip,
// clic droit = editeur de structure.
class WSectionStrip : public WMondjBase {
    Q_OBJECT
  public:
    WSectionStrip(QWidget* pParent, const QString& group);

  protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;

  private:
    int sectionAtX(int x) const;
    double secAtX(int x) const;
    double xForSec(double sec) const;
    void showEditor(const QPoint& pos);
    int m_pressSection = -1;
    QPoint m_pressPos;
    bool m_dragging = false;
    int m_dropTarget = -1;
};

// Bouton ✎ (en-tete des pads) : menu d'edition de la structure et de la grille
class WMondjEditButton : public WMondjBase {
    Q_OBJECT
  public:
    WMondjEditButton(QWidget* pParent, const QString& group);

  protected:
    bool changed() override {
        return false;
    }
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent* e) override;
    void enterEvent(QEnterEvent*) override;
    void leaveEvent(QEvent*) override;

  private:
    bool m_hover = false;
};

// Nom de la page de pads (HOT CUE, STEMS...) : un clic ouvre la liste. Ecrit [Skin],ddj_pads_<deck> ;
// le mapping suit et change aussi le mode de pads du DDJ.
class WMondjPadMenu : public WMondjBase {
    Q_OBJECT
  public:
    WMondjPadMenu(QWidget* pParent, const QString& group);

  protected:
    bool changed() override {
        return false; // suit ddj_pads_<deck>
    }
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent* e) override;
    void enterEvent(QEnterEvent*) override;
    void leaveEvent(QEvent*) override;

  private:
    int page() const;
    ControlProxy* m_pPage;
    bool m_hover = false;
};

// Bouton LIMIT (barre du haut, pres du CPU) : plafond et force du compresseur-limiteur
// du master ; orange quand le limiteur travaille.
class WMondjLimitButton : public WMondjBase {
    Q_OBJECT
  public:
    WMondjLimitButton(QWidget* pParent, const QString& group);

  protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent* e) override;

  private:
    ControlProxy* m_pEnabled;
    ControlProxy* m_pCeiling;
    ControlProxy* m_pAmount;
    ControlProxy* m_pActive;
    ControlProxy* m_pReduction;
};

// Bouton REC (barre du haut) : bouton, temps ecoule et vumetre de ce qui est enregistre.
// Gris = arrete ; clignote = attend la musique ; rouge = enregistre.
class WMondjRecButton : public WMondjBase {
    Q_OBJECT
  public:
    WMondjRecButton(QWidget* pParent, const QString& group);

  protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent* e) override;
    void enterEvent(QEnterEvent*) override;
    void leaveEvent(QEvent*) override;

  private:
    ControlProxy* m_pStatus;
    ControlProxy* m_pToggle;
    ControlProxy* m_pSeconds;
    ControlProxy* m_pVu;
    QElapsedTimer m_clock;
    bool m_hover = false;
};

// menu d'edition partage (bouton ✎ et clic droit sur la bande)
void mondjShowEditMenu(QWidget* pOwner, const QString& group, const QPoint& globalPos, double atSec);

// Compteur central « 5/16 Drop »
class WPhraseCounter : public WMondjBase {
    Q_OBJECT
  public:
    WPhraseCounter(QWidget* pParent, const QString& group);

  protected:
    void paintEvent(QPaintEvent*) override;
};

// Platine facon djay : anneau, BPM, phrase en cours, mesures restantes
class WMondjPlatter : public WMondjBase {
    Q_OBJECT
  public:
    WMondjPlatter(QWidget* pParent, const QString& group);

  protected:
    bool moving() override;
    void paintEvent(QPaintEvent*) override;

  private:
    struct CenterText {
        QString pitch;
        QString bpm;
        QString phrase;
        QString bars;
        bool started = false;
        QRgb phraseColor = 0;
        bool operator==(const CenterText&) const = default;
    };
    QPixmap m_plate;
    QPixmap m_center;
    QSize m_plateSize;
    CenterText m_centerText;
    ControlProxy* m_pBpm;
    ControlProxy* m_pRatio;
    ControlProxy* m_pPlay;
    ControlProxy* m_pScratch;
    double m_vitesse = 0.0;   // vitesse reelle mesuree (s/s), pour le scratch
    double m_affiche = -1e9;  // derniere position dessinee (lissage)
    // position lissee entre deux mises a jour du moteur (aiguille fluide)
    QElapsedTimer m_clock;
    double m_lastPos = -1.0;
    qint64 m_lastPosMs = 0;
};

// Pad de section (page SECTIONS) : nom de la section et triangle de couleur
// Pad de hot cue facon maquette : fond sombre, nom de la cue, petit triangle de couleur
class WMondjCuePad : public WMondjBase {
    Q_OBJECT
  public:
    WMondjCuePad(QWidget* pParent, const QString& group, int number);

  protected:
    bool changed() override;
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;

  private:
    struct Look {
        QString name;
        int status = -1;
        QRgb color = 0;
        bool operator==(const Look&) const = default;
    };
    Look look() const;
    Look m_drawn;
    int m_number; // 1..8
    ControlProxy* m_pStatus;
    ControlProxy* m_pColor;
    ControlProxy* m_pActivate;
    ControlProxy* m_pClear;
};

// Sous le BPM : variation de tempo (+1.2 %) et plage du fader (±16 %, SHIFT + MASTER TEMPO)
class WMondjTempoInfo : public WMondjBase {
    Q_OBJECT
  public:
    WMondjTempoInfo(QWidget* pParent, const QString& group);

  protected:
    void paintEvent(QPaintEvent*) override;

  private:
    ControlProxy* m_pRatio;
    ControlProxy* m_pRange;
};

// Fine bande translucide sous la grande waveform : les sections defilent avec elle
class WSectionScroll : public WMondjBase {
    Q_OBJECT
  public:
    WSectionScroll(QWidget* pParent, const QString& group);

  protected:
    void paintEvent(QPaintEvent*) override;
};

class WSectionPad : public WMondjBase {
    Q_OBJECT
  public:
    WSectionPad(QWidget* pParent, const QString& group, int index);

  protected:
    bool changed() override;
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent* e) override;

  private:
    struct Look {
        QString name;
        QRgb color = 0;
        bool current = false;
        bool operator==(const Look&) const = default;
    };
    Look look() const;
    Look m_drawn;
    int m_index;
};
