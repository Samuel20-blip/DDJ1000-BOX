#include "widget/wmondjeditor.h"

#include <QApplication>
#include <QButtonGroup>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QHash>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QSlider>
#include <QTimer>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>

#include "control/controlobject.h"
#include "control/controlproxy.h"
#include "effects/backends/builtin/metronomeeffect.h"
#include "effects/backends/effectsbackendmanager.h"
#include "effects/effectchain.h"
#include "effects/effectslot.h"
#include "effects/effectsmanager.h"
#include "mixer/playerinfo.h"
#include "mixer/playermanager.h"
#include "mondj/gridedit.h"
#include "mondj/sectioncontrol.h"
#include "mondj/services.h"
#include "moc_wmondjeditor.cpp"
#include "track/cue.h"
#include "track/track.h"
#include "util/color/rgbcolor.h"
#include "waveform/waveform.h"

namespace {

const QString kPreview = QStringLiteral("[PreviewDeck1]");
const QString kMetronomeUnit = QStringLiteral("[EffectRack1_EffectUnit5]");
const QStringList kSectionTypes = {QStringLiteral("Intro"),
        QStringLiteral("Groove"),
        QStringLiteral("Buildup"),
        QStringLiteral("Drop"),
        QStringLiteral("Break"),
        QStringLiteral("Outro")};
const QStringList kPalette = {QStringLiteral("#ff5c5c"),
        QStringLiteral("#ffb03d"),
        QStringLiteral("#e8a317"),
        QStringLiteral("#5ee07a"),
        QStringLiteral("#22c3b5"),
        QStringLiteral("#3b82f6"),
        QStringLiteral("#8b6cf6"),
        QStringLiteral("#ff6fcf"),
        QStringLiteral("#e9eaee")};

QString letter(int i) {
    return QString(QChar(static_cast<char16_t>(u'A' + std::clamp(i, 0, 25))));
}

QString fmtTime(double s) {
    if (s < 0.0) {
        s = 0.0;
    }
    const int m = static_cast<int>(s / 60.0);
    const double r = s - m * 60.0;
    return QStringLiteral("%1:%2").arg(m).arg(r, 6, 'f', 3, QChar('0'));
}

int nearestIn(const std::vector<double>& v, double t) {
    if (v.empty()) {
        return -1;
    }
    auto it = std::lower_bound(v.begin(), v.end(), t);
    if (it == v.end()) {
        return static_cast<int>(v.size()) - 1;
    }
    if (it == v.begin()) {
        return 0;
    }
    const auto prev = it - 1;
    return static_cast<int>((t - *prev <= *it - t) ? prev - v.begin() : it - v.begin());
}

// downbeats de l'analyse, sinon un temps sur quatre de la grille
std::vector<double> downbeatsOf(const mondj::SectionData& d, const std::vector<double>& beats) {
    if (d.valid && !d.downbeats.empty()) {
        return d.downbeats;
    }
    std::vector<double> out;
    for (size_t i = 0; i < beats.size(); i += 4) {
        out.push_back(beats[i]);
    }
    return out;
}

// « 33.2 » : mesure 33, 2e temps
QString barBeat(const std::vector<double>& beats, const std::vector<double>& downs, double t) {
    if (downs.empty()) {
        return QStringLiteral("—");
    }
    const auto it = std::upper_bound(downs.begin(), downs.end(), t + 0.005);
    const int bar = static_cast<int>(it - downs.begin()); // 1 = premiere mesure
    if (bar <= 0) {
        return QStringLiteral("0.%1").arg(1);
    }
    const double d0 = downs[static_cast<size_t>(bar - 1)];
    int beat = 1;
    for (double b : beats) {
        if (b > d0 + 0.005 && b <= t + 0.005) {
            ++beat;
        }
        if (b > t + 0.005) {
            break;
        }
    }
    return QStringLiteral("%1.%2").arg(bar).arg(std::min(beat, 9));
}

std::vector<MondjMarker> collectMarkers(mondj::EditSession* pSession) {
    std::vector<MondjMarker> out;
    TrackPointer t = pSession->track();
    const double sr = pSession->sampleRate();
    if (t && sr > 0.0) {
        for (const CuePointer& pCue : t->getCuePoints()) {
            if (!pCue) {
                continue;
            }
            const auto type = pCue->getType();
            const int h = pCue->getHotCue();
            if ((type != mixxx::CueType::HotCue && type != mixxx::CueType::Loop) || h < 0 || h > 25) {
                continue;
            }
            const auto pos = pCue->getStartAndEndPosition();
            if (!pos.startPosition.isValid()) {
                continue;
            }
            MondjMarker m;
            m.kind = type == mixxx::CueType::Loop ? MondjMarker::Loop : MondjMarker::HotCue;
            m.idx = h;
            m.t = pos.startPosition.value() / sr;
            m.end = pos.endPosition.isValid() ? pos.endPosition.value() / sr : -1.0;
            m.tag = letter(h);
            m.type = m.kind == MondjMarker::Loop ? QStringLiteral("Loop") : QStringLiteral("Hot Cue");
            m.name = pCue->getLabel().isEmpty() ? m.type + QStringLiteral(" ") + m.tag : pCue->getLabel();
            m.color = mixxx::RgbColor::toQColor(pCue->getColor());
            out.push_back(m);
        }
    }
    mondj::SectionControl* c = pSession->sections();
    if (c && c->data().valid) {
        const auto& d = c->data();
        for (size_t i = 0; i < d.sections.size(); ++i) {
            const auto& s = d.sections[i];
            MondjMarker m;
            m.kind = MondjMarker::Section;
            m.idx = static_cast<int>(i);
            m.t = s.startSec;
            m.end = s.endSec;
            m.tag = QStringLiteral("S");
            m.type = QStringLiteral("Section");
            m.name = QString::fromStdString(s.label) + QStringLiteral(" · %1 bars").arg(s.bars);
            m.color = QColor(mondj::SectionData::colorFor(s.label));
            out.push_back(m);
            for (size_t p = 0; p < s.phrases.size(); ++p) {
                MondjMarker ph;
                ph.kind = MondjMarker::Phrase;
                ph.idx = static_cast<int>(i);
                ph.sub = static_cast<int>(p);
                ph.t = s.phrases[p];
                ph.tag = QStringLiteral("P");
                ph.type = QStringLiteral("Phrase");
                ph.name = QString::fromStdString(s.label) + QStringLiteral(" · phrase %1").arg(p + 2);
                ph.color = QColor(QStringLiteral("#6b6e77"));
                out.push_back(ph);
            }
        }
        if (!d.downbeats.empty()) {
            MondjMarker m;
            m.kind = MondjMarker::Downbeat;
            m.idx = 0;
            m.t = d.downbeats.front();
            m.tag = QStringLiteral("1");
            m.type = QStringLiteral("Downbeat");
            m.name = QStringLiteral("Downbeat");
            m.color = QColor(QStringLiteral("#e9eaee"));
            out.push_back(m);
        }
        for (size_t i = 0; i < d.anchors.size(); ++i) {
            MondjMarker m;
            m.kind = MondjMarker::Anchor;
            m.idx = static_cast<int>(i);
            m.t = d.anchors[i];
            m.tag = QStringLiteral("◆");
            m.type = QStringLiteral("Anchor");
            m.name = QStringLiteral("Anchor %1").arg(i + 1);
            m.color = QColor(QStringLiteral("#ff5c5c"));
            out.push_back(m);
        }
    }
    std::stable_sort(out.begin(), out.end(), [](const MondjMarker& a, const MondjMarker& b) {
        return a.t < b.t - 1e-6;
    });
    return out;
}

const MondjMarker* findMarker(const std::vector<MondjMarker>& v, const MondjSelection& s) {
    for (const auto& m : v) {
        const bool cueKind = m.kind == MondjMarker::HotCue || m.kind == MondjMarker::Loop;
        const bool selCue = s.kind == MondjMarker::HotCue || s.kind == MondjMarker::Loop;
        if ((m.kind == s.kind || (cueKind && selCue)) && m.idx == s.idx && m.sub == s.sub) {
            return &m;
        }
    }
    return nullptr;
}

QColor withAlpha(QColor c, int a) {
    c.setAlpha(a);
    return c;
}

} // namespace

// ================================================================== vue
MondjEditorView::MondjEditorView(const QString& group, QWidget* pParent)
        : QWidget(pParent),
          m_group(group),
          m_pSession(mondj::EditSession::forGroup(group)),
          m_pPrevPos(std::make_unique<ControlProxy>(kPreview, QStringLiteral("playposition"), this)),
          m_pPrevDuration(std::make_unique<ControlProxy>(kPreview, QStringLiteral("duration"), this)) {
    setMouseTracking(true);
    setMinimumHeight(360);
    setFocusPolicy(Qt::NoFocus);
}

void MondjEditorView::setMarkers(const std::vector<MondjMarker>& markers) {
    m_markers = markers;
    update();
}

void MondjEditorView::setSelection(const MondjSelection& sel) {
    m_sel = sel;
    update();
}

double MondjEditorView::durationSec() const {
    return m_pSession->durationSec();
}

double MondjEditorView::playheadSec() const {
    const double dur = durationSec();
    const double pd = m_pPrevDuration->get();
    if (pd > 0.0 && std::abs(pd - dur) < 1.0) {
        return m_pPrevPos->get() * pd;
    }
    mondj::SectionControl* c = m_pSession->sections();
    return c ? c->positionSec() : 0.0;
}

MondjEditorView::Rects MondjEditorView::rects() const {
    Rects r;
    const int w = width();
    int y = 0;
    r.overview = QRect(0, y, w, 46);
    y += 46;
    r.ruler = QRect(0, y, w, 24);
    y += 24;
    r.sections = QRect(0, y, w, 36);
    y += 36;
    r.cues = QRect(0, y, w, 28);
    y += 28;
    const int accH = 20;
    r.wave = QRect(0, y, w, std::max(60, height() - y - accH));
    r.accuracy = QRect(0, r.wave.bottom() + 1, w, accH);
    return r;
}

double MondjEditorView::secAtX(double x) const {
    return m_t0 + x / std::max(1, width()) * m_span;
}

double MondjEditorView::xAtSec(double sec) const {
    return (sec - m_t0) / m_span * width();
}

void MondjEditorView::ensureView() {
    const double dur = durationSec();
    if (dur <= 0.0) {
        return;
    }
    if (!m_viewInit) {
        const double bpm = m_pSession->bpm() > 0.0 ? m_pSession->bpm() : 120.0;
        m_span = std::min(dur, 16.0 * 4.0 * 60.0 / bpm);
        m_t0 = std::clamp(playheadSec() - m_span * 0.3, 0.0, std::max(0.0, dur - m_span));
        m_viewInit = true;
        emit zoomChanged();
    }
    m_span = std::clamp(m_span, 0.5, std::max(1.0, dur));
    m_t0 = std::clamp(m_t0, -m_span * 0.2, std::max(0.0, dur - m_span * 0.8));
}

void MondjEditorView::setSpanBars(double bars) {
    const double bpm = m_pSession->bpm() > 0.0 ? m_pSession->bpm() : 120.0;
    const double center = m_t0 + m_span / 2.0;
    m_span = bars * 4.0 * 60.0 / bpm;
    m_t0 = center - m_span / 2.0;
    ensureView();
    update();
}

double MondjEditorView::spanBars() const {
    const double bpm = m_pSession->bpm() > 0.0 ? m_pSession->bpm() : 120.0;
    return m_span / (4.0 * 60.0 / bpm);
}

void MondjEditorView::centerOn(double sec) {
    m_t0 = sec - m_span / 2.0;
    ensureView();
    update();
}

double MondjEditorView::snapTime(double sec, bool bypass) const {
    if (bypass || m_snap == Snap::Off) {
        return sec;
    }
    const std::vector<double> beats = m_pSession->beats();
    mondj::SectionControl* c = m_pSession->sections();
    const mondj::SectionData d = c ? c->data() : mondj::SectionData();
    if (m_snap == Snap::Beat) {
        const int k = nearestIn(beats, sec);
        return k >= 0 ? beats[static_cast<size_t>(k)] : sec;
    }
    const std::vector<double> downs = downbeatsOf(d, beats);
    if (m_snap == Snap::Bar) {
        const int k = nearestIn(downs, sec);
        return k >= 0 ? downs[static_cast<size_t>(k)] : sec;
    }
    // Phrase : debuts de section, phrases, et toutes les 8 mesures
    std::vector<double> cand;
    for (size_t i = 0; i < downs.size(); i += 8) {
        cand.push_back(downs[i]);
    }
    for (const auto& s : d.sections) {
        cand.push_back(s.startSec);
        cand.insert(cand.end(), s.phrases.begin(), s.phrases.end());
    }
    std::sort(cand.begin(), cand.end());
    const int k = nearestIn(cand, sec);
    return k >= 0 ? cand[static_cast<size_t>(k)] : sec;
}

QString MondjEditorView::describe(double sec) const {
    const std::vector<double> beats = m_pSession->beats();
    mondj::SectionControl* c = m_pSession->sections();
    const mondj::SectionData d = c ? c->data() : mondj::SectionData();
    static const char* kSnapNames[] = {"Off", "Beat", "Bar", "Phrase"};
    return QStringLiteral("bar %1 · %2 · snap : %3")
            .arg(barBeat(beats, downbeatsOf(d, beats), sec), fmtTime(sec),
                    QString::fromLatin1(kSnapNames[static_cast<int>(m_snap)]));
}

// justesse : ecart entre chaque temps de la grille et l'attaque de grosse caisse la plus
// proche (bande des basses de la waveform), moyenne par mesure
void MondjEditorView::computeAccuracy(const std::vector<double>& beats) {
    TrackPointer t = m_pSession->track();
    if (!t) {
        return;
    }
    const ConstWaveformPointer pWave = t->getWaveform();
    const double dur = durationSec();
    if (!pWave || pWave->getDataSize() < 16 || dur <= 0.0 || beats.size() < 8) {
        return;
    }
    const int key = static_cast<int>(beats.size()) * 31 +
            static_cast<int>(beats.front() * 10000.0) + static_cast<int>(beats.back() * 100.0) +
            pWave->getCompletion() * 7 + pWave->getDataSize();
    if (key == m_accuracyKey) {
        return;
    }
    m_accuracyKey = key;
    const int n = pWave->getDataSize();
    const double perSec = n / dur;
    auto lowAt = [&](int i) {
        i = std::clamp(i, 0, n - 2);
        i -= i % 2;
        return static_cast<int>(pWave->getLow(i)) + static_cast<int>(pWave->getLow(i + 1));
    };
    std::vector<double> offsets(beats.size(), 0.0);
    std::vector<bool> strong(beats.size(), false);
    for (size_t b = 0; b < beats.size(); ++b) {
        const int c0 = static_cast<int>((beats[b] - 0.07) * perSec);
        const int c1 = static_cast<int>((beats[b] + 0.07) * perSec);
        int best = -1;
        int bestRise = 0;
        for (int i = std::max(2, c0); i <= std::min(n - 3, c1); i += 2) {
            const int rise = lowAt(i) - lowAt(i - 2);
            if (rise > bestRise) {
                bestRise = rise;
                best = i;
            }
        }
        if (best >= 0 && bestRise > 40) {
            offsets[b] = best / perSec - beats[b];
            strong[b] = true;
        }
    }
    m_accuracy.clear();
    double sum = 0.0;
    int cnt = 0;
    for (size_t b = 0; b + 3 < beats.size(); b += 4) {
        double s = 0.0;
        int k = 0;
        for (size_t j = b; j < b + 4; ++j) {
            if (strong[j]) {
                s += offsets[j];
                ++k;
            }
        }
        const double ms = k > 0 ? s / k * 1000.0 : std::nan("");
        m_accuracy.push_back(ms);
        if (k > 0) {
            sum += std::abs(ms);
            ++cnt;
        }
    }
    m_accuracyMs = cnt > 0 ? sum / cnt : 0.0;
}

void MondjEditorView::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.fillRect(rect(), QColor("#0b0b0e"));
    ensureView();
    const Rects r = rects();
    const double dur = durationSec();
    TrackPointer t = m_pSession->track();
    if (!t || dur <= 0.0) {
        p.setPen(QColor("#8b8e97"));
        p.drawText(rect(), Qt::AlignCenter, tr("Aucune piste dans ce deck"));
        return;
    }
    const std::vector<double> beats = m_pSession->beats();
    mondj::SectionControl* c = m_pSession->sections();
    const mondj::SectionData d = c ? c->data() : mondj::SectionData();
    const std::vector<double> downs = downbeatsOf(d, beats);
    computeAccuracy(beats);
    const double head = playheadSec();
    QFont f = font();

    auto colorAt = [&](double sec) {
        float rr = 0.55f, gg = 0.43f, bb = 0.96f;
        if (c) {
            c->colorAt(sec, &rr, &gg, &bb);
        }
        return QColor::fromRgbF(rr, gg, bb);
    };

    // ---- vue d'ensemble
    {
        const QRect o = r.overview.adjusted(12, 6, -12, -6);
        p.fillRect(r.overview, QColor("#141417"));
        const ConstWaveformPointer pSum = t->getWaveformSummary();
        const int mid = o.center().y();
        if (pSum && pSum->getDataSize() > 4) {
            const int n = pSum->getDataSize();
            for (int x = 0; x < o.width(); ++x) {
                int i0 = static_cast<int>(static_cast<double>(x) / o.width() * n);
                int i1 = static_cast<int>(static_cast<double>(x + 1) / o.width() * n);
                i0 -= i0 % 2;
                i1 = std::max(i1, i0 + 2);
                int v = 0;
                for (int i = i0; i + 1 < std::min(n, i1 + 1); i += 2) {
                    v = std::max(v, static_cast<int>(pSum->getAll(i)) + static_cast<int>(pSum->getAll(i + 1)));
                }
                const int h = std::max(1, v * (o.height() / 2) / 510);
                const double sec = (x + 0.5) / o.width() * dur;
                p.fillRect(QRect(o.left() + x, mid - h, 1, 2 * h),
                        withAlpha(colorAt(sec), sec < head ? 120 : 230));
            }
        }
        const double x0 = o.left() + m_t0 / dur * o.width();
        const double x1 = o.left() + (m_t0 + m_span) / dur * o.width();
        p.setPen(QPen(QColor("#e9eaee"), 2));
        p.setBrush(QColor(255, 255, 255, 22));
        p.drawRoundedRect(QRectF(x0, o.top() - 3, std::max(4.0, x1 - x0), o.height() + 6), 4, 4);
        p.fillRect(QRectF(o.left() + head / dur * o.width() - 1, o.top() - 3, 2, o.height() + 6), Qt::white);
    }

    // ---- regle des mesures
    {
        p.fillRect(r.ruler, QColor("#101013"));
        f.setPixelSize(11);
        p.setFont(f);
        std::vector<double> phraseStarts;
        for (const auto& s : d.sections) {
            phraseStarts.push_back(s.startSec);
            phraseStarts.insert(phraseStarts.end(), s.phrases.begin(), s.phrases.end());
        }
        const double pxPerBar = width() / std::max(0.25, spanBars());
        const int every = pxPerBar >= 34 ? 1 : (pxPerBar >= 14 ? 4 : (pxPerBar >= 5 ? 8 : 32));
        for (size_t i = 0; i < downs.size(); ++i) {
            const double x = xAtSec(downs[i]);
            if (x < -60 || x > width() + 2) {
                continue;
            }
            bool phrase = false;
            for (double ps : phraseStarts) {
                if (std::abs(ps - downs[i]) < 0.02) {
                    phrase = true;
                    break;
                }
            }
            if (!phrase && static_cast<int>(i) % every != 0) {
                continue;
            }
            p.fillRect(QRectF(x, r.ruler.top(), 1, r.ruler.height()),
                    phrase ? QColor("#e9eaee") : QColor("#3a3b42"));
            f.setBold(phrase);
            p.setFont(f);
            p.setPen(phrase ? QColor("#e9eaee") : QColor("#8b8e97"));
            p.drawText(QPointF(x + 4, r.ruler.top() + 16),
                    phrase ? QStringLiteral("%1  ·  PHRASE").arg(i + 1) : QString::number(i + 1));
        }
        f.setBold(false);
    }

    auto laneTitle = [&](const QRect& lane, const QString& text) {
        QFont lf = font();
        lf.setPixelSize(9);
        lf.setBold(true);
        lf.setLetterSpacing(QFont::AbsoluteSpacing, 0.8);
        p.setFont(lf);
        p.setPen(QColor("#6b6e77"));
        p.drawText(QPointF(6, lane.top() + 10), text);
    };

    // ---- piste des sections
    {
        p.fillRect(r.sections, QColor("#101013"));
        laneTitle(r.sections, QStringLiteral("SECTIONS"));
        f.setPixelSize(12);
        f.setBold(true);
        p.setFont(f);
        p.setRenderHint(QPainter::Antialiasing, true);
        for (size_t i = 0; i < d.sections.size(); ++i) {
            const auto& s = d.sections[i];
            double start = s.startSec;
            if (m_drag == Drag::SectionStart && m_dragSel.idx == static_cast<int>(i)) {
                start = m_dragTime;
            }
            double end = s.endSec;
            if (m_drag == Drag::SectionStart && m_dragSel.idx == static_cast<int>(i) + 1) {
                end = m_dragTime;
            }
            const double x0 = std::max(-4.0, xAtSec(start));
            const double x1 = std::min(width() + 4.0, xAtSec(end));
            if (x1 < 0 || x0 > width()) {
                continue;
            }
            const QColor col(mondj::SectionData::colorFor(s.label));
            const bool sel = m_sel.kind == MondjMarker::Section && m_sel.idx == static_cast<int>(i);
            const QRectF box(x0 + 2, r.sections.top() + 12, std::max(2.0, x1 - x0 - 4), r.sections.height() - 15);
            p.setPen(QPen(sel ? QColor(Qt::white) : col, sel ? 2.0 : 1.0));
            p.setBrush(withAlpha(col, 0x66));
            p.drawRoundedRect(box, 4, 4);
            p.setPen(Qt::white);
            const QRectF vis = box.intersected(QRectF(0, 0, width(), height()));
            p.save();
            p.setClipRect(vis);
            p.drawText(vis.adjusted(8, 0, -4, 0), Qt::AlignVCenter | Qt::AlignLeft,
                    QString::fromStdString(s.label) + QStringLiteral(" · %1 bars").arg(s.bars));
            p.restore();
            for (size_t k = 0; k < s.phrases.size(); ++k) {
                double ph = s.phrases[k];
                if (m_drag == Drag::Marker && m_dragSel.kind == MondjMarker::Phrase &&
                        m_dragSel.idx == static_cast<int>(i) && m_dragSel.sub == static_cast<int>(k)) {
                    ph = m_dragTime;
                }
                const double x = xAtSec(ph);
                const bool psel = m_sel.kind == MondjMarker::Phrase && m_sel.idx == static_cast<int>(i) &&
                        m_sel.sub == static_cast<int>(k);
                p.fillRect(QRectF(x - (psel ? 1.5 : 0.5), box.top(), psel ? 3 : 1, box.height()),
                        psel ? QColor(Qt::white) : QColor(255, 255, 255, 140));
            }
            if (sel || (m_sel.kind == MondjMarker::Section && m_sel.idx == static_cast<int>(i) + 1)) {
                // poignee du debut de la section choisie
                const double hx = sel ? xAtSec(start) : xAtSec(end);
                p.setPen(Qt::NoPen);
                p.setBrush(Qt::white);
                p.drawRoundedRect(QRectF(hx - 3, r.sections.top() + 9, 6, r.sections.height() - 9), 3, 3);
            }
        }
        p.setRenderHint(QPainter::Antialiasing, false);
    }

    // ---- piste des cues et loops
    {
        p.fillRect(r.cues, QColor("#101013"));
        laneTitle(r.cues, QStringLiteral("CUES & LOOPS"));
        f.setPixelSize(11);
        f.setBold(true);
        p.setFont(f);
        for (const auto& m : m_markers) {
            if (m.kind != MondjMarker::HotCue && m.kind != MondjMarker::Loop) {
                continue;
            }
            double tt = m.t;
            const bool dragging = m_drag == Drag::Marker && findMarker(m_markers, m_dragSel) == &m;
            if (dragging) {
                tt = m_dragTime;
            }
            const double x = xAtSec(tt);
            if (m.kind == MondjMarker::Loop && m.end > m.t) {
                const double xe = xAtSec(tt + (m.end - m.t));
                p.fillRect(QRectF(x, r.cues.top() + 15, std::max(2.0, xe - x), 10), QColor(51, 209, 74, 70));
                p.setPen(QColor("#33d14a"));
                p.drawRect(QRectF(x, r.cues.top() + 15, std::max(2.0, xe - x), 10));
            }
            if (x < -30 || x > width() + 2) {
                continue;
            }
            const QRectF flag(x, r.cues.top() + 11, 20, 16);
            p.fillRect(flag, m.color);
            const bool sel = findMarker(m_markers, m_sel) == &m;
            if (sel) {
                p.setPen(QPen(Qt::white, 2));
                p.drawRect(flag.adjusted(-1, -1, 1, 1));
            }
            p.setPen(QColor("#0b0b0e"));
            p.drawText(flag, Qt::AlignCenter, m.tag);
        }
    }

    // ---- grande waveform
    {
        const QRect w = r.wave;
        p.fillRect(w, QColor("#0b0b0e"));
        const ConstWaveformPointer pWave = t->getWaveform();
        const int mid = w.center().y();
        const int half = w.height() / 2 - 4;
        if (pWave && pWave->getDataSize() > 4) {
            const int n = pWave->getDataSize();
            const double perSec = n / dur;
            for (int x = 0; x < w.width(); ++x) {
                const double s0 = secAtX(x);
                const double s1 = secAtX(x + 1);
                if (s1 < 0.0 || s0 > dur) {
                    continue;
                }
                int i0 = static_cast<int>(s0 * perSec);
                int i1 = static_cast<int>(s1 * perSec);
                i0 = std::clamp(i0 - i0 % 2, 0, n - 2);
                i1 = std::clamp(std::max(i1, i0 + 2), 0, n);
                int v = 0;
                int lo = 0;
                for (int i = i0; i + 1 < i1 + 1 && i + 1 < n; i += 2) {
                    v = std::max(v, static_cast<int>(pWave->getAll(i)) + static_cast<int>(pWave->getAll(i + 1)));
                    lo = std::max(lo, static_cast<int>(pWave->getLow(i)) + static_cast<int>(pWave->getLow(i + 1)));
                }
                const int h = std::min(half, v * half / 420);
                const int hl = std::min(half, lo * half / 420);
                const QColor col = colorAt((s0 + s1) / 2.0);
                p.fillRect(QRect(w.left() + x, mid - h, 1, 2 * h), withAlpha(col, 150));
                p.fillRect(QRect(w.left() + x, mid - hl, 1, 2 * hl), withAlpha(col.lighter(130), 255));
            }
        }
        // grille : temps pales, mesures marquees, debuts de phrase epais
        std::vector<double> phraseStarts;
        for (const auto& s : d.sections) {
            phraseStarts.push_back(s.startSec);
            phraseStarts.insert(phraseStarts.end(), s.phrases.begin(), s.phrases.end());
        }
        const double pxPerBeat = width() / std::max(0.25, spanBars() * 4.0);
        for (double b : beats) {
            const double x = xAtSec(b);
            if (x < -2 || x > width() + 2) {
                continue;
            }
            const int k = nearestIn(downs, b);
            const bool bar = k >= 0 && std::abs(downs[static_cast<size_t>(k)] - b) < 0.01;
            bool phrase = false;
            if (bar) {
                for (double ps : phraseStarts) {
                    if (std::abs(ps - b) < 0.02) {
                        phrase = true;
                        break;
                    }
                }
            }
            if (!bar && pxPerBeat < 6) {
                continue;
            }
            p.fillRect(QRectF(x - (phrase ? 1 : 0), w.top(), phrase ? 2 : 1, w.height()),
                    phrase ? QColor(255, 255, 255, 190) : (bar ? QColor(255, 255, 255, 95) : QColor(255, 255, 255, 32)));
        }
        // reperes
        f.setPixelSize(11);
        f.setBold(true);
        p.setFont(f);
        for (const auto& m : m_markers) {
            double tt = m.t;
            const bool dragging = (m_drag == Drag::Marker || m_drag == Drag::SectionStart) &&
                    findMarker(m_markers, m_dragSel) == &m;
            if (dragging) {
                tt = m_dragTime;
            }
            const double x = xAtSec(tt);
            if (x < -10 || x > width() + 10) {
                continue;
            }
            const bool sel = findMarker(m_markers, m_sel) == &m;
            if (m.kind == MondjMarker::HotCue || m.kind == MondjMarker::Loop) {
                p.fillRect(QRectF(x, w.top(), sel ? 2 : 1.5, w.height()), withAlpha(m.color, sel ? 255 : 170));
            } else if (m.kind == MondjMarker::Anchor) {
                p.fillRect(QRectF(x - 1, w.top(), 2, w.height()), withAlpha(m.color, 200));
                QPainterPath tri;
                tri.moveTo(x - 7, w.top());
                tri.lineTo(x + 7, w.top());
                tri.lineTo(x, w.top() + 10);
                tri.closeSubpath();
                p.setRenderHint(QPainter::Antialiasing, true);
                p.fillPath(tri, sel ? QColor(Qt::white) : m.color);
                p.setRenderHint(QPainter::Antialiasing, false);
            } else if (m.kind == MondjMarker::Downbeat) {
                p.fillRect(QRectF(x - 1, w.top(), 2, w.height()), QColor(232, 163, 23, sel ? 255 : 200));
                const QRectF flag(x, w.top(), 18, 16);
                p.fillRect(flag, QColor("#e8a317"));
                p.setPen(QColor("#0b0b0e"));
                p.drawText(flag, Qt::AlignCenter, QStringLiteral("1"));
            } else if (sel) {
                p.fillRect(QRectF(x - 1, w.top(), 2, w.height()), withAlpha(m.color.lighter(150), 230));
            }
        }
        // repere en train d'etre deplace (ou Slip) : bulle
        if ((m_drag == Drag::Marker || m_drag == Drag::SectionStart) && m_moved) {
            const MondjMarker* pm = findMarker(m_markers, m_dragSel);
            const double x = xAtSec(m_dragTime);
            p.fillRect(QRectF(x - 1, w.top(), 2, w.height()), QColor("#e8a317"));
            const QString l1 = pm ? pm->name : QString();
            const QString l2 = describe(m_dragTime);
            QFont bf = font();
            bf.setPixelSize(12);
            p.setFont(bf);
            const QFontMetrics fm(bf);
            const int bw = std::max(fm.horizontalAdvance(l1), fm.horizontalAdvance(l2)) + 20;
            QRectF bubble(x + 10, w.top() + 14, bw, 42);
            if (bubble.right() > width() - 4) {
                bubble.moveRight(x - 10);
            }
            p.setRenderHint(QPainter::Antialiasing, true);
            p.setPen(QColor("#3a3b42"));
            p.setBrush(QColor("#1d1e23"));
            p.drawRoundedRect(bubble, 6, 6);
            p.setRenderHint(QPainter::Antialiasing, false);
            p.setPen(QColor("#e8a317"));
            p.drawText(bubble.adjusted(10, 5, -6, -22), Qt::AlignLeft | Qt::AlignVCenter, l1);
            p.setPen(QColor("#a4a7b0"));
            p.drawText(bubble.adjusted(10, 22, -6, -4), Qt::AlignLeft | Qt::AlignVCenter, l2);
        }
        if (m_drag == Drag::Slip && m_moved) {
            QFont bf = font();
            bf.setPixelSize(13);
            bf.setBold(true);
            p.setFont(bf);
            p.setPen(QColor("#e8a317"));
            p.drawText(w.adjusted(12, 10, -12, -10), Qt::AlignTop | Qt::AlignLeft,
                    QStringLiteral("Slip %1%2 ms").arg(m_dragTime >= 0 ? QStringLiteral("+") : QString())
                            .arg(m_dragTime * 1000.0, 0, 'f', 1));
        }
        // tete de lecture
        const double hx = xAtSec(head);
        p.fillRect(QRectF(hx - 1, w.top(), 2, w.height()), Qt::white);
        QPainterPath tri;
        tri.moveTo(hx - 7, w.top());
        tri.lineTo(hx + 7, w.top());
        tri.lineTo(hx, w.top() + 9);
        tri.closeSubpath();
        p.setRenderHint(QPainter::Antialiasing, true);
        p.fillPath(tri, Qt::white);
        p.setRenderHint(QPainter::Antialiasing, false);
    }

    // ---- justesse de la grille
    {
        const QRect a = r.accuracy;
        p.fillRect(a, QColor("#101013"));
        laneTitle(QRect(a.left(), a.top() + 2, a.width(), a.height()), QStringLiteral("GRID ACCURACY"));
        for (size_t i = 0; i < m_accuracy.size() && i < downs.size(); ++i) {
            const double x0 = xAtSec(downs[i]);
            const double x1 = i + 1 < downs.size() ? xAtSec(downs[i + 1]) : x0 + 4;
            if (x1 < 120 || x0 > width()) {
                continue;
            }
            const double ms = m_accuracy[i];
            QColor col("#26272c");
            if (!std::isnan(ms)) {
                col = std::abs(ms) < 10 ? QColor("#2fa346") : (std::abs(ms) < 25 ? QColor("#e8a317") : QColor("#e5484d"));
            }
            p.fillRect(QRectF(std::max(120.0, x0) + 1, a.top() + 7, std::max(1.0, x1 - std::max(120.0, x0) - 2), 6), col);
        }
    }
}

MondjSelection MondjEditorView::hit(const QPoint& pos, double* pTime) const {
    const Rects r = rects();
    MondjSelection best;
    double bestD = 1e9;
    auto consider = [&](const MondjMarker& m, double dx) {
        if (dx < bestD) {
            bestD = dx;
            best.kind = m.kind;
            best.idx = m.idx;
            best.sub = m.sub;
            if (pTime) {
                *pTime = m.t;
            }
        }
    };
    if (r.cues.contains(pos)) {
        for (const auto& m : m_markers) {
            if (m.kind != MondjMarker::HotCue && m.kind != MondjMarker::Loop) {
                continue;
            }
            const double x = xAtSec(m.t);
            if (pos.x() >= x - 3 && pos.x() <= x + 21) {
                consider(m, std::abs(pos.x() - (x + 10)));
            }
        }
        return best;
    }
    if (r.sections.contains(pos)) {
        for (const auto& m : m_markers) {
            if (m.kind != MondjMarker::Section && m.kind != MondjMarker::Phrase) {
                continue;
            }
            const double dx = std::abs(pos.x() - xAtSec(m.t));
            if (dx <= 6) {
                consider(m, dx);
            }
        }
        if (best.valid()) {
            return best;
        }
        // clic dans un bloc : on choisit la section
        for (const auto& m : m_markers) {
            if (m.kind == MondjMarker::Section && pos.x() >= xAtSec(m.t) && pos.x() < xAtSec(m.end)) {
                best.kind = m.kind;
                best.idx = m.idx;
                best.sub = -1;
                if (pTime) {
                    *pTime = -1.0; // pas de deplacement
                }
                return best;
            }
        }
        return best;
    }
    if (r.wave.contains(pos)) {
        const bool top = pos.y() < r.wave.top() + 22;
        for (const auto& m : m_markers) {
            const double dx = std::abs(pos.x() - xAtSec(m.t));
            if (top && (m.kind == MondjMarker::Anchor || m.kind == MondjMarker::Downbeat) && dx <= 9) {
                consider(m, dx);
            } else if ((m.kind == MondjMarker::HotCue || m.kind == MondjMarker::Loop) && dx <= 3) {
                consider(m, dx + 2);
            }
        }
    }
    return best;
}

void MondjEditorView::mousePressEvent(QMouseEvent* e) {
    const QPoint pos = e->position().toPoint();
    m_pressPos = pos;
    m_pressT0 = m_t0;
    m_moved = false;
    m_drag = Drag::None;
    if (e->button() != Qt::LeftButton) {
        return;
    }
    const Rects r = rects();
    const double dur = durationSec();
    if (r.overview.contains(pos) && dur > 0.0) {
        m_drag = Drag::Overview;
        const QRect o = r.overview.adjusted(12, 6, -12, -6);
        const double sec = std::clamp((pos.x() - o.left()) / static_cast<double>(o.width()), 0.0, 1.0) * dur;
        centerOn(sec);
        emit seekRequested(sec);
        return;
    }
    if (r.ruler.contains(pos)) {
        m_drag = Drag::Scrub;
        emit seekRequested(std::clamp(secAtX(pos.x()), 0.0, dur));
        return;
    }
    double t = 0.0;
    const MondjSelection s = hit(pos, &t);
    if (s.valid()) {
        emit selected(s);
        if (t >= 0.0) {
            m_dragSel = s;
            m_pressTime = t;
            m_dragTime = t;
            m_drag = s.kind == MondjMarker::Section ? Drag::SectionStart : Drag::Marker;
        }
        return;
    }
    if (r.wave.contains(pos)) {
        m_drag = e->modifiers().testFlag(Qt::AltModifier) ? Drag::Slip : Drag::Pan;
        m_dragTime = 0.0;
        return;
    }
    if (r.sections.contains(pos) || r.cues.contains(pos)) {
        emit selected(MondjSelection());
    }
}

void MondjEditorView::mouseMoveEvent(QMouseEvent* e) {
    const QPoint pos = e->position().toPoint();
    if (m_drag == Drag::None) {
        double t = 0.0;
        const MondjSelection s = hit(pos, &t);
        setCursor(s.valid() && t >= 0.0 ? Qt::SizeHorCursor : Qt::ArrowCursor);
        return;
    }
    if (std::abs(pos.x() - m_pressPos.x()) > 2) {
        m_moved = true;
    }
    const double dur = durationSec();
    switch (m_drag) {
    case Drag::Overview: {
        const QRect o = rects().overview.adjusted(12, 6, -12, -6);
        centerOn(std::clamp((pos.x() - o.left()) / static_cast<double>(o.width()), 0.0, 1.0) * dur);
        break;
    }
    case Drag::Scrub:
        emit seekRequested(std::clamp(secAtX(pos.x()), 0.0, dur));
        break;
    case Drag::Pan:
        m_t0 = m_pressT0 - (pos.x() - m_pressPos.x()) * m_span / std::max(1, width());
        ensureView();
        break;
    case Drag::Slip:
        m_dragTime = (pos.x() - m_pressPos.x()) * m_span / std::max(1, width());
        break;
    case Drag::Marker:
    case Drag::SectionStart: {
        const double raw = m_pressTime + (pos.x() - m_pressPos.x()) * m_span / std::max(1, width());
        const bool free = e->modifiers().testFlag(Qt::ShiftModifier) || m_dragSel.kind == MondjMarker::Anchor;
        m_dragTime = std::clamp(snapTime(raw, free), 0.0, dur);
        break;
    }
    default:
        break;
    }
    update();
}

void MondjEditorView::mouseReleaseEvent(QMouseEvent* e) {
    const Drag drag = m_drag;
    m_drag = Drag::None;
    if (e->button() != Qt::LeftButton) {
        return;
    }
    const QPoint pos = e->position().toPoint();
    switch (drag) {
    case Drag::Pan:
        if (!m_moved) {
            emit seekRequested(std::clamp(secAtX(pos.x()), 0.0, durationSec()));
        }
        break;
    case Drag::Slip:
        if (m_moved && std::abs(m_dragTime) > 0.0005) {
            m_pSession->slip(m_dragTime, m_cuesFollow);
        }
        break;
    case Drag::Marker:
    case Drag::SectionStart:
        if (m_moved && std::abs(m_dragTime - m_pressTime) > 0.0005) {
            switch (m_dragSel.kind) {
            case MondjMarker::HotCue:
            case MondjMarker::Loop:
                m_pSession->moveCue(m_dragSel.idx, m_dragTime);
                break;
            case MondjMarker::Section:
                m_pSession->moveSectionStart(m_dragSel.idx, m_dragTime);
                break;
            case MondjMarker::Phrase:
                m_pSession->movePhrase(m_dragSel.idx, m_dragSel.sub, m_dragTime);
                break;
            case MondjMarker::Anchor:
                m_pSession->moveAnchor(m_dragSel.idx, m_dragTime);
                break;
            case MondjMarker::Downbeat:
                m_pSession->setDownbeat(m_dragTime, m_cuesFollow);
                break;
            default:
                break;
            }
        }
        break;
    default:
        break;
    }
    m_moved = false;
    update();
}

void MondjEditorView::mouseDoubleClickEvent(QMouseEvent* e) {
    const QPoint pos = e->position().toPoint();
    const Rects r = rects();
    const double sec = snapTime(secAtX(pos.x()), e->modifiers().testFlag(Qt::ShiftModifier));
    if (r.cues.contains(pos)) {
        const int h = m_pSession->addHotCue(sec);
        if (h >= 0) {
            MondjSelection s;
            s.kind = MondjMarker::HotCue;
            s.idx = h;
            emit selected(s);
        }
    } else if (r.sections.contains(pos)) {
        m_pSession->addPhrase(sec);
    }
}

void MondjEditorView::wheelEvent(QWheelEvent* e) {
    const double steps = e->angleDelta().y() / 120.0;
    if (e->modifiers().testFlag(Qt::ShiftModifier) || std::abs(e->angleDelta().x()) > std::abs(e->angleDelta().y())) {
        const double d = (e->angleDelta().x() != 0 ? e->angleDelta().x() : e->angleDelta().y()) / 120.0;
        m_t0 -= d * m_span * 0.15;
    } else {
        const double around = secAtX(e->position().x());
        const double factor = std::pow(0.8, steps);
        m_span *= factor;
        ensureView();
        m_t0 = around - (around - m_t0) * factor;
        emit zoomChanged();
    }
    ensureView();
    update();
    e->accept();
}

// ================================================================== fenetre
namespace {
QHash<QString, QPointer<WMondjEditor>>& editors() {
    static QHash<QString, QPointer<WMondjEditor>> s;
    return s;
}

const char* kWindowStyle = R"(
QWidget#MondjEditor { background-color: #141417; }
QWidget { color: #e9eaee; font-size: 12px; }
QWidget#Bar { background-color: #1b1c20; }
QWidget#Panel { background-color: #141417; }
QWidget#Inspector { background-color: #17181b; }
QLabel#Title { font-size: 15px; font-weight: 700; }
QLabel#TrackTitle { font-size: 14px; font-weight: 600; }
QLabel#Dim { color: #a4a7b0; }
QLabel#Mini { color: #8b8e97; font-size: 10px; font-weight: 700; letter-spacing: 1px; }
QLabel#DeckA { background-color: #8b6cf6; color: #0d0d10; font-size: 11px; font-weight: 700; padding: 3px 8px; border-radius: 4px; }
QLabel#DeckB { background-color: #22c3b5; color: #0d0d10; font-size: 11px; font-weight: 700; padding: 3px 8px; border-radius: 4px; }
QLabel#Saved { color: #33d14a; }
QLabel#Pos { font-size: 17px; font-weight: 600; }
QLabel#Hint { color: #6b6e77; font-size: 11px; }
QPushButton { background-color: #26272c; border: 0; border-radius: 6px; padding: 6px 10px; font-weight: 600; color: #e9eaee; }
QPushButton:hover { background-color: #303137; }
QPushButton:disabled { color: #55575f; }
QPushButton:checked { background-color: #e9eaee; color: #0d0d10; }
QPushButton#Seg { background-color: transparent; padding: 4px 10px; border-radius: 4px; }
QPushButton#Seg:checked { background-color: #e9eaee; color: #0d0d10; }
QPushButton#Chip { background-color: transparent; border: 1px solid #3a3b42; border-radius: 12px; padding: 3px 10px; }
QPushButton#Chip:checked { background-color: #e9eaee; color: #0d0d10; border-color: #e9eaee; }
QPushButton#Downbeat { background-color: transparent; border: 1px solid #e8a317; color: #e8a317; }
QPushButton#Downbeat:hover { background-color: #2a2317; }
QPushButton#Play { background-color: #121314; border: 2px solid #33d14a; font-size: 14px; }
QPushButton#Play:checked { background-color: #33d14a; color: #0d0d10; }
QPushButton#LoopBtn:checked { background-color: #33d14a; color: #0d0d10; }
QPushButton#Metro:checked { background-color: #e8a317; color: #0d0d10; }
QPushButton#Add { background-color: #2f6bff; color: #ffffff; }
QPushButton#Delete { background-color: #3a1d1f; color: #ff7a7a; }
QPushButton#Done { background-color: #e9eaee; color: #0d0d10; padding: 6px 18px; font-size: 13px; }
QPushButton#Ghost { background-color: transparent; color: #c9ccd3; }
QPushButton#Outline { background-color: transparent; border: 1px solid #3a3b42; color: #c9ccd3; }
QWidget#SegBox { background-color: #1d1e23; border-radius: 6px; }
QDoubleSpinBox { background-color: #1d1e23; border: 0; border-radius: 6px; padding: 4px 8px; font-size: 15px; font-weight: 600; }
QLineEdit { background-color: #26272c; border: 0; border-radius: 6px; padding: 6px 10px; }
QComboBox { background-color: #26272c; border: 0; border-radius: 6px; padding: 6px 10px; font-weight: 600; }
QComboBox QAbstractItemView { background-color: #1d1e23; color: #e9eaee; selection-background-color: #2f6bff; }
QCheckBox { color: #c9ccd3; spacing: 6px; }
QTreeWidget { background-color: #141417; border: 0; font-size: 13px; }
QTreeWidget::item { height: 34px; border-bottom: 1px solid #1f2024; }
QTreeWidget::item:selected { background-color: #2a2b33; color: #e9eaee; }
QSlider::groove:horizontal { height: 4px; background: #2a2b30; border-radius: 2px; }
QSlider::sub-page:horizontal { background: #e9eaee; border-radius: 2px; }
QSlider::handle:horizontal { background: #e9eaee; width: 14px; height: 14px; margin: -5px 0; border-radius: 7px; }
QMenu { background-color: #1d1e23; color: #e9eaee; border: 1px solid #3a3b42; }
QMenu::item:selected { background-color: #2f6bff; }
QScrollBar:vertical { background: #141417; width: 12px; margin: 0; }
QScrollBar::handle:vertical { background: #4a4c55; min-height: 40px; border-radius: 4px; margin: 1px 3px; }
QScrollBar::add-line, QScrollBar::sub-line { height: 0; width: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: none; }
QToolTip { background-color: #1d1e23; color: #e9eaee; border: 1px solid #3a3b42; }
)";

QPushButton* makeButton(const QString& text, const QString& obj = QString(), QWidget* pParent = nullptr) {
    auto* b = new QPushButton(text, pParent);
    if (!obj.isEmpty()) {
        b->setObjectName(obj);
    }
    b->setFocusPolicy(Qt::NoFocus);
    b->setCursor(Qt::PointingHandCursor);
    return b;
}

QLabel* makeLabel(const QString& text, const QString& obj = QString()) {
    auto* l = new QLabel(text);
    if (!obj.isEmpty()) {
        l->setObjectName(obj);
    }
    return l;
}

QWidget* vline() {
    auto* w = new QWidget();
    w->setFixedSize(1, 28);
    w->setStyleSheet(QStringLiteral("background-color: #2a2b30;"));
    return w;
}
} // namespace

void WMondjEditor::openFor(const QString& group, QWidget* pAnyWidget) {
    QPointer<WMondjEditor>& p = editors()[group];
    if (!p) {
        QWidget* pTop = pAnyWidget ? pAnyWidget->window() : nullptr;
        p = new WMondjEditor(group, pTop);
        p->resize(1560, 880);
    }
    p->show();
    p->raise();
    p->activateWindow();
}

WMondjEditor::WMondjEditor(const QString& group, QWidget* pParent)
        : QWidget(pParent, Qt::Window),
          m_group(group),
          m_pSession(mondj::EditSession::forGroup(group)),
          m_pPrevPlay(std::make_unique<ControlProxy>(kPreview, QStringLiteral("play"), this)),
          m_pPrevPos(std::make_unique<ControlProxy>(kPreview, QStringLiteral("playposition"), this)),
          m_pPrevDuration(std::make_unique<ControlProxy>(kPreview, QStringLiteral("duration"), this)),
          m_pPrevEject(std::make_unique<ControlProxy>(kPreview, QStringLiteral("eject"), this)),
          m_pPrevLoop(std::make_unique<ControlProxy>(kPreview, QStringLiteral("beatloop_4_toggle"), this)),
          m_pPrevLoopOn(std::make_unique<ControlProxy>(kPreview, QStringLiteral("loop_enabled"), this)) {
    setAttribute(Qt::WA_DeleteOnClose);
    setObjectName(QStringLiteral("MondjEditor"));
    setStyleSheet(QString::fromLatin1(kWindowStyle));
    build();
    connect(&PlayerInfo::instance(), &PlayerInfo::trackChanged, this, &WMondjEditor::slotTrackChanged);
    connect(m_pSession, &mondj::EditSession::changed, this, &WMondjEditor::refresh);
    if (mondj::SectionControl* c = m_pSession->sections()) {
        connect(c, &mondj::SectionControl::dataChanged, this, &WMondjEditor::refresh);
    }
    connectTrack(m_pSession->track());
    loadPreview();
    auto* pTick = new QTimer(this);
    connect(pTick, &QTimer::timeout, this, [this]() {
        if (m_pendingSeek >= 0.0 && m_pPrevDuration->get() > 0.0) {
            seek(m_pendingSeek);
            m_pendingSeek = -1.0;
        }
        const double t = playheadSec();
        m_pPosition->setText(fmtTime(t));
        const std::vector<double> beats = m_pSession->beats();
        mondj::SectionControl* c = m_pSession->sections();
        const mondj::SectionData d = c ? c->data() : mondj::SectionData();
        const std::vector<double> downs = downbeatsOf(d, beats);
        QString info = QStringLiteral("bar ") + barBeat(beats, downs, t);
        const int si = d.sectionAt(t);
        if (si >= 0) {
            const auto& s = d.sections[static_cast<size_t>(si)];
            std::vector<double> starts{s.startSec};
            starts.insert(starts.end(), s.phrases.begin(), s.phrases.end());
            starts.push_back(s.endSec);
            int ph = 0;
            for (size_t i = 0; i + 1 < starts.size(); ++i) {
                if (t >= starts[i]) {
                    ph = static_cast<int>(i);
                }
            }
            const int b0 = d.barAt(starts[static_cast<size_t>(ph)] + 0.01);
            const int b1 = d.barAt(starts[static_cast<size_t>(ph) + 1] - 0.01);
            const int bar = d.barAt(t + 0.005);
            info += QStringLiteral(" · %1 · phrase %2, bar %3/%4")
                            .arg(QString::fromStdString(s.label))
                            .arg(ph + 1)
                            .arg(std::max(1, bar - b0 + 1))
                            .arg(std::max(1, b1 - b0 + 1));
        }
        m_pPositionInfo->setText(info);
        m_pPlay->setChecked(m_pPrevPlay->get() > 0.0);
        m_pLoop->setChecked(m_pPrevLoopOn->get() > 0.0);
        const double acc = m_pView->accuracyMs();
        m_pAccuracy->setText(acc > 0.0 ? QStringLiteral("± %1 ms en moyenne").arg(acc, 0, 'f', 0) : QString());
        m_pAccuracy->setStyleSheet(acc < 10.0 ? QStringLiteral("color: #33d14a;")
                                              : (acc < 25.0 ? QStringLiteral("color: #e8a317;")
                                                            : QStringLiteral("color: #ff7a7a;")));
        m_pView->update();
    });
    pTick->start(33);
    refresh();
}

void WMondjEditor::build() {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // ---- barre de titre
    auto* top = new QWidget();
    top->setObjectName(QStringLiteral("Bar"));
    top->setFixedHeight(50);
    auto* tl = new QHBoxLayout(top);
    tl->setContentsMargins(16, 0, 16, 0);
    tl->setSpacing(14);
    tl->addWidget(makeLabel(tr("Éditeur"), QStringLiteral("Title")));
    const bool deckB = m_group.contains(QLatin1Char('2')) || m_group.contains(QLatin1Char('4'));
    m_pDeckTag = makeLabel(QStringLiteral("DECK %1").arg(m_group.contains(QLatin1Char('1')) ? QStringLiteral("A")
                                   : m_group.contains(QLatin1Char('2'))                 ? QStringLiteral("B")
                                   : m_group.contains(QLatin1Char('3'))                 ? QStringLiteral("C")
                                                                                        : QStringLiteral("D")),
            deckB ? QStringLiteral("DeckB") : QStringLiteral("DeckA"));
    tl->addWidget(m_pDeckTag);
    auto* titles = new QVBoxLayout();
    titles->setSpacing(0);
    m_pTitle = makeLabel(QString(), QStringLiteral("TrackTitle"));
    m_pArtist = makeLabel(QString(), QStringLiteral("Dim"));
    titles->addWidget(m_pTitle);
    titles->addWidget(m_pArtist);
    tl->addLayout(titles);
    tl->addStretch(1);
    m_pSaved = makeLabel(tr("● Enregistré automatiquement"), QStringLiteral("Saved"));
    tl->addWidget(m_pSaved);
    root->addWidget(top);

    // ---- barre d'outils
    auto* tools = new QWidget();
    tools->setFixedHeight(54);
    auto* ol = new QHBoxLayout(tools);
    ol->setContentsMargins(16, 0, 16, 0);
    ol->setSpacing(8);
    ol->addWidget(makeLabel(QStringLiteral("SNAP"), QStringLiteral("Mini")));
    auto* snapBox = new QWidget();
    snapBox->setObjectName(QStringLiteral("SegBox"));
    auto* sl = new QHBoxLayout(snapBox);
    sl->setContentsMargins(2, 2, 2, 2);
    sl->setSpacing(2);
    m_pSnapGroup = new QButtonGroup(this);
    const QStringList snaps = {QStringLiteral("Off"), QStringLiteral("Beat"), QStringLiteral("Bar"), QStringLiteral("Phrase")};
    for (int i = 0; i < snaps.size(); ++i) {
        auto* b = makeButton(snaps[i], QStringLiteral("Seg"));
        b->setCheckable(true);
        b->setChecked(i == 2);
        m_pSnapGroup->addButton(b, i);
        sl->addWidget(b);
    }
    connect(m_pSnapGroup, &QButtonGroup::idClicked, this, [this](int id) {
        m_pView->setSnap(static_cast<MondjEditorView::Snap>(id));
    });
    ol->addWidget(snapBox);
    ol->addSpacing(10);
    ol->addWidget(vline());
    ol->addSpacing(10);
    ol->addWidget(makeLabel(QStringLiteral("GRID"), QStringLiteral("Mini")));
    m_pBpm = new QDoubleSpinBox();
    m_pBpm->setRange(20.0, 400.0);
    m_pBpm->setDecimals(2);
    m_pBpm->setSingleStep(0.01);
    m_pBpm->setSuffix(QStringLiteral(" BPM"));
    m_pBpm->setButtonSymbols(QAbstractSpinBox::NoButtons);
    m_pBpm->setKeyboardTracking(false);
    m_pBpm->setFixedWidth(118);
    connect(m_pBpm, &QDoubleSpinBox::editingFinished, this, [this]() {
        if (!m_updating && std::abs(m_pBpm->value() - m_pSession->bpm()) > 0.0001) {
            m_pSession->setBpm(m_pBpm->value());
        }
    });
    ol->addWidget(m_pBpm);
    auto* half = makeButton(QStringLiteral("÷2"));
    connect(half, &QPushButton::clicked, this, [this]() { m_pSession->scaleBpm(0.5); });
    auto* dbl = makeButton(QStringLiteral("×2"));
    connect(dbl, &QPushButton::clicked, this, [this]() { m_pSession->scaleBpm(2.0); });
    auto* tap = makeButton(QStringLiteral("TAP"));
    m_pTapTimer = new QTimer(this);
    m_pTapTimer->setSingleShot(true);
    connect(m_pTapTimer, &QTimer::timeout, this, [this]() {
        if (m_taps.size() >= 4) {
            const double avg = (m_taps.back() - m_taps.front()) / 1000.0 / (m_taps.size() - 1);
            if (avg > 0.15) {
                m_pSession->tapBpm(std::round(60.0 / avg * 100.0) / 100.0);
            }
        }
        m_taps.clear();
    });
    connect(tap, &QPushButton::clicked, this, [this]() {
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (!m_taps.empty() && now - m_taps.back() > 2000) {
            m_taps.clear();
        }
        m_taps.push_back(now);
        if (m_taps.size() >= 2) {
            const double avg = (m_taps.back() - m_taps.front()) / 1000.0 / (m_taps.size() - 1);
            if (avg > 0.15) {
                m_updating = true;
                m_pBpm->setValue(60.0 / avg);
                m_updating = false;
            }
        }
        m_pTapTimer->start(1500);
    });
    ol->addWidget(half);
    ol->addWidget(dbl);
    ol->addWidget(tap);
    auto* slipBox = new QWidget();
    slipBox->setObjectName(QStringLiteral("SegBox"));
    auto* slipL = new QHBoxLayout(slipBox);
    slipL->setContentsMargins(2, 2, 2, 2);
    slipL->setSpacing(2);
    auto* slipLeft = makeButton(QStringLiteral("◀"), QStringLiteral("Seg"));
    slipLeft->setToolTip(tr("Slip : toute la grille plus tôt (2 ms, Maj = 20 ms)"));
    auto* slipLbl = makeLabel(QStringLiteral("Slip"));
    slipLbl->setStyleSheet(QStringLiteral("font-weight: 600; padding: 0 4px;"));
    auto* slipRight = makeButton(QStringLiteral("▶"), QStringLiteral("Seg"));
    slipRight->setToolTip(tr("Slip : toute la grille plus tard (2 ms, Maj = 20 ms)"));
    auto slipBy = [this](double dir) {
        const bool big = QApplication::keyboardModifiers().testFlag(Qt::ShiftModifier);
        m_pSession->slip(dir * (big ? 0.020 : 0.002), m_pFollow->isChecked());
    };
    connect(slipLeft, &QPushButton::clicked, this, [slipBy]() { slipBy(-1.0); });
    connect(slipRight, &QPushButton::clicked, this, [slipBy]() { slipBy(1.0); });
    slipL->addWidget(slipLeft);
    slipL->addWidget(slipLbl);
    slipL->addWidget(slipRight);
    ol->addWidget(slipBox);
    m_pFollow = new QCheckBox(tr("Hot cues suivent"));
    m_pFollow->setFocusPolicy(Qt::NoFocus);
    m_pFollow->setToolTip(tr("Quand la grille glisse (Slip, Set Downbeat, SHIFT + jog), les hot cues bougent avec elle"));
    m_pFollow->setChecked(ControlObject::get(ConfigKey(m_group, QStringLiteral("mondj_cues_follow"))) > 0.0);
    connect(m_pFollow, &QCheckBox::toggled, this, [this](bool on) {
        ControlObject::set(ConfigKey(m_group, QStringLiteral("mondj_cues_follow")), on ? 1.0 : 0.0);
        m_pView->setCuesFollow(on);
    });
    ol->addWidget(m_pFollow);
    auto* setDown = makeButton(QStringLiteral("Set Downbeat"), QStringLiteral("Downbeat"));
    setDown->setToolTip(tr("Le temps sous la tête de lecture devient le premier temps de la mesure (X)"));
    connect(setDown, &QPushButton::clicked, this, [this]() {
        m_pSession->setDownbeat(playheadSec(), m_pFollow->isChecked());
    });
    ol->addWidget(setDown);
    auto* anchor = makeButton(QStringLiteral("+ Anchor"));
    anchor->setToolTip(tr("Épingle la grille sur un vrai temps ici (morceaux au tempo variable)"));
    connect(anchor, &QPushButton::clicked, this, [this]() { m_pSession->addAnchor(playheadSec()); });
    ol->addWidget(anchor);
    ol->addStretch(1);
    m_pMetronome = makeButton(QStringLiteral("♩ Metronome"), QStringLiteral("Metro"));
    m_pMetronome->setCheckable(true);
    m_pMetronome->setToolTip(tr("Un clic sur chaque temps de la grille, dans le casque"));
    connect(m_pMetronome, &QPushButton::toggled, this, [this](bool on) { setMetronome(on); });
    ol->addWidget(m_pMetronome);
    ol->addSpacing(12);
    ol->addWidget(makeLabel(QStringLiteral("ZOOM"), QStringLiteral("Mini")));
    auto* zOut = makeButton(QStringLiteral("−"));
    auto* zIn = makeButton(QStringLiteral("+"));
    m_pZoom = new QSlider(Qt::Horizontal);
    m_pZoom->setRange(0, 100);
    m_pZoom->setFixedWidth(110);
    m_pZoom->setFocusPolicy(Qt::NoFocus);
    m_pZoomLabel = makeLabel(QString(), QStringLiteral("Dim"));
    m_pZoomLabel->setFixedWidth(70);
    ol->addWidget(zOut);
    ol->addWidget(m_pZoom);
    ol->addWidget(zIn);
    ol->addWidget(m_pZoomLabel);
    root->addWidget(tools);

    // ---- corps
    auto* body = new QHBoxLayout();
    body->setSpacing(0);
    auto* work = new QVBoxLayout();
    work->setSpacing(0);
    m_pView = new MondjEditorView(m_group, this);
    work->addWidget(m_pView, 1);
    // pied de la zone de travail : justesse (texte) et transport
    auto* trans = new QWidget();
    trans->setFixedHeight(58);
    auto* trl = new QHBoxLayout(trans);
    trl->setContentsMargins(16, 0, 16, 0);
    trl->setSpacing(10);
    auto* prev = makeButton(QStringLiteral("⏮"));
    prev->setToolTip(tr("Repère précédent"));
    m_pPlay = makeButton(QStringLiteral("▶"), QStringLiteral("Play"));
    m_pPlay->setCheckable(true);
    m_pPlay->setFixedWidth(60);
    auto* next = makeButton(QStringLiteral("⏭"));
    next->setToolTip(tr("Repère suivant"));
    m_pLoop = makeButton(QStringLiteral("⟳ Loop 4 beats"), QStringLiteral("LoopBtn"));
    m_pLoop->setCheckable(true);
    connect(prev, &QPushButton::clicked, this, [this]() { stepMarker(-1); });
    connect(next, &QPushButton::clicked, this, [this]() { stepMarker(1); });
    connect(m_pPlay, &QPushButton::clicked, this, [this]() {
        m_pPrevPlay->set(m_pPrevPlay->get() > 0.0 ? 0.0 : 1.0);
    });
    connect(m_pLoop, &QPushButton::clicked, this, [this]() {
        m_pPrevLoop->set(1.0);
        m_pPrevLoop->set(0.0);
    });
    trl->addWidget(prev);
    trl->addWidget(m_pPlay);
    trl->addWidget(next);
    trl->addWidget(m_pLoop);
    trl->addWidget(vline());
    auto* posBox = new QVBoxLayout();
    posBox->setSpacing(0);
    m_pPosition = makeLabel(QString(), QStringLiteral("Pos"));
    m_pPositionInfo = makeLabel(QString(), QStringLiteral("Dim"));
    posBox->addWidget(m_pPosition);
    posBox->addWidget(m_pPositionInfo);
    trl->addLayout(posBox);
    trl->addStretch(1);
    m_pAccuracy = makeLabel(QString());
    trl->addWidget(m_pAccuracy);
    trl->addSpacing(12);
    trl->addWidget(makeLabel(tr("Espace play · ← → beat · Maj+← → bar · Ctrl+← → slip · X set downbeat · "
                                "1–8 hot cues · Suppr effacer · molette zoom · Alt+glisser slip"),
            QStringLiteral("Hint")));
    work->addWidget(trans);
    body->addLayout(work, 1);

    // ---- panneau des reperes
    auto* panel = new QWidget();
    panel->setObjectName(QStringLiteral("Panel"));
    panel->setFixedWidth(400);
    panel->setStyleSheet(QStringLiteral("QWidget#Panel { border-left: 1px solid #26272c; }"));
    auto* pl = new QVBoxLayout(panel);
    pl->setContentsMargins(0, 0, 0, 0);
    pl->setSpacing(0);
    auto* head = new QWidget();
    auto* hl = new QVBoxLayout(head);
    hl->setContentsMargins(16, 12, 16, 8);
    hl->setSpacing(10);
    auto* hRow = new QHBoxLayout();
    auto* markersLbl = makeLabel(QStringLiteral("Markers"));
    markersLbl->setStyleSheet(QStringLiteral("font-size: 14px; font-weight: 700;"));
    hRow->addWidget(markersLbl);
    m_pCount = makeLabel(QString(), QStringLiteral("Dim"));
    hRow->addWidget(m_pCount);
    hRow->addStretch(1);
    auto* add = makeButton(QStringLiteral("+ Add ▾"), QStringLiteral("Add"));
    connect(add, &QPushButton::clicked, this, [this, add]() {
        QMenu menu(this);
        menu.addAction(QStringLiteral("Hot Cue"), this, [this]() { addAtPlayhead(0); });
        menu.addAction(QStringLiteral("Loop 4 beats"), this, [this]() { addAtPlayhead(1); });
        QMenu* sec = menu.addMenu(QStringLiteral("Section"));
        for (const QString& s : kSectionTypes) {
            sec->addAction(s, this, [this, s]() { addAtPlayhead(2, s); });
        }
        menu.addAction(QStringLiteral("Phrase"), this, [this]() { addAtPlayhead(3); });
        menu.addAction(QStringLiteral("Anchor"), this, [this]() { addAtPlayhead(4); });
        menu.exec(add->mapToGlobal(QPoint(0, add->height())));
    });
    hRow->addWidget(add);
    hl->addLayout(hRow);
    auto* chips = new QHBoxLayout();
    chips->setSpacing(6);
    m_pFilterGroup = new QButtonGroup(this);
    const QStringList chipNames = {QStringLiteral("All"),
            QStringLiteral("Hot Cues"),
            QStringLiteral("Sections"),
            QStringLiteral("Phrases"),
            QStringLiteral("Grid"),
            QStringLiteral("Loops")};
    const QStringList chipKeys = {QStringLiteral("all"),
            QStringLiteral("cue"),
            QStringLiteral("section"),
            QStringLiteral("phrase"),
            QStringLiteral("grid"),
            QStringLiteral("loop")};
    for (int i = 0; i < chipNames.size(); ++i) {
        auto* b = makeButton(chipNames[i], QStringLiteral("Chip"));
        b->setCheckable(true);
        b->setChecked(i == 0);
        b->setProperty("filterKey", chipKeys[i]);
        b->setProperty("baseText", chipNames[i]);
        m_pFilterGroup->addButton(b, i);
        m_filterButtons.push_back(b);
        chips->addWidget(b);
    }
    chips->addStretch(1);
    connect(m_pFilterGroup, &QButtonGroup::idClicked, this, [this, chipKeys](int id) {
        m_filter = chipKeys.value(id, QStringLiteral("all"));
        updateList();
    });
    hl->addLayout(chips);
    pl->addWidget(head);
    m_pList = new QTreeWidget();
    m_pList->setColumnCount(4);
    m_pList->setHeaderHidden(true);
    m_pList->setRootIsDecorated(false);
    m_pList->setIndentation(0);
    m_pList->setFocusPolicy(Qt::NoFocus);
    m_pList->setSelectionMode(QAbstractItemView::SingleSelection);
    m_pList->header()->setStretchLastSection(false);
    m_pList->header()->setSectionResizeMode(0, QHeaderView::Fixed);
    m_pList->header()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_pList->header()->setSectionResizeMode(2, QHeaderView::Fixed);
    m_pList->header()->setSectionResizeMode(3, QHeaderView::Fixed);
    m_pList->setColumnWidth(0, 34);
    m_pList->setColumnWidth(2, 56);
    m_pList->setColumnWidth(3, 78);
    connect(m_pList, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem* it, int) {
        if (!it) {
            return;
        }
        MondjSelection s;
        s.kind = it->data(0, Qt::UserRole).toInt();
        s.idx = it->data(0, Qt::UserRole + 1).toInt();
        s.sub = it->data(0, Qt::UserRole + 2).toInt();
        select(s);
        if (const MondjMarker* m = findMarker(m_markers, s)) {
            m_pView->centerOn(m->t);
        }
    });
    pl->addWidget(m_pList, 1);

    // inspecteur
    m_pInspector = new QWidget();
    m_pInspector->setObjectName(QStringLiteral("Inspector"));
    m_pInspector->setStyleSheet(QStringLiteral("QWidget#Inspector { border-top: 1px solid #26272c; }"));
    auto* il = new QVBoxLayout(m_pInspector);
    il->setContentsMargins(16, 12, 16, 14);
    il->setSpacing(10);
    auto* selRow = new QHBoxLayout();
    m_pSelTag = makeLabel(QString());
    m_pSelTag->setFixedSize(24, 20);
    m_pSelTag->setAlignment(Qt::AlignCenter);
    m_pSelName = makeLabel(QString());
    m_pSelName->setStyleSheet(QStringLiteral("font-size: 14px; font-weight: 600;"));
    m_pSelWhere = makeLabel(QString(), QStringLiteral("Dim"));
    selRow->addWidget(m_pSelTag);
    selRow->addWidget(m_pSelName, 1);
    selRow->addWidget(m_pSelWhere);
    il->addLayout(selRow);
    auto* fields = new QHBoxLayout();
    auto* typeCol = new QVBoxLayout();
    typeCol->addWidget(makeLabel(QStringLiteral("TYPE"), QStringLiteral("Mini")));
    m_pType = new QComboBox();
    m_pType->setFocusPolicy(Qt::ClickFocus);
    typeCol->addWidget(m_pType);
    auto* nameCol = new QVBoxLayout();
    nameCol->addWidget(makeLabel(QStringLiteral("NOM"), QStringLiteral("Mini")));
    m_pName = new QLineEdit();
    nameCol->addWidget(m_pName);
    fields->addLayout(typeCol, 1);
    fields->addLayout(nameCol, 1);
    il->addLayout(fields);
    connect(m_pType, &QComboBox::activated, this, [this](int) {
        if (m_updating) {
            return;
        }
        const QString v = m_pType->currentText();
        if (m_sel.kind == MondjMarker::HotCue || m_sel.kind == MondjMarker::Loop) {
            const double beat = m_pSession->bpm() > 0.0 ? 60.0 / m_pSession->bpm() : 0.5;
            m_pSession->setCueType(m_sel.idx, v == QStringLiteral("Loop"), 4.0 * beat);
        } else if (m_sel.kind == MondjMarker::Section) {
            m_pSession->setSectionType(m_sel.idx, v);
        }
    });
    connect(m_pName, &QLineEdit::editingFinished, this, [this]() {
        if (!m_updating && (m_sel.kind == MondjMarker::HotCue || m_sel.kind == MondjMarker::Loop)) {
            m_pSession->setCueLabel(m_sel.idx, m_pName->text().trimmed());
        }
    });
    auto* sw = new QHBoxLayout();
    sw->setSpacing(6);
    for (const QString& c : kPalette) {
        auto* b = makeButton(QString());
        b->setFixedSize(24, 24);
        b->setProperty("rgb", c);
        b->setStyleSheet(QStringLiteral("QPushButton { background-color: %1; border-radius: 12px; padding: 0; }").arg(c));
        connect(b, &QPushButton::clicked, this, [this, c]() {
            if (m_sel.kind == MondjMarker::HotCue || m_sel.kind == MondjMarker::Loop) {
                m_pSession->setCueColor(m_sel.idx, QColor(c).rgb() & 0xffffff);
            }
        });
        m_swatches.push_back(b);
        sw->addWidget(b);
    }
    sw->addStretch(1);
    il->addLayout(sw);
    auto* nudges = new QHBoxLayout();
    nudges->setSpacing(4);
    struct N {
        const char* t;
        double v;
        bool ms;
    };
    const N ns[] = {{"−1 bar", -4.0, false},
            {"−1 beat", -1.0, false},
            {"−10 ms", -0.010, true},
            {"+10 ms", 0.010, true},
            {"+1 beat", 1.0, false},
            {"+1 bar", 4.0, false}};
    for (const N& n : ns) {
        auto* b = makeButton(QString::fromUtf8(n.t));
        const double v = n.v;
        const bool ms = n.ms;
        connect(b, &QPushButton::clicked, this, [this, v, ms]() { nudge(v, ms); });
        m_nudges.push_back(b);
        nudges->addWidget(b);
    }
    il->addLayout(nudges);
    auto* acts = new QHBoxLayout();
    m_pSnapBeat = makeButton(QStringLiteral("Snap to beat"));
    m_pGoTo = makeButton(QStringLiteral("Go to"));
    m_pDelete = makeButton(QStringLiteral("Delete"), QStringLiteral("Delete"));
    connect(m_pSnapBeat, &QPushButton::clicked, this, [this]() {
        const MondjMarker* m = findMarker(m_markers, m_sel);
        if (!m) {
            return;
        }
        const std::vector<double> b = m_pSession->beats();
        const int k = m_pSession->nearestBeat(b, m->t);
        if (k >= 0) {
            moveSelectedTo(b[static_cast<size_t>(k)]);
        }
    });
    connect(m_pGoTo, &QPushButton::clicked, this, [this]() {
        if (const MondjMarker* m = findMarker(m_markers, m_sel)) {
            seek(m->t);
            m_pView->centerOn(m->t);
        }
    });
    connect(m_pDelete, &QPushButton::clicked, this, [this]() {
        switch (m_sel.kind) {
        case MondjMarker::HotCue:
        case MondjMarker::Loop:
            m_pSession->deleteCue(m_sel.idx);
            break;
        case MondjMarker::Section:
            m_pSession->deleteSection(m_sel.idx);
            break;
        case MondjMarker::Phrase:
            m_pSession->deletePhrase(m_sel.idx, m_sel.sub);
            break;
        case MondjMarker::Anchor:
            m_pSession->removeAnchor(m_sel.idx);
            break;
        default:
            return;
        }
        select(MondjSelection());
    });
    acts->addWidget(m_pSnapBeat, 1);
    acts->addWidget(m_pGoTo, 1);
    acts->addWidget(m_pDelete);
    il->addLayout(acts);
    pl->addWidget(m_pInspector);
    body->addWidget(panel);
    root->addLayout(body, 1);

    // ---- pied
    auto* foot = new QWidget();
    foot->setObjectName(QStringLiteral("Bar"));
    foot->setFixedHeight(54);
    auto* fl = new QHBoxLayout(foot);
    fl->setContentsMargins(16, 0, 16, 0);
    fl->setSpacing(10);
    m_pUndo = makeButton(QStringLiteral("↶ Undo"));
    m_pRedo = makeButton(QStringLiteral("↷ Redo"));
    connect(m_pUndo, &QPushButton::clicked, this, [this]() { m_pSession->undo(); });
    connect(m_pRedo, &QPushButton::clicked, this, [this]() { m_pSession->redo(); });
    m_pHistory = makeLabel(QString(), QStringLiteral("Dim"));
    fl->addWidget(m_pUndo);
    fl->addWidget(m_pRedo);
    fl->addWidget(m_pHistory, 1);
    auto* reanalyze = makeButton(QStringLiteral("Re-analyze"), QStringLiteral("Ghost"));
    reanalyze->setToolTip(tr("Refait l'analyse des sections et des phrases"));
    connect(reanalyze, &QPushButton::clicked, this, [this]() {
        m_pSession->reanalyze();
        m_previewLocation.clear();
    });
    auto* reset = makeButton(QStringLiteral("Reset to analysis"), QStringLiteral("Outline"));
    reset->setToolTip(tr("Remet la grille et la structure comme l'analyse les avait trouvées"));
    connect(reset, &QPushButton::clicked, this, [this]() { m_pSession->resetToAnalysis(); });
    auto* done = makeButton(QStringLiteral("Terminé"), QStringLiteral("Done"));
    connect(done, &QPushButton::clicked, this, [this]() { close(); });
    fl->addWidget(reanalyze);
    fl->addWidget(reset);
    fl->addWidget(done);
    root->addWidget(foot);

    // ---- zoom
    auto barsForSlider = [](int v) { return std::pow(2.0, v / 100.0 * 7.0); }; // 1 a 128 mesures
    connect(m_pZoom, &QSlider::valueChanged, this, [this, barsForSlider](int v) {
        if (!m_updating) {
            m_pView->setSpanBars(barsForSlider(v));
            m_pZoomLabel->setText(QStringLiteral("%1 bars").arg(std::round(m_pView->spanBars())));
        }
    });
    auto syncZoom = [this]() {
        const double bars = std::max(1.0, m_pView->spanBars());
        m_updating = true;
        m_pZoom->setValue(static_cast<int>(std::round(std::log2(bars) / 7.0 * 100.0)));
        m_updating = false;
        m_pZoomLabel->setText(QStringLiteral("%1 bars").arg(std::round(m_pView->spanBars())));
    };
    connect(m_pView, &MondjEditorView::zoomChanged, this, syncZoom);
    connect(zIn, &QPushButton::clicked, this, [this, syncZoom]() {
        m_pView->setSpanBars(std::max(1.0, m_pView->spanBars() / 2.0));
        syncZoom();
    });
    connect(zOut, &QPushButton::clicked, this, [this, syncZoom]() {
        m_pView->setSpanBars(std::min(128.0, m_pView->spanBars() * 2.0));
        syncZoom();
    });
    connect(m_pView, &MondjEditorView::selected, this, [this](const MondjSelection& s) { select(s); });
    connect(m_pView, &MondjEditorView::seekRequested, this, [this](double sec) { seek(sec); });
    m_pView->setCuesFollow(m_pFollow->isChecked());
}

void WMondjEditor::connectTrack(const TrackPointer& pTrack) {
    if (m_pTrack) {
        disconnect(m_pTrack.get(), nullptr, this, nullptr);
    }
    m_pTrack = pTrack;
    if (m_pTrack) {
        connect(m_pTrack.get(), &Track::cuesUpdated, this, &WMondjEditor::refresh, Qt::QueuedConnection);
        connect(m_pTrack.get(), &Track::beatsUpdated, this, &WMondjEditor::refresh, Qt::QueuedConnection);
    }
}

void WMondjEditor::slotTrackChanged(const QString& group, TrackPointer pNew, TrackPointer pOld) {
    Q_UNUSED(pOld);
    if (group != m_group) {
        return;
    }
    connectTrack(pNew);
    loadPreview();
    refresh();
}

void WMondjEditor::loadPreview() {
    TrackPointer t = m_pSession->track();
    if (!t || !mondj::Services::playerManager) {
        return;
    }
    const QString loc = t->getLocation();
    if (loc == m_previewLocation) {
        return;
    }
    m_previewLocation = loc;
    m_pPrevPlay->set(0.0);
    // la pre-ecoute sort dans le casque : le mix en salle n'est jamais touche
    mondj::Services::playerManager->slotLoadLocationToPlayer(loc, kPreview, false);
    mondj::SectionControl* c = m_pSession->sections();
    m_pendingSeek = c ? c->positionSec() : 0.0;
}

double WMondjEditor::playheadSec() const {
    const double dur = m_pSession->durationSec();
    const double pd = m_pPrevDuration->get();
    if (pd > 0.0 && std::abs(pd - dur) < 1.0) {
        return m_pPrevPos->get() * pd;
    }
    mondj::SectionControl* c = m_pSession->sections();
    return c ? c->positionSec() : 0.0;
}

void WMondjEditor::seek(double sec) {
    const double pd = m_pPrevDuration->get();
    if (pd > 0.0) {
        m_pPrevPos->set(std::clamp(sec / pd, 0.0, 1.0));
    } else {
        m_pendingSeek = sec;
    }
}

void WMondjEditor::refresh() {
    m_updating = true;
    TrackPointer t = m_pSession->track();
    m_pTitle->setText(t ? t->getTitle() : tr("Aucune piste"));
    if (t) {
        const int secs = static_cast<int>(t->getDuration());
        m_pArtist->setText(QStringLiteral("%1 · %2:%3")
                                   .arg(t->getArtist())
                                   .arg(secs / 60)
                                   .arg(secs % 60, 2, 10, QChar('0')));
    } else {
        m_pArtist->setText(QString());
    }
    setWindowTitle(QStringLiteral("Éditeur — %1 — %2").arg(m_pDeckTag->text(), t ? t->getTitle() : QString()));
    if (!m_pBpm->hasFocus()) {
        m_pBpm->setValue(m_pSession->bpm());
    }
    m_markers = collectMarkers(m_pSession);
    m_pView->setMarkers(m_markers);
    if (m_sel.valid() && !findMarker(m_markers, m_sel)) {
        m_sel = MondjSelection();
    }
    m_pView->setSelection(m_sel);
    updateList();
    updateInspector();
    const QStringList h = m_pSession->history();
    m_pUndo->setEnabled(m_pSession->canUndo());
    m_pRedo->setEnabled(m_pSession->canRedo());
    m_pHistory->setText(h.isEmpty() ? tr("Aucune modification")
                                    : tr("%n modification(s) : ", "", static_cast<int>(h.size())) +
                    QStringList(h.mid(0, 3)).join(QStringLiteral(", ")) + (h.size() > 3 ? QStringLiteral("…") : QString()));
    m_updating = false;
}

QString WMondjEditor::filterKind() const {
    return m_filter;
}

void WMondjEditor::updateList() {
    const bool was = m_updating;
    m_updating = true;
    m_pList->clear();
    auto pass = [this](const MondjMarker& m) {
        if (m_filter == QStringLiteral("cue")) {
            return m.kind == MondjMarker::HotCue;
        }
        if (m_filter == QStringLiteral("loop")) {
            return m.kind == MondjMarker::Loop;
        }
        if (m_filter == QStringLiteral("section")) {
            return m.kind == MondjMarker::Section;
        }
        if (m_filter == QStringLiteral("phrase")) {
            return m.kind == MondjMarker::Phrase;
        }
        if (m_filter == QStringLiteral("grid")) {
            return m.kind == MondjMarker::Anchor || m.kind == MondjMarker::Downbeat;
        }
        return true;
    };
    const std::vector<double> beats = m_pSession->beats();
    mondj::SectionControl* c = m_pSession->sections();
    const mondj::SectionData d = c ? c->data() : mondj::SectionData();
    const std::vector<double> downs = downbeatsOf(d, beats);
    int counts[6] = {0, 0, 0, 0, 0, 0};
    int shown = 0;
    for (const auto& m : m_markers) {
        const int k = m.kind == MondjMarker::HotCue ? 1
                : m.kind == MondjMarker::Section    ? 2
                : m.kind == MondjMarker::Phrase     ? 3
                : (m.kind == MondjMarker::Anchor || m.kind == MondjMarker::Downbeat) ? 4
                                                                                      : 5;
        counts[k]++;
        counts[0]++;
        if (!pass(m)) {
            continue;
        }
        ++shown;
        auto* it = new QTreeWidgetItem(m_pList);
        it->setText(0, m.tag);
        it->setTextAlignment(0, Qt::AlignCenter);
        it->setBackground(0, m.color);
        it->setForeground(0, QColor("#0b0b0e"));
        QFont bold = it->font(0);
        bold.setBold(true);
        it->setFont(0, bold);
        it->setText(1, m.name);
        it->setText(2, barBeat(beats, downs, m.t));
        it->setForeground(2, QColor("#a4a7b0"));
        it->setText(3, fmtTime(m.t));
        it->setForeground(3, QColor("#a4a7b0"));
        it->setTextAlignment(3, Qt::AlignRight | Qt::AlignVCenter);
        it->setData(0, Qt::UserRole, m.kind);
        it->setData(0, Qt::UserRole + 1, m.idx);
        it->setData(0, Qt::UserRole + 2, m.sub);
        if (findMarker(m_markers, m_sel) == &m) {
            it->setSelected(true);
            m_pList->scrollToItem(it);
        }
    }
    for (size_t i = 0; i < m_filterButtons.size() && i < 6; ++i) {
        m_filterButtons[i]->setText(QStringLiteral("%1  %2")
                                            .arg(m_filterButtons[i]->property("baseText").toString())
                                            .arg(counts[i]));
    }
    m_pCount->setText(QString::number(shown));
    m_updating = was;
}

void WMondjEditor::select(const MondjSelection& sel) {
    m_sel = sel;
    m_pView->setSelection(sel);
    updateList();
    updateInspector();
}

void WMondjEditor::updateInspector() {
    const bool was = m_updating;
    m_updating = true;
    const MondjMarker* m = findMarker(m_markers, m_sel);
    m_pInspector->setEnabled(m != nullptr);
    m_pType->clear();
    if (!m) {
        m_pSelTag->setText(QString());
        m_pSelTag->setStyleSheet(QStringLiteral("background-color: #26272c; border-radius: 4px;"));
        m_pSelName->setText(tr("Choisis un repère"));
        m_pSelWhere->setText(QString());
        m_pName->setText(QString());
        m_updating = was;
        return;
    }
    const std::vector<double> beats = m_pSession->beats();
    mondj::SectionControl* c = m_pSession->sections();
    const mondj::SectionData d = c ? c->data() : mondj::SectionData();
    m_pSelTag->setText(m->tag);
    m_pSelTag->setStyleSheet(QStringLiteral("background-color: %1; color: #0b0b0e; border-radius: 4px; font-weight: 700;")
                                     .arg(m->color.name()));
    m_pSelName->setText(m->name);
    m_pSelWhere->setText(QStringLiteral("bar %1 · %2").arg(barBeat(beats, downbeatsOf(d, beats), m->t), fmtTime(m->t)));
    const bool cue = m->kind == MondjMarker::HotCue || m->kind == MondjMarker::Loop;
    if (cue) {
        m_pType->addItems({QStringLiteral("Hot Cue"), QStringLiteral("Loop")});
        m_pType->setCurrentIndex(m->kind == MondjMarker::Loop ? 1 : 0);
    } else if (m->kind == MondjMarker::Section) {
        m_pType->addItems(kSectionTypes);
        const auto& s = d.sections[static_cast<size_t>(std::clamp(m->idx, 0, static_cast<int>(d.sections.size()) - 1))];
        m_pType->setCurrentText(QString::fromStdString(s.label));
    } else {
        m_pType->addItem(m->type);
    }
    m_pType->setEnabled(cue || m->kind == MondjMarker::Section);
    m_pName->setEnabled(cue);
    m_pName->setText(cue ? m->name : m->type);
    for (auto* b : m_swatches) {
        b->setEnabled(cue);
        const bool on = cue && QColor(b->property("rgb").toString()).rgb() == m->color.rgb();
        b->setStyleSheet(QStringLiteral("QPushButton { background-color: %1; border-radius: 12px; padding: 0; border: 2px solid %2; }")
                                 .arg(b->property("rgb").toString(), on ? QStringLiteral("#ffffff") : QStringLiteral("transparent")));
    }
    const bool downbeat = m->kind == MondjMarker::Downbeat;
    for (size_t i = 0; i < m_nudges.size(); ++i) {
        // le Downbeat ne bouge pas d'une mesure entiere (ce serait le meme « 1 »)
        m_nudges[i]->setEnabled(!(downbeat && (i == 0 || i == 5)));
    }
    m_pDelete->setEnabled(!downbeat);
    m_updating = was;
}

void WMondjEditor::moveSelectedTo(double sec) {
    const MondjMarker* m = findMarker(m_markers, m_sel);
    if (!m) {
        return;
    }
    const bool follow = m_pFollow->isChecked();
    switch (m->kind) {
    case MondjMarker::HotCue:
    case MondjMarker::Loop:
        m_pSession->moveCue(m->idx, sec);
        break;
    case MondjMarker::Section:
        m_pSession->moveSectionStart(m->idx, sec);
        break;
    case MondjMarker::Phrase:
        m_pSession->movePhrase(m->idx, m->sub, sec);
        break;
    case MondjMarker::Anchor:
        m_pSession->moveAnchor(m->idx, sec);
        break;
    case MondjMarker::Downbeat:
        m_pSession->setDownbeat(sec, follow);
        break;
    default:
        break;
    }
}

void WMondjEditor::nudge(double v, bool isMs) {
    const MondjMarker* m = findMarker(m_markers, m_sel);
    if (!m) {
        return;
    }
    if (isMs) {
        if (m->kind == MondjMarker::Downbeat) {
            m_pSession->slip(v, m_pFollow->isChecked()); // le « 1 » glisse avec toute la grille
        } else {
            moveSelectedTo(m->t + v);
        }
        return;
    }
    const std::vector<double> b = m_pSession->beats();
    const int k = m_pSession->nearestBeat(b, m->t);
    if (k < 0) {
        return;
    }
    const int nk = std::clamp(k + static_cast<int>(v), 0, static_cast<int>(b.size()) - 1);
    moveSelectedTo(b[static_cast<size_t>(nk)]);
}

void WMondjEditor::addAtPlayhead(int what, const QString& label) {
    const double head = playheadSec();
    const double t = m_pView->snapTime(head);
    MondjSelection s;
    switch (what) {
    case 0: {
        const int h = m_pSession->addHotCue(t);
        if (h >= 0) {
            s.kind = MondjMarker::HotCue;
            s.idx = h;
        }
        break;
    }
    case 1: {
        const double beat = m_pSession->bpm() > 0.0 ? 60.0 / m_pSession->bpm() : 0.5;
        const int h = m_pSession->addLoop(t, 4.0 * beat);
        if (h >= 0) {
            s.kind = MondjMarker::Loop;
            s.idx = h;
        }
        break;
    }
    case 2:
        m_pSession->addSection(t, label);
        break;
    case 3:
        m_pSession->addPhrase(t);
        break;
    case 4:
        m_pSession->addAnchor(head); // une ancre se pose sur le vrai temps entendu
        break;
    default:
        break;
    }
    if (s.valid()) {
        refresh();
        select(s);
    }
}

void WMondjEditor::stepMarker(int dir) {
    const double head = playheadSec();
    const MondjMarker* best = nullptr;
    for (const auto& m : m_markers) {
        if (dir > 0 && m.t > head + 0.05 && (!best || m.t < best->t)) {
            best = &m;
        }
        if (dir < 0 && m.t < head - 0.05 && (!best || m.t > best->t)) {
            best = &m;
        }
    }
    if (best) {
        MondjSelection s;
        s.kind = best->kind;
        s.idx = best->idx;
        s.sub = best->sub;
        seek(best->t);
        m_pView->centerOn(best->t);
        select(s);
    }
}

void WMondjEditor::setMetronome(bool on) {
    const auto pEM = mondj::Services::effectsManager;
    if (!pEM) {
        return;
    }
    if (on) {
        // 5e unite d'effets : le metronome de Mixxx seul, cale sur la grille de la pre-ecoute
        EffectChainPointer pChain = pEM->getStandardEffectChain(4);
        if (pChain) {
            const EffectManifestPointer pManifest = pEM->getBackendManager()->getManifest(
                    MetronomeEffect::getId(), EffectBackendType::BuiltIn);
            const auto& effectSlots = pChain->getEffectSlots();
            for (int i = 0; i < effectSlots.size(); ++i) {
                if (effectSlots.at(i)) {
                    effectSlots.at(i)->loadEffectWithDefaults(i == 0 ? pManifest : EffectManifestPointer());
                }
            }
        }
        ControlObject::set(ConfigKey(kMetronomeUnit, QStringLiteral("mix_mode")), 0.0); // D/W
        ControlObject::set(ConfigKey(kMetronomeUnit, QStringLiteral("mix")), 1.0);
        ControlObject::set(ConfigKey(kMetronomeUnit, QStringLiteral("enabled")), 1.0);
        ControlObject::set(ConfigKey(QStringLiteral("[EffectRack1_EffectUnit5_Effect1]"), QStringLiteral("enabled")), 1.0);
    }
    ControlObject::set(ConfigKey(kMetronomeUnit, QStringLiteral("group_") + kPreview + QStringLiteral("_enable")),
            on ? 1.0 : 0.0);
}

void WMondjEditor::keyPressEvent(QKeyEvent* e) {
    const bool shift = e->modifiers().testFlag(Qt::ShiftModifier);
    const bool ctrl = e->modifiers().testFlag(Qt::ControlModifier);
    const bool follow = m_pFollow->isChecked();
    switch (e->key()) {
    case Qt::Key_Space:
        m_pPrevPlay->set(m_pPrevPlay->get() > 0.0 ? 0.0 : 1.0);
        break;
    case Qt::Key_Left:
    case Qt::Key_Right: {
        const double dir = e->key() == Qt::Key_Left ? -1.0 : 1.0;
        if (ctrl) {
            m_pSession->slip(dir * (shift ? 0.010 : 0.001), follow);
        } else if (m_sel.valid()) {
            nudge(dir * (shift ? 4.0 : 1.0), false);
        } else {
            const std::vector<double> b = m_pSession->beats();
            const int k = m_pSession->nearestBeat(b, playheadSec());
            if (k >= 0) {
                const int nk = std::clamp(k + static_cast<int>(dir * (shift ? 4 : 1)), 0, static_cast<int>(b.size()) - 1);
                seek(b[static_cast<size_t>(nk)]);
            }
        }
        break;
    }
    case Qt::Key_X:
        m_pSession->setDownbeat(playheadSec(), follow);
        break;
    case Qt::Key_Delete:
    case Qt::Key_Backspace:
        if (m_pDelete->isEnabled()) {
            m_pDelete->click();
        }
        break;
    case Qt::Key_Z:
        if (ctrl) {
            if (shift) {
                m_pSession->redo();
            } else {
                m_pSession->undo();
            }
        }
        break;
    case Qt::Key_Y:
        if (ctrl) {
            m_pSession->redo();
        }
        break;
    case Qt::Key_Plus:
    case Qt::Key_Equal:
        m_pView->setSpanBars(std::max(1.0, m_pView->spanBars() / 2.0));
        emit m_pView->zoomChanged();
        break;
    case Qt::Key_Minus:
        m_pView->setSpanBars(std::min(128.0, m_pView->spanBars() * 2.0));
        emit m_pView->zoomChanged();
        break;
    case Qt::Key_Escape:
        close();
        break;
    default:
        if (e->key() >= Qt::Key_1 && e->key() <= Qt::Key_8) {
            const int h = e->key() - Qt::Key_1;
            TrackPointer t = m_pSession->track();
            MondjSelection s;
            s.kind = MondjMarker::HotCue;
            s.idx = h;
            if (t && t->findHotcueByIndex(h)) {
                if (const MondjMarker* m = findMarker(m_markers, s)) {
                    seek(m->t);
                    m_pView->centerOn(m->t);
                }
                select(s);
            } else if (t) {
                // hot cue a l'index demande (comme le pad du DDJ)
                if (m_pSession->addHotCue(m_pView->snapTime(playheadSec()), h) >= 0) {
                    refresh();
                    select(s);
                }
            }
            break;
        }
        QWidget::keyPressEvent(e);
        return;
    }
    e->accept();
}

void WMondjEditor::closeEvent(QCloseEvent* e) {
    m_pPrevPlay->set(0.0);
    if (m_pMetronome->isChecked()) {
        setMetronome(false);
    }
    m_pPrevEject->set(1.0);
    m_pPrevEject->set(0.0);
    e->accept();
}
