#pragma once

#include <QImage>
#include <vector>

#include "util/class.h"
#include "waveformrenderersignalbase.h"

class WaveformRendererRGB : public WaveformRendererSignalBase {
  public:
    explicit WaveformRendererRGB(
        WaveformWidgetRenderer* waveformWidget);
    virtual ~WaveformRendererRGB();

    virtual void onSetup(const QDomNode& node);
    virtual void draw(QPainter* painter, QPaintEvent* event);

    /// Tests : faux = l'ancien dessin, un trait par colonne.
    static inline bool s_mondjAsImage = true;

  private:
    // une valeur par colonne de l'ecran, gardees d'une image a l'autre (pas d'allocation)
    std::vector<int> m_mondjTop;
    std::vector<int> m_mondjBottom;
    std::vector<QRgb> m_mondjColor;
    QImage m_mondjImage;
    DISALLOW_COPY_AND_ASSIGN(WaveformRendererRGB);
};
