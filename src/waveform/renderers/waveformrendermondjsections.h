#pragma once

#include "waveform/renderers/waveformrendererabstract.h"

// DDJ-1000BOX : colore la forme d'onde selon la section (Intro bleu, Drop violet...).
// Le signal est dessine en blanc/gris par le rendu RGB ; ce rendu le multiplie par la
// couleur de la section (le fond noir reste noir), avec un coeur plus lumineux au centre.
class WaveformRenderMondjSections : public WaveformRendererAbstract {
  public:
    explicit WaveformRenderMondjSections(WaveformWidgetRenderer* pWaveformWidgetRenderer);

    void setup(const QDomNode& node, const SkinContext& context) override;
    void draw(QPainter* painter, QPaintEvent* event) override;
};
