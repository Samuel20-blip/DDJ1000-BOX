#pragma once

#include <QPoint>
#include <QString>
#include <QTimer>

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
    void paintEvent(QPaintEvent*) override;

  private:
    ControlProxy* m_pBpm;
    ControlProxy* m_pRatio;
};

// Pad de section (page SECTIONS) : nom de la section et triangle de couleur
class WSectionPad : public WMondjBase {
    Q_OBJECT
  public:
    WSectionPad(QWidget* pParent, const QString& group, int index);

  protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent* e) override;

  private:
    int m_index;
};
