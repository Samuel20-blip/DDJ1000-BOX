#include "waveformrendererrgb.h"

#include <algorithm>
#include <cmath>

#include "mondj/sectioncontrol.h"

#include "waveformwidgetrenderer.h"
#include "waveform/waveform.h"
#include "util/math.h"
#include "util/painterscope.h"

WaveformRendererRGB::WaveformRendererRGB(
        WaveformWidgetRenderer* waveformWidgetRenderer)
        : WaveformRendererSignalBase(waveformWidgetRenderer) {
}

WaveformRendererRGB::~WaveformRendererRGB() {
}

void WaveformRendererRGB::onSetup(const QDomNode& /* node */) {
}

void WaveformRendererRGB::draw(
        QPainter* painter,
        QPaintEvent* /*event*/) {
    ConstWaveformPointer pWaveform = m_pWaveformRenderer->getWaveform();
    if (pWaveform.isNull()) {
        return;
    }

    const double audioVisualRatio = pWaveform->getAudioVisualRatio();
    if (audioVisualRatio <= 0) {
        return;
    }

    const qreal devicePixelRatio = m_pWaveformRenderer->getDevicePixelRatio();

    const int dataSize = pWaveform->getDataSize();
    if (dataSize <= 1) {
        return;
    }

    const WaveformData* data = pWaveform->data();
    if (data == nullptr) {
        return;
    }

    const double trackSamples = m_pWaveformRenderer->getTrackSamples();
    if (trackSamples <= 0) {
        return;
    }

    PainterScope PainterScope(painter);

    painter->setRenderHints(QPainter::Antialiasing, false);
    painter->setRenderHints(QPainter::SmoothPixmapTransform, false);
    painter->setWorldMatrixEnabled(false);
    painter->resetTransform();

    // Rotate if drawing vertical waveforms
    // and revert devicePixelRatio scaling in x direction.
    if (m_pWaveformRenderer->getOrientation() == Qt::Vertical) {
        painter->setTransform(QTransform(0, 1 / devicePixelRatio, 1, 0, 0, 0));
    } else {
        painter->setTransform(QTransform(1 / devicePixelRatio, 0, 0, 1, 0, 0));
    }

    const double firstVisualIndex =
            m_pWaveformRenderer->getFirstDisplayedPosition() * trackSamples /
            audioVisualRatio;
    const double lastVisualIndex =
            m_pWaveformRenderer->getLastDisplayedPosition() * trackSamples /
            audioVisualRatio;

    const double offset = firstVisualIndex;

    const qreal length = m_pWaveformRenderer->getLength() * devicePixelRatio;

    // Represents the # of waveform data points per horizontal pixel.
    const double gain = (lastVisualIndex - firstVisualIndex) / length;

    // Per-band gain from the EQ knobs.
    float allGain = 1.0f;
    float lowGain = 1.0f;
    float midGain = 1.0f;
    float highGain = 1.0f;
    getGains(&allGain, &lowGain, &midGain, &highGain);

    QColor color;

    QPen pen;
    pen.setCapStyle(Qt::FlatCap);
    pen.setWidthF(math_max(1.0, 1.0 / m_pWaveformRenderer->getVisualSamplePerPixel()));

    const int breadth = m_pWaveformRenderer->getBreadth();
    const float halfBreadth = static_cast<float>(breadth) / 2.0f;

    // A reference full scale pink noise has value 60 for each band
    // DDJ-1000BOX : forme d'onde plus epaisse (x1,6), ecretee au bord
    float heightFactor = 1.6f * allGain * halfBreadth / 255;

    // Draw reference line
    painter->setPen(m_pWaveformRenderer->getWaveformSignalColors()->getAxesColor());
    painter->drawLine(QLineF(0, halfBreadth, m_pWaveformRenderer->getLength(), halfBreadth));

    // DDJ-1000BOX : couleur de la section au lieu du melange RGB
    const mondj::SectionControl* pSections =
            mondj::SectionControl::forGroup(m_pWaveformRenderer->getGroup());
    const double sectionDur = pSections ? pSections->data().durationSec : 0.0;

    const bool mondjFlip = m_pWaveformRenderer->isMondjFlip();

    // DDJ-1000BOX (25 dec.) : meme image au pixel pres, mais les colonnes sont ecrites dans une image
    // dessinee en une fois, au lieu d'un trait de crayon par colonne (~2000 par image et par deck).
    const int columns = static_cast<int>(length);
    const int rows = static_cast<int>(std::ceil(breadth * devicePixelRatio));
    const bool asImage = s_mondjAsImage && m_pWaveformRenderer->getOrientation() == Qt::Horizontal &&
            m_alignment == Qt::AlignCenter && pen.widthF() == 1.0 && columns > 0 && rows > 0;
    if (asImage) {
        m_mondjTop.assign(columns, 0);
        m_mondjBottom.assign(columns, 0);
        m_mondjColor.assign(columns, 0);
    }

    for (int x = 0; x < static_cast<int>(length); ++x) {
        // Width of the x position in visual indices.
        const double xSampleWidth = gain * x;

        // Effective visual index of x
        double xVisualSampleIndex = xSampleWidth + offset;
        // DDJ-1000BOX : vue restructuree -> on va chercher le morceau du fichier qui joue ici
        if (mondjFlip) {
            xVisualSampleIndex = m_pWaveformRenderer->mondjFromDisplaySample(
                                         xVisualSampleIndex * audioVisualRatio) /
                    audioVisualRatio;
        }

        // Our current pixel (x) corresponds to a number of visual samples
        // (visualSamplerPerPixel) in our waveform object. We take the max of
        // all the data points on either side of xVisualSampleIndex within a
        // window of 'maxSamplingRange' visual samples to measure the maximum
        // data point contained by this pixel.
        double maxSamplingRange = gain / 2.0;

        // Since xVisualSampleIndex is in visual-samples (e.g. R,L,R,L) we want
        // to check +/- maxSamplingRange frames, not samples. To do this, divide
        // xVisualSampleIndex by 2. Since frames indices are integers, we round
        // to the nearest integer by adding 0.5 before casting to int.
        int visualFrameStart = int(xVisualSampleIndex / 2.0 - maxSamplingRange + 0.5);
        int visualFrameStop = int(xVisualSampleIndex / 2.0 + maxSamplingRange + 0.5);
        const int lastVisualFrame = dataSize / 2 - 1;

        // We now know that some subset of [visualFrameStart, visualFrameStop]
        // lies within the valid range of visual frames. Clamp
        // visualFrameStart/Stop to within [0, lastVisualFrame].
        visualFrameStart = math_clamp(visualFrameStart, 0, lastVisualFrame);
        visualFrameStop = math_clamp(visualFrameStop, 0, lastVisualFrame);

        int visualIndexStart = visualFrameStart * 2;
        int visualIndexStop  = visualFrameStop * 2;

        unsigned char maxLow  = 0;
        unsigned char maxMid  = 0;
        unsigned char maxHigh = 0;
        float maxAllLeft = 0.;
        float maxAllRight = 0.;

        for (int i = visualIndexStart;
             i >= 0 && i + 1 < dataSize && i + 1 <= visualIndexStop; i += 2) {
            const WaveformData& waveformDataLeft = data[i];
            const WaveformData& waveformDataRight = data[i + 1];

            maxLow = math_max3(maxLow,
                    waveformDataLeft.filtered.low,
                    waveformDataRight.filtered.low);
            maxMid = math_max3(maxMid,
                    waveformDataLeft.filtered.mid,
                    waveformDataRight.filtered.mid);
            maxHigh = math_max3(maxHigh,
                    waveformDataLeft.filtered.high,
                    waveformDataRight.filtered.high);
            float allLeft = waveformDataLeft.filtered.all;
            maxAllLeft = math_max(maxAllLeft, allLeft);
            float allRight = waveformDataRight.filtered.all;
            maxAllRight = math_max(maxAllRight, allRight);
        }

        float maxLowF = maxLow * lowGain;
        float maxMidF = maxMid * midGain;
        float maxHighF = maxHigh * highGain;

        float allUnscaled = maxLow + maxMid + maxHigh;
        float eqGain = 1.0f;
        if (allUnscaled > 0.0f) {
            eqGain = (maxLowF + maxMidF + maxHighF) / allUnscaled;
        }

        float red = maxLowF * m_rgbLowColor_r + maxMidF * m_rgbMidColor_r +
                maxHighF * m_rgbHighColor_r;
        float green = maxLowF * m_rgbLowColor_g + maxMidF * m_rgbMidColor_g +
                maxHighF * m_rgbHighColor_g;
        float blue = maxLowF * m_rgbLowColor_b + maxMidF * m_rgbMidColor_b +
                maxHighF * m_rgbHighColor_b;

        // Compute maximum (needed for value normalization)
        float max = math_max3(red, green, blue);

        // Prevent division by zero
        if (max > 0.0f) {
            // Set color
            color.setRgbF(red / max, green / max, blue / max);
            if (pSections && dataSize > 1) {
                float sr = 1.f, sg = 1.f, sb = 1.f;
                pSections->colorAt(xVisualSampleIndex / dataSize * sectionDur, &sr, &sg, &sb);
                const float k = 0.55f + 0.45f * std::min(1.f, math_max(maxAllLeft, maxAllRight) / 160.f);
                color.setRgbF(sr * k, sg * k, sb * k);
            }

            {
                const float lim = halfBreadth / std::max(1e-6f, heightFactor * eqGain);
                maxAllLeft = std::min(maxAllLeft, lim);
                maxAllRight = std::min(maxAllRight, lim);
            }

            if (!asImage) {
                pen.setColor(color);
                painter->setPen(pen);
            }
            switch (m_alignment) {
                case Qt::AlignBottom:
                case Qt::AlignRight:
                    painter->drawLine(x,
                            breadth,
                            x,
                            breadth -
                                    static_cast<int>(heightFactor * eqGain *
                                            math_max(maxAllLeft, maxAllRight)));
                    break;
                case Qt::AlignTop:
                case Qt::AlignLeft:
                    painter->drawLine(x,
                            0,
                            x,
                            static_cast<int>(heightFactor * eqGain *
                                    math_max(maxAllLeft, maxAllRight)));
                    break;
                default:
                    if (asImage) {
                        m_mondjTop[x] = qRound(static_cast<int>(halfBreadth - heightFactor * eqGain * maxAllLeft) *
                                devicePixelRatio);
                        m_mondjBottom[x] = qRound(static_cast<int>(halfBreadth + heightFactor * eqGain * maxAllRight) *
                                devicePixelRatio);
                        m_mondjColor[x] = color.rgb();
                        break;
                    }
                    painter->drawLine(x,
                            static_cast<int>(halfBreadth - heightFactor * eqGain * maxAllLeft),
                            x,
                            static_cast<int>(halfBreadth + heightFactor * eqGain * maxAllRight));
            }
        }
    }

    if (asImage) {
        if (m_mondjImage.width() != columns || m_mondjImage.height() != rows) {
            m_mondjImage = QImage(columns, rows, QImage::Format_ARGB32_Premultiplied);
        }
        const int* const pTop = m_mondjTop.data();
        const int* const pBottom = m_mondjBottom.data();
        const QRgb* const pColor = m_mondjColor.data();
        for (int y = 0; y < rows; ++y) {
            QRgb* const pLine = reinterpret_cast<QRgb*>(m_mondjImage.scanLine(y));
            for (int x = 0; x < columns; ++x) {
                pLine[x] = (y >= pTop[x]) & (y < pBottom[x]) ? pColor[x] : 0u;
            }
        }
        m_mondjImage.setDevicePixelRatio(devicePixelRatio);
        painter->resetTransform();
        painter->drawImage(QPointF(0, 0), m_mondjImage);
    }
}
