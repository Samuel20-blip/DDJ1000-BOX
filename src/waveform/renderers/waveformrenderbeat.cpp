#include "waveform/renderers/waveformrenderbeat.h"

#include <QPainter>

#include "track/track.h"
#include "util/painterscope.h"
#include "waveform/renderers/waveformwidgetrenderer.h"
#include "widget/wskincolor.h"

class QPaintEvent;

WaveformRenderBeat::WaveformRenderBeat(WaveformWidgetRenderer* waveformWidgetRenderer)
        : WaveformRendererAbstract(waveformWidgetRenderer) {
    m_beats.resize(128);
}

WaveformRenderBeat::~WaveformRenderBeat() {
}

void WaveformRenderBeat::setup(const QDomNode& node, const SkinContext& context) {
    m_beatColor = QColor(context.selectString(node, "BeatColor"));
    m_beatColor = WSkinColor::getCorrectColor(m_beatColor).toRgb();
}

void WaveformRenderBeat::draw(QPainter* painter, QPaintEvent* /*event*/) {
    TrackPointer pTrackInfo = m_pWaveformRenderer->getTrackInfo();

    if (!pTrackInfo) {
        return;
    }

    mixxx::BeatsPointer trackBeats = pTrackInfo->getBeats();
    if (!trackBeats) {
        return;
    }

    int alpha = m_pWaveformRenderer->getBeatGridAlpha();
    if (alpha == 0) {
        return;
    }
#ifdef MIXXX_USE_QOPENGL
    // Using alpha transparency with drawLines causes a graphical issue when
    // drawing with QPainter on the QOpenGLWindow: instead of individual lines
    // a large rectangle encompassing all beatlines is drawn.
    m_beatColor.setAlphaF(1.f);
    // DDJ-1000BOX : sans transparence possible ici, on assombrit la couleur a la place
    m_beatColor = QColor::fromRgbF(0.35f * static_cast<float>(alpha) / 100.f,
            0.35f * static_cast<float>(alpha) / 100.f,
            0.37f * static_cast<float>(alpha) / 100.f);
#else
    m_beatColor.setAlphaF(0.35 * alpha / 100.0); // DDJ-1000BOX : grille discrete
#endif

    const double trackSamples = m_pWaveformRenderer->getTrackSamples();
    if (trackSamples <= 0) {
        return;
    }

    const qreal devicePixelRatio = m_pWaveformRenderer->getDevicePixelRatio();

    const double firstDisplayedPosition =
            m_pWaveformRenderer->getFirstDisplayedPosition();
    const double lastDisplayedPosition =
            m_pWaveformRenderer->getLastDisplayedPosition();

    // qDebug() << "trackSamples" << trackSamples
    //          << "firstDisplayedPosition" << firstDisplayedPosition
    //          << "lastDisplayedPosition" << lastDisplayedPosition;

    const auto startPosition = mixxx::audio::FramePos::fromEngineSamplePos(
            firstDisplayedPosition * trackSamples);
    const auto endPosition = mixxx::audio::FramePos::fromEngineSamplePos(
            lastDisplayedPosition * trackSamples);
    // DDJ-1000BOX : vue restructuree -> les temps affiches viennent de partout dans le
    // fichier ; on parcourt toute la piste et on garde ceux qui tombent dans la fenetre
    const bool mondjFlip = m_pWaveformRenderer->isMondjFlip();
    const auto parcoursDebut = mondjFlip
            ? mixxx::audio::FramePos::fromEngineSamplePos(0.0)
            : startPosition;
    const auto parcoursFin = mondjFlip
            ? mixxx::audio::FramePos::fromEngineSamplePos(trackSamples)
            : endPosition;
    auto it = trackBeats->iteratorFrom(parcoursDebut);

    // if no beat do not waste time saving/restoring painter
    if (it == trackBeats->cend() || *it > parcoursFin) {
        return;
    }

    PainterScope PainterScope(painter);

    painter->setRenderHint(QPainter::Antialiasing);

    QPen beatPen(m_beatColor);
    beatPen.setWidthF(std::max(1.0, scaleFactor()));
    beatPen.setStyle(Qt::DotLine); // DDJ-1000BOX : pointilles
    painter->setPen(beatPen);

    const Qt::Orientation orientation = m_pWaveformRenderer->getOrientation();
    const float rendererWidth = m_pWaveformRenderer->getWidth();
    const float rendererHeight = m_pWaveformRenderer->getHeight();

    int beatCount = 0;

    for (; it != trackBeats->cend() && *it <= parcoursFin; ++it) {
        double beatPosition = it->toEngineSamplePos();
        double xBeatPoint =
                m_pWaveformRenderer->transformSamplePositionInRendererWorld(beatPosition);
        if (mondjFlip && (xBeatPoint < -1.0 || xBeatPoint > m_pWaveformRenderer->getLength() + 1.0)) {
            continue;
        }

        xBeatPoint = qRound(xBeatPoint * devicePixelRatio) / devicePixelRatio;

        // If we don't have enough space, double the size.
        if (beatCount >= m_beats.size()) {
            m_beats.resize(m_beats.size() * 2);
        }

        if (orientation == Qt::Horizontal) {
            m_beats[beatCount++].setLine(xBeatPoint, 0.0f, xBeatPoint, rendererHeight);
        } else {
            m_beats[beatCount++].setLine(0.0f, xBeatPoint, rendererWidth, xBeatPoint);
        }
    }

    // Make sure to use constData to prevent detaches!
    painter->drawLines(m_beats.constData(), beatCount);
}
