#include "waveform/renderers/waveformrendermondjsections.h"

#include <QLinearGradient>
#include <QPainter>
#include <algorithm>

#include "mondj/sectioncontrol.h"
#include "waveform/renderers/waveformwidgetrenderer.h"

namespace {

// couleur du deck quand la piste n'a pas (encore) de sections
QColor deckColor(const QString& group) {
    const bool b = group.contains(QLatin1Char('2')) || group.contains(QLatin1Char('4'));
    return b ? QColor(0x22, 0xc3, 0xb5) : QColor(0x8b, 0x6c, 0xf6);
}

void fillTinted(QPainter* painter, const QRectF& r, const QColor& col, bool horizontal) {
    // coeur plein au centre, bords plus sombres (look translucide de la maquette)
    QLinearGradient g = horizontal ? QLinearGradient(r.topLeft(), r.bottomLeft())
                                   : QLinearGradient(r.topLeft(), r.topRight());
    QColor edge = col.darker(220);
    g.setColorAt(0.0, edge);
    g.setColorAt(0.32, col);
    g.setColorAt(0.5, col.lighter(115));
    g.setColorAt(0.68, col);
    g.setColorAt(1.0, edge);
    painter->fillRect(r, g);
}

} // namespace

WaveformRenderMondjSections::WaveformRenderMondjSections(WaveformWidgetRenderer* pWaveformWidgetRenderer)
        : WaveformRendererAbstract(pWaveformWidgetRenderer) {
}

void WaveformRenderMondjSections::setup(const QDomNode& node, const SkinContext& context) {
    Q_UNUSED(node);
    Q_UNUSED(context);
}

void WaveformRenderMondjSections::draw(QPainter* painter, QPaintEvent* event) {
    Q_UNUSED(event);
    const WaveformWidgetRenderer* r = m_pWaveformRenderer;
    if (!r || r->getTrackSamples() <= 0) {
        return;
    }
    const bool horizontal = r->getOrientation() == Qt::Horizontal;
    const double len = r->getLength();
    const double breadth = r->getBreadth();
    const double first = r->getFirstDisplayedPosition();
    const double last = r->getLastDisplayedPosition();
    const double span = last - first;
    if (span <= 0.0 || len <= 0.0) {
        return;
    }
    painter->save();
    painter->setCompositionMode(QPainter::CompositionMode_Multiply);
    auto rectFor = [&](double x0, double x1) {
        return horizontal ? QRectF(x0, 0, x1 - x0, breadth) : QRectF(0, x0, breadth, x1 - x0);
    };
    mondj::SectionControl* c = mondj::SectionControl::forGroup(r->getGroup());
    const double dur = c ? c->data().durationSec : 0.0;
    if (!c || !c->data().valid || dur <= 0.0) {
        fillTinted(painter, rectFor(0, len), deckColor(r->getGroup()), horizontal);
        painter->restore();
        return;
    }
    // avant la premiere section / apres la derniere : couleur du deck
    double covered0 = len;
    double covered1 = 0.0;
    for (const auto& s : c->data().sections) {
        const double x0 = std::clamp((s.startSec / dur - first) / span * len, 0.0, len);
        const double x1 = std::clamp((s.endSec / dur - first) / span * len, 0.0, len);
        covered0 = std::min(covered0, (s.startSec / dur - first) / span * len);
        covered1 = std::max(covered1, (s.endSec / dur - first) / span * len);
        if (x1 > x0) {
            fillTinted(painter, rectFor(x0, x1), QColor(mondj::SectionData::colorFor(s.label)), horizontal);
        }
    }
    if (covered0 > 0.0) {
        fillTinted(painter, rectFor(0, std::min(len, covered0)), QColor(0x3b, 0x82, 0xf6), horizontal);
    }
    if (covered1 < len) {
        fillTinted(painter, rectFor(std::max(0.0, covered1), len), QColor(0x3b, 0x82, 0xf6), horizontal);
    }
    painter->restore();
}
