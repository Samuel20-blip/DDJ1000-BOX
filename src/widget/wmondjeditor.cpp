#include "widget/wmondjeditor.h"

#include <QAction>
#include <QApplication>
#include <QButtonGroup>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QDoubleSpinBox>
#include <QFontMetrics>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QHash>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPolygonF>
#include <QPushButton>
#include <QSettings>
#include <QSlider>
#include <QTimer>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <algorithm>
#include <array>
#include <cmath>

#include "control/controlobject.h"
#include "control/controlproxy.h"
#include "mixer/playerinfo.h"
#include "mixer/playermanager.h"
#include "mondj/gridedit.h"
#include "mondj/sectioncontrol.h"
#include "mondj/services.h"
#include "moc_wmondjeditor.cpp"
#include "mondj/sectionstore.h"
#include "track/cue.h"
#include "track/track.h"
#include "util/color/rgbcolor.h"
#include "util/mondjtexte.h"
#include "waveform/waveform.h"


namespace {
// MonDJ : icones du bouton lecture dessinees (le ❚❚ du texte etait trop gras et trop ecarte)
QIcon iconePlayPause(bool pause) {
    QIcon icon;
    for (int etat = 0; etat < 2; ++etat) { // 0 = bouton normal (clair), 1 = coche (fond vert)
        const QColor col = etat ? QColor(0x0d, 0x0d, 0x10) : QColor(0xe9, 0xea, 0xee);
        QPixmap pm(48, 48);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(col);
        if (pause) {
            p.drawRoundedRect(QRectF(12, 6, 8, 36), 1.5, 1.5);
            p.drawRoundedRect(QRectF(28, 6, 8, 36), 1.5, 1.5);
        } else {
            QPainterPath tri;
            tri.moveTo(10, 5);
            tri.lineTo(42, 24);
            tri.lineTo(10, 43);
            tri.closeSubpath();
            p.drawPath(tri);
        }
        p.end();
        icon.addPixmap(pm, QIcon::Normal, etat ? QIcon::On : QIcon::Off);
    }
    return icon;
}
} // namespace

namespace {

const QString kPreview = QStringLiteral("[PreviewDeck1]");
// noms de sections, par groupe (Structure / Song Form / Energy)
const QList<QPair<QString, QStringList>> kSectionGroups = {
        {QStringLiteral("Structure"),
                {QStringLiteral("Intro"), QStringLiteral("Outro"), QStringLiteral("Break"), QStringLiteral("Trim")}},
        {QStringLiteral("Song Form"),
                {QStringLiteral("Verse"),
                        QStringLiteral("Pre-Chorus"),
                        QStringLiteral("Chorus"),
                        QStringLiteral("Post-Chorus"),
                        QStringLiteral("Bridge"),
                        QStringLiteral("Instrumental")}},
        {QStringLiteral("Energy"),
                {QStringLiteral("Breakdown"), QStringLiteral("Buildup"), QStringLiteral("Drop"), QStringLiteral("Groove")}}};

void addSectionTypes(QComboBox* pBox) {
    for (int g = 0; g < kSectionGroups.size(); ++g) {
        if (g > 0) {
            pBox->insertSeparator(pBox->count());
        }
        pBox->addItems(kSectionGroups[g].second);
    }
}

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
            m.active = m.kind == MondjMarker::Loop && pSession->isActiveLoop(h);
            m.type = m.kind == MondjMarker::HotCue ? QStringLiteral("Hot Cue")
                    : m.active                     ? QStringLiteral("Active Loop")
                                                   : QStringLiteral("Saved Loop");
            m.name = m.tag + (pCue->getLabel().isEmpty() ? QString() : QStringLiteral(" · ") + pCue->getLabel()) +
                    (m.active ? QStringLiteral("  (AUTO)") : QString());
            m.color = QColor::fromRgb(static_cast<QRgb>(mondj::hotcueColor(h)));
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
        for (size_t i = 0; i < d.anchors.size(); ++i) {
            MondjMarker m;
            m.kind = MondjMarker::Downbeat;
            m.idx = static_cast<int>(i);
            m.t = d.anchors[i];
            m.tag = QStringLiteral("1");
            m.type = QStringLiteral("Downbeat");
            m.name = QStringLiteral("Downbeat");
            m.color = QColor(QStringLiteral("#e5484d"));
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
    setMinimumHeight(240);
    setFocusPolicy(Qt::NoFocus);
    m_pAutoScroll = new QTimer(this);
    m_pAutoScroll->setInterval(30);
    connect(m_pAutoScroll, &QTimer::timeout, this, [this]() { autoScrollTick(); });
}

void MondjEditorView::clearRange() {
    if (m_rangeA < 0.0 && m_rangeB < 0.0) {
        return;
    }
    m_rangeA = -1.0;
    m_rangeB = -1.0;
    update();
    emit rangeChanged();
}

void MondjEditorView::flash(const QString& text) {
    m_flash = text;
    m_flashUntil = QDateTime::currentMSecsSinceEpoch() + 2500;
    update();
    QTimer::singleShot(2600, this, [this]() { update(); });
}

std::vector<double> MondjEditorView::grabLines() const {
    const std::vector<double> beats = m_pSession->beats();
    mondj::SectionControl* c = m_pSession->sections();
    const mondj::SectionData d = c ? c->data() : mondj::SectionData();
    const std::vector<double> downs = downbeatsOf(d, beats);
    const double pxPerBeat = width() / std::max(0.25, spanBars() * 4.0);
    if (m_snap == Snap::Beat || m_snap == Snap::Off) {
        // trop serres pour etre saisis un par un : on prend les mesures
        return pxPerBeat >= 6 ? beats : downs;
    }
    if (m_snap == Snap::Bar) {
        return downs;
    }
    std::vector<double> cand;
    for (size_t i = 0; i < downs.size(); i += 8) {
        cand.push_back(downs[i]);
    }
    for (const auto& sec : d.sections) {
        cand.push_back(sec.startSec);
        cand.insert(cand.end(), sec.phrases.begin(), sec.phrases.end());
    }
    std::sort(cand.begin(), cand.end());
    return cand;
}

double MondjEditorView::lineNear(const QPoint& pos) const {
    if (!rects().wave.contains(pos)) {
        return -1.0;
    }
    const std::vector<double> lines = grabLines();
    const int k = nearestIn(lines, secAtX(pos.x()));
    if (k < 0) {
        return -1.0;
    }
    const double t = lines[static_cast<size_t>(k)];
    return std::abs(xAtSec(t) - pos.x()) <= 5.0 ? t : -1.0;
}

QString MondjEditorView::rangeLength(double a, double b) const {
    if (a > b) {
        std::swap(a, b);
    }
    int n = 0;
    for (double t : m_pSession->beats()) {
        if (t >= a - 0.01 && t < b - 0.01) {
            ++n;
        }
    }
    QString len;
    if (n > 0 && n % 4 == 0) {
        len = QStringLiteral("%1 bars").arg(n / 4);
    } else if (n > 0) {
        len = QStringLiteral("%1 beats").arg(n);
    }
    const QString secs = QStringLiteral("%1 s").arg(b - a, 0, 'f', 1);
    return len.isEmpty() ? secs : len + QStringLiteral("  ·  ") + secs;
}

void MondjEditorView::autoScrollTick() {
    if (m_drag != Drag::Range) {
        m_pAutoScroll->stop();
        return;
    }
    const int edge = 40;
    double dir = 0.0;
    if (m_lastPos.x() < edge) {
        dir = -(edge - m_lastPos.x()) / static_cast<double>(edge);
    } else if (m_lastPos.x() > width() - edge) {
        dir = (m_lastPos.x() - (width() - edge)) / static_cast<double>(edge);
    }
    if (dir == 0.0) {
        return;
    }
    m_lastUserMoveMs = QDateTime::currentMSecsSinceEpoch();
    m_t0 += std::clamp(dir, -1.5, 1.5) * m_span * 0.025;
    ensureView();
    const double raw = std::clamp(secAtX(std::clamp(m_lastPos.x(), 0, width())), 0.0, durationSec());
    m_rangeB = m_snap == Snap::Off ? raw : snapTime(raw);
    update();
}

void MondjEditorView::setMarkers(const std::vector<MondjMarker>& markers) {
    m_markers = markers;
    ++m_staticRev;
    update();
}

void MondjEditorView::setSelection(const MondjSelection& sel) {
    m_sel = sel;
    ++m_staticRev;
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
    r.overview = QRect(0, y, w, 36);
    y += 36;
    r.ruler = QRect(0, y, w, 20);
    y += 20;
    r.sections = QRect(0, y, w, 28);
    y += 28;
    r.cues = QRect(0, y, w, 24);
    y += 24;
    const int accH = 14;
    r.wave = QRect(0, y, w, std::max(60, height() - y - accH));
    r.accuracy = QRect(0, r.wave.bottom() + 1, w, accH);
    return r;
}

double MondjEditorView::secAtX(double x) const {
    return toFile(m_t0 + x / std::max(1, width()) * m_span);
}

double MondjEditorView::xAtSec(double sec) const {
    return (toView(sec) - m_t0) / m_span * width();
}

// MonDJ : vue restructuree (m_t0 / m_span sont alors en temps de la version restructuree)
void MondjEditorView::setRestructured(bool on) {
    if (on == m_restructured) {
        return;
    }
    const double head = playheadSec();
    const double frac = (toView(head) - m_t0) / std::max(0.001, m_span);
    m_restructured = on;
    // la tete de lecture reste au meme endroit de l'ecran
    m_t0 = toView(head) - frac * m_span;
    ensureView();
    ++m_staticRev;
    update();
}

bool MondjEditorView::restructuredActive() const {
    if (!m_restructured) {
        return false;
    }
    const mondj::SectionControl* c = m_pSession->sections();
    return c && c->isFlipped() && c->data().durationSec > 0.0;
}

double MondjEditorView::toView(double fileSec) const {
    if (!restructuredActive()) {
        return fileSec;
    }
    const mondj::SectionControl* c = m_pSession->sections();
    const double dd = c->data().durationSec;
    return c->toDisplay(fileSec / dd) * dd;
}

double MondjEditorView::toFile(double viewSec) const {
    if (!restructuredActive()) {
        return viewSec;
    }
    const mondj::SectionControl* c = m_pSession->sections();
    const double dd = c->data().durationSec;
    return c->fromDisplay(viewSec / dd) * dd;
}

double MondjEditorView::xAtEnd(double start, double end) const {
    return xAtSec(start) + (end - start) / m_span * width();
}

void MondjEditorView::ensureView() {
    const double dur = durationSec();
    if (dur <= 0.0) {
        return;
    }
    if (!m_viewInit) {
        const double bpm = m_pSession->bpm() > 0.0 ? m_pSession->bpm() : 120.0;
        m_span = std::min(dur, 16.0 * 4.0 * 60.0 / bpm);
        m_t0 = std::clamp(toView(playheadSec()) - m_span * 0.3, 0.0, std::max(0.0, dur - m_span));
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
    // l'etiquette « N bars » entre les boutons + / - se met a jour meme a l'arret
    emit zoomChanged();
}

double MondjEditorView::spanBars() const {
    const double bpm = m_pSession->bpm() > 0.0 ? m_pSession->bpm() : 120.0;
    return m_span / (4.0 * 60.0 / bpm);
}

void MondjEditorView::centerOn(double sec) {
    m_t0 = toView(sec) - m_span / 2.0;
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

// Tout ce qui ne bouge pas pendant la lecture est dessine une fois dans une image ;
// a chaque image on ne redessine que la tete de lecture (sinon l'editeur accapare le
// logiciel et les waveforms principales saccadent).
void MondjEditorView::paintEvent(QPaintEvent*) {
    ensureView();
    const qreal dpr = devicePixelRatioF();
    TrackPointer tr0 = m_pSession->track();
    const ConstWaveformPointer pW0 = tr0 ? tr0->getWaveform() : ConstWaveformPointer();
    const bool live = m_drag == Drag::Marker || m_drag == Drag::SectionStart ||
            m_drag == Drag::Slip || m_drag == Drag::Range;
    // MonDJ : la section qui joue est plus lumineuse -> on redessine quand elle change
    int curSection = -1;
    if (const mondj::SectionControl* cc = m_pSession->sections()) {
        curSection = cc->data().sectionAt(playheadSec());
    }
    const std::array<double, 13> key = {m_t0, m_span, static_cast<double>(width()),
            static_cast<double>(height()), dpr, static_cast<double>(m_staticRev),
            pW0 ? static_cast<double>(pW0->getCompletion()) : -1.0,
            pW0 ? static_cast<double>(pW0->getDataSize()) : -1.0, m_rangeA, m_rangeB,
            tr0 ? tr0->getDuration() : 0.0, static_cast<double>(curSection),
            restructuredActive() ? 1.0 : 0.0};
    if (live || m_cache.isNull() || key != m_cacheKey) {
        const QSize px(std::max(1, static_cast<int>(std::ceil(width() * dpr))),
                std::max(1, static_cast<int>(std::ceil(height() * dpr))));
        if (m_cache.size() != px) {
            m_cache = QPixmap(px);
        }
        m_cache.setDevicePixelRatio(dpr);
        QPainter cp(&m_cache);
        paintStatic(cp);
        m_cacheKey = key;
    }
    QPainter p(this);
    p.drawPixmap(0, 0, m_cache);
    paintDynamic(p);
}

void MondjEditorView::paintDynamic(QPainter& p) {
    const Rects r = rects();
    const double dur = durationSec();
    if (!m_pSession->track() || dur <= 0.0) {
        return;
    }
    const double head = playheadSec();
    const QRect w = r.wave;
    {
        const QRect o = r.overview.adjusted(10, 5, -10, -5);
        p.fillRect(QRectF(o.left() + toView(head) / dur * o.width() - 1, o.top() - 3, 2, o.height() + 6), Qt::white);
    }
    if (m_hoverLine >= 0.0 && m_drag == Drag::None) {
        const double hxl = xAtSec(m_hoverLine);
        p.fillRect(QRectF(hxl - 1.5, w.top(), 3, w.height()), QColor("#4c8dff"));
    }
    if (!m_flash.isEmpty() && QDateTime::currentMSecsSinceEpoch() < m_flashUntil) {
        QFont mf = font();
        mf.setPixelSize(13);
        mf.setBold(true);
        p.setFont(mf);
        const QFontMetrics fm(mf);
        QRectF box(0, 0, fm.horizontalAdvance(m_flash) + 28, 32);
        box.moveCenter(QPointF(w.center().x(), w.bottom() - 30));
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(QColor("#e8a317"));
        p.setBrush(QColor(29, 30, 35, 235));
        p.drawRoundedRect(box, 6, 6);
        p.setRenderHint(QPainter::Antialiasing, false);
        p.setPen(QColor("#f2c14e"));
        p.drawText(box, Qt::AlignCenter, m_flash);
    }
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

void MondjEditorView::paintStatic(QPainter& p) {
    p.fillRect(rect(), QColor("#0b0b0e"));
    const Rects r = rects();
    const double dur = durationSec();
    TrackPointer t = m_pSession->track();
    if (!t || dur <= 0.0) {
        p.setPen(QColor("#8b8e97"));
        p.drawText(rect(), Qt::AlignCenter, mondj::texte("No song in this deck"));
        return;
    }
    const std::vector<double> beats = m_pSession->beats();
    mondj::SectionControl* c = m_pSession->sections();
    const mondj::SectionData d = c ? c->data() : mondj::SectionData();
    const std::vector<double> downs = downbeatsOf(d, beats);
    computeAccuracy(beats);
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
        const QRect o = r.overview.adjusted(10, 5, -10, -5);
        p.fillRect(r.overview, QColor("#141417"));
        const ConstWaveformPointer pSum = t->getWaveformSummary();
        const int mid = o.center().y();
        if (pSum && pSum->getDataSize() > 4) {
            const int n = pSum->getDataSize();
            const bool vr = restructuredActive();
            for (int x = 0; x < o.width(); ++x) {
                // en vue restructuree, la vue d'ensemble montre aussi le nouvel ordre
                const double f0 = vr ? toFile(static_cast<double>(x) / o.width() * dur) / dur
                                     : static_cast<double>(x) / o.width();
                int i0 = static_cast<int>(f0 * n);
                int i1 = static_cast<int>(f0 * n + static_cast<double>(n) / o.width());
                i0 -= i0 % 2;
                i1 = std::max(i1, i0 + 2);
                int v = 0;
                for (int i = i0; i + 1 < std::min(n, i1 + 1); i += 2) {
                    v = std::max(v, static_cast<int>(pSum->getAll(i)) + static_cast<int>(pSum->getAll(i + 1)));
                }
                const int h = std::max(1, v * (o.height() / 2) / 510);
                const double sec = vr ? toFile((x + 0.5) / o.width() * dur) : (x + 0.5) / o.width() * dur;
                p.fillRect(QRect(o.left() + x, mid - h, 1, 2 * h),
                        withAlpha(colorAt(sec), 230));
            }
        }
        const double x0 = o.left() + m_t0 / dur * o.width();
        const double x1 = o.left() + (m_t0 + m_span) / dur * o.width();
        p.setPen(QPen(QColor("#e9eaee"), 2));
        p.setBrush(QColor(255, 255, 255, 22));
        p.drawRoundedRect(QRectF(x0, o.top() - 3, std::max(4.0, x1 - x0), o.height() + 6), 4, 4);
    }

    // ---- regle des mesures
    {
        p.fillRect(r.ruler, QColor("#101013"));
        f.setPixelSize(11);
        p.setFont(f);
        // MonDJ : plus de « PHRASE » dans la regle (les phrases sont retirees) :
        // seulement les numeros de mesure, espaces selon le zoom (rien ne se chevauche)
        const std::vector<double> phraseStarts;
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
            p.drawText(QPointF(x + 4, r.ruler.top() + 14),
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
            const double x1 = std::min(width() + 4.0, xAtEnd(start, end));
            if (x1 < 0 || x0 > width()) {
                continue;
            }
            const QColor col(mondj::SectionData::colorFor(s.label));
            const bool sel = m_sel.kind == MondjMarker::Section && m_sel.idx == static_cast<int>(i);
            // MonDJ : la section qui joue est un peu plus lumineuse
            const bool joue = static_cast<int>(i) == d.sectionAt(playheadSec());
            const QRectF box(x0 + 2, r.sections.top() + 3, std::max(2.0, x1 - x0 - 4), r.sections.height() - 6);
            p.setPen(QPen(sel ? QColor(Qt::white) : (joue ? col.lighter(140) : col), sel ? 2.0 : 1.0));
            p.setBrush(withAlpha(joue ? col.lighter(115) : col, joue ? 0x99 : 0x66));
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
                const double hx = sel ? xAtSec(start) : xAtEnd(start, end);
                p.setPen(Qt::NoPen);
                p.setBrush(Qt::white);
                p.drawRoundedRect(QRectF(hx - 3, r.sections.top() + 1, 6, r.sections.height() - 2), 3, 3);
            }
        }
        p.setRenderHint(QPainter::Antialiasing, false);
    }

    // ---- piste des cues et loops
    {
        p.fillRect(r.cues, QColor("#101013"));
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
                const double xe = xAtEnd(tt, tt + (m.end - m.t));
                const QRectF band(x, r.cues.top() + 8, std::max(2.0, xe - x), 11);
                p.fillRect(band, withAlpha(m.color, 70));
                p.setPen(QPen(m.color, 1, m.active ? Qt::DashLine : Qt::SolidLine));
                p.setBrush(Qt::NoBrush);
                p.drawRect(band);
                if (m.active) {
                    QFont af = font();
                    af.setPixelSize(9);
                    af.setBold(true);
                    p.setFont(af);
                    p.setPen(Qt::white);
                    p.drawText(band.adjusted(24, 0, 0, 0), Qt::AlignVCenter | Qt::AlignLeft, QStringLiteral("AUTO"));
                    p.setFont(f);
                }
            }
            if (x < -30 || x > width() + 2) {
                continue;
            }
            const QRectF flag(x, r.cues.top() + 4, 18, 16);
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
        const int half = static_cast<int>(w.height() * 0.42);
        if (pWave && pWave->getDataSize() > 4) {
            const int n = pWave->getDataSize();
            const double perSec = n / dur;
            // (22 dec.) zoom serre : moins d'un point de waveform par pixel. Au lieu de blocs,
            // courbe lisse (Catmull-Rom) entre les points, remplie avec des bords adoucis.
            const bool lisse = m_span * perSec / 2.0 < w.width();
            if (lisse) {
                const int paires = n / 2;
                auto haut = [&](int k, bool bas) {
                    const int i = std::clamp(k, 0, paires - 1) * 2;
                    return bas ? static_cast<double>(pWave->getLow(i)) + pWave->getLow(i + 1)
                               : static_cast<double>(pWave->getAll(i)) + pWave->getAll(i + 1);
                };
                auto courbe = [&](double u, bool bas) {
                    const int k = static_cast<int>(std::floor(u));
                    const double f1 = u - k;
                    const double v0 = haut(k - 1, bas);
                    const double v1 = haut(k, bas);
                    const double v2 = haut(k + 1, bas);
                    const double v3 = haut(k + 2, bas);
                    const double v = v1 +
                            0.5 * f1 *
                                    (v2 - v0 +
                                            f1 *
                                                    (2.0 * v0 - 5.0 * v1 + 4.0 * v2 - v3 +
                                                            f1 * (3.0 * (v1 - v2) + v3 - v0)));
                    return std::clamp(v * half / 420.0, 0.0, static_cast<double>(half));
                };
                p.setRenderHint(QPainter::Antialiasing, true);
                p.setPen(Qt::NoPen);
                QPolygonF dessus[2];
                QPolygonF dessous[2];
                QColor couleur;
                auto vider = [&]() {
                    for (int b = 0; b < 2; ++b) {
                        if (dessus[b].size() > 1) {
                            for (qsizetype i = dessous[b].size() - 1; i >= 0; --i) {
                                dessus[b] << dessous[b].at(i);
                            }
                            p.setBrush(b == 0 ? withAlpha(couleur, 150)
                                              : withAlpha(couleur.lighter(130), 255));
                            p.drawPolygon(dessus[b]);
                        }
                        dessus[b].clear();
                        dessous[b].clear();
                    }
                };
                auto ajouter = [&](double x, double u) {
                    for (int b = 0; b < 2; ++b) {
                        const double h = courbe(u, b == 1);
                        dessus[b] << QPointF(w.left() + x, mid - h);
                        dessous[b] << QPointF(w.left() + x, mid + h);
                    }
                };
                const double saut = 4.0 * m_span / std::max(1, width());
                double precedent = -1.0;
                for (int x = 0; x <= w.width(); ++x) {
                    const double s = secAtX(x);
                    if (s < 0.0 || s > dur) {
                        vider();
                        precedent = -1.0;
                        continue;
                    }
                    const double u = s * perSec / 2.0 - 0.5;
                    const QColor col = colorAt(s);
                    // changement de couleur, ou saut (vue restructuree) : nouveau morceau
                    const bool coupe = precedent >= 0.0 && std::abs(s - precedent) > saut;
                    if (dessus[0].isEmpty()) {
                        couleur = col;
                    } else if (coupe || col != couleur) {
                        if (!coupe) {
                            ajouter(x, u);
                        }
                        vider();
                        couleur = col;
                    }
                    ajouter(x, u);
                    precedent = s;
                }
                vider();
                p.setRenderHint(QPainter::Antialiasing, false);
            }
            for (int x = 0; !lisse && x < w.width(); ++x) {
                const double s0 = secAtX(x);
                const double s1 = s0 + m_span / std::max(1, width());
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
                    phrase ? QColor(255, 255, 255, 235) : (bar ? QColor(255, 255, 255, 160) : QColor(255, 255, 255, 80)));
        }
        // zone choisie (glisser depuis une ligne de la grille)
        if (m_rangeA >= 0.0 && m_rangeB >= 0.0) {
            const double ra = std::min(m_rangeA, m_rangeB);
            const double rb = std::max(m_rangeA, m_rangeB);
            const double xa = xAtSec(ra);
            const double xb = xAtEnd(ra, rb);
            const QRectF zone(xa, r.ruler.top(), std::max(1.0, xb - xa), w.bottom() - r.ruler.top() + 1);
            p.fillRect(zone, QColor(47, 107, 255, 52));
            p.fillRect(QRectF(xa - 1, r.ruler.top(), 2, zone.height()), QColor("#4c8dff"));
            p.fillRect(QRectF(xb - 1, r.ruler.top(), 2, zone.height()), QColor("#4c8dff"));
            if (rb - ra > 0.05) {
                QFont rf = font();
                rf.setPixelSize(12);
                rf.setBold(true);
                p.setFont(rf);
                const QString lab = rangeLength(ra, rb);
                const QFontMetrics fm(rf);
                QRectF tag(xa + 6, w.top() + 6, fm.horizontalAdvance(lab) + 16, 22);
                if (tag.right() > width() - 4) {
                    tag.moveRight(std::max(4.0, xb - 6));
                }
                p.setRenderHint(QPainter::Antialiasing, true);
                p.setPen(Qt::NoPen);
                p.setBrush(QColor("#2f6bff"));
                p.drawRoundedRect(tag, 5, 5);
                p.setRenderHint(QPainter::Antialiasing, false);
                p.setPen(Qt::white);
                p.drawText(tag, Qt::AlignCenter, lab);
            }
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
            } else if (m.kind == MondjMarker::Downbeat) {
                p.fillRect(QRectF(x - 1, w.top(), 2, w.height()), QColor(229, 72, 77, sel ? 255 : 210));
                const QRectF flag(x, w.top(), 16, 15);
                p.fillRect(flag, sel ? QColor(Qt::white) : QColor("#e5484d"));
                p.setPen(sel ? QColor("#e5484d") : QColor(Qt::white));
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
    }

    // ---- justesse de la grille
    {
        const QRect a = r.accuracy;
        p.fillRect(a, QColor("#101013"));
        for (size_t i = 0; i < m_accuracy.size() && i < downs.size(); ++i) {
            const double x0 = xAtSec(downs[i]);
            const double x1 = i + 1 < downs.size() ? xAtEnd(downs[i], downs[i + 1]) : x0 + 4;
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

    // ---- MonDJ : vue restructuree -> fine ligne aux « coupes » (deux morceaux du fichier
    // qui ne se suivent pas a l'origine)
    if (restructuredActive() && c) {
        const auto pieces = c->displayPieces();
        for (size_t k = 1; k < pieces.size(); ++k) {
            if (std::abs(pieces[k].srcStart - pieces[k - 1].srcEnd) < 0.01) {
                continue;
            }
            const double x = (pieces[k].dstStart - m_t0) / m_span * width();
            if (x < -2 || x > width() + 2) {
                continue;
            }
            p.fillRect(QRectF(x - 0.5, r.ruler.top(), 1, r.wave.bottom() - r.ruler.top() + 1),
                    QColor(232, 163, 23, 120));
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
            if (pos.x() >= x - 3 && pos.x() <= x + 19) {
                consider(m, std::abs(pos.x() - (x + 9)));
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
            if (m.kind == MondjMarker::Section && pos.x() >= xAtSec(m.t) && pos.x() < xAtEnd(m.t, m.end)) {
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
            if (top && m.kind == MondjMarker::Downbeat && dx <= 9) {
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
    // MonDJ : un clic dans la vue rend le clavier a l'editeur (Espace = play / pause)
    if (QWidget* pFocus = QApplication::focusWidget()) {
        if (pFocus->window() == window() && pFocus != window()) {
            pFocus->clearFocus();
        }
    }
    window()->setFocus();
    m_pressPos = pos;
    m_pressT0 = m_t0;
    m_moved = false;
    m_drag = Drag::None;
    if (e->button() == Qt::RightButton) {
        // MonDJ : clic droit sur les sections -> annuler une restructuration (flip)
        mondj::SectionControl* c = m_pSession->sections();
        if (c && c->isFlipped() && rects().sections.contains(pos)) {
            QMenu menu(this);
            connect(menu.addAction(QStringLiteral("Restore original order")),
                    &QAction::triggered,
                    this,
                    [c]() { c->setOrder({}); });
            menu.exec(mapToGlobal(pos));
        }
        return;
    }
    if (e->button() != Qt::LeftButton) {
        return;
    }
    const Rects r = rects();
    const double dur = durationSec();
    if (r.overview.contains(pos) && dur > 0.0) {
        m_drag = Drag::Overview;
        const QRect o = r.overview.adjusted(10, 5, -10, -5);
        m_lastUserMoveMs = QDateTime::currentMSecsSinceEpoch();
        centerOn(toFile(std::clamp((pos.x() - o.left()) / static_cast<double>(o.width()), 0.0, 1.0) * dur));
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
            // MonDJ : en vue restructuree, les limites des sections et la grille se
            // corrigent dans l'ordre du fichier
            if (restructuredActive() &&
                    (s.kind == MondjMarker::Section || s.kind == MondjMarker::Downbeat ||
                            s.kind == MondjMarker::Phrase)) {
                m_drag = Drag::None;
                flash(QStringLiteral("Switch to Original to edit this"));
            }
        }
        return;
    }
    if (r.wave.contains(pos)) {
        if (!e->modifiers().testFlag(Qt::AltModifier)) {
            const double line = lineNear(pos);
            if (line >= 0.0) {
                // glisser depuis une ligne de la grille : on choisit une zone
                m_drag = Drag::Range;
                m_rangeA = line;
                m_rangeB = line;
                m_hoverLine = -1.0;
                m_lastPos = pos;
                m_pAutoScroll->start();
                update();
                return;
            }
        }
        m_drag = e->modifiers().testFlag(Qt::AltModifier) ? Drag::Slip : Drag::Pan;
        if (m_drag == Drag::Slip && restructuredActive()) {
            m_drag = Drag::Pan;
            flash(QStringLiteral("Switch to Original to edit this"));
        }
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
        const bool onMarker = s.valid() && t >= 0.0;
        const double line = onMarker || e->modifiers().testFlag(Qt::AltModifier) ? -1.0 : lineNear(pos);
        if (line != m_hoverLine) {
            m_hoverLine = line;
            update();
        }
        setCursor(onMarker ? Qt::SizeHorCursor : (line >= 0.0 ? Qt::SplitHCursor : Qt::ArrowCursor));
        return;
    }
    if (std::abs(pos.x() - m_pressPos.x()) > 2) {
        m_moved = true;
    }
    const double dur = durationSec();
    switch (m_drag) {
    case Drag::Overview: {
        m_lastUserMoveMs = QDateTime::currentMSecsSinceEpoch();
        const QRect o = rects().overview.adjusted(10, 5, -10, -5);
        centerOn(toFile(std::clamp((pos.x() - o.left()) / static_cast<double>(o.width()), 0.0, 1.0) * dur));
        break;
    }
    case Drag::Scrub:
        emit seekRequested(std::clamp(secAtX(pos.x()), 0.0, dur));
        break;
    case Drag::Pan:
        m_lastUserMoveMs = QDateTime::currentMSecsSinceEpoch();
        m_t0 = m_pressT0 - (pos.x() - m_pressPos.x()) * m_span / std::max(1, width());
        ensureView();
        break;
    case Drag::Slip:
        m_dragTime = (pos.x() - m_pressPos.x()) * m_span / std::max(1, width());
        break;
    case Drag::Range: {
        m_lastPos = pos;
        const double raw = std::clamp(secAtX(std::clamp(pos.x(), 0, width())), 0.0, dur);
        const bool free = m_snap == Snap::Off || e->modifiers().testFlag(Qt::ShiftModifier);
        m_rangeB = snapTime(raw, free);
        break;
    }
    case Drag::Marker:
    case Drag::SectionStart: {
        const double raw = m_pressTime + (pos.x() - m_pressPos.x()) * m_span / std::max(1, width());
        // un downbeat se pose ou on l'entend : jamais aimante
        const bool free = e->modifiers().testFlag(Qt::ShiftModifier) || m_dragSel.kind == MondjMarker::Downbeat;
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
            const double at = std::clamp(secAtX(pos.x()), 0.0, durationSec());
            if (hasRange() && (at < rangeStart() || at > rangeEnd())) {
                clearRange(); // un simple clic hors de la zone la retire
            }
            emit seekRequested(at);
        }
        break;
    case Drag::Range:
        m_pAutoScroll->stop();
        if (!hasRange()) {
            m_rangeA = -1.0;
            m_rangeB = -1.0;
            // simple clic sur une ligne : on y va
            if (!m_moved) {
                emit seekRequested(std::clamp(secAtX(pos.x()), 0.0, durationSec()));
            }
        }
        emit rangeChanged();
        break;
    case Drag::Slip:
        if (m_moved && std::abs(m_dragTime) > 0.0005) {
            m_pSession->slip(m_dragTime);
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
            case MondjMarker::Downbeat:
                m_pSession->moveDownbeat(m_dragSel.idx, m_dragTime);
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
    if (r.overview.contains(pos)) {
        const QRect o = r.overview.adjusted(10, 5, -10, -5);
        const double at = std::clamp((pos.x() - o.left()) / static_cast<double>(o.width()), 0.0, 1.0) * durationSec();
        emit seekRequested(at);
        centerOn(at);
        return;
    }
    const double sec = snapTime(secAtX(pos.x()), e->modifiers().testFlag(Qt::ShiftModifier));
    if (r.cues.contains(pos)) {
        const int h = m_pSession->addHotCue(sec);
        if (h >= 0) {
            MondjSelection s;
            s.kind = MondjMarker::HotCue;
            s.idx = h;
            emit selected(s);
        }
    }
    // MonDJ : plus d'ajout de phrase par double-clic (les phrases sont retirees)
}

void MondjEditorView::followPlayhead(bool playing) {
    if (!playing || m_drag != Drag::None ||
            QDateTime::currentMSecsSinceEpoch() - m_lastUserMoveMs < 3000) {
        return;
    }
    const double head = toView(playheadSec());
    if (head < m_t0 || head > m_t0 + m_span * 0.92) {
        m_t0 = head - m_span * 0.08;
        ensureView();
        update();
    }
}

// un cran = 20 % ; l'instant viewSec reste au meme endroit de l'ecran
void MondjEditorView::zoomAround(double steps, double viewSec) {
    const double dur = durationSec();
    if (dur <= 0.0) {
        return;
    }
    const double span = std::clamp(m_span * std::pow(0.8, steps), 0.5, std::max(1.0, dur));
    m_t0 = viewSec - (viewSec - m_t0) * span / m_span;
    m_span = span;
    ensureView();
    update();
    emit zoomChanged();
}

void MondjEditorView::zoomSteps(double steps) {
    const double head = toView(playheadSec());
    const bool visible = head >= m_t0 && head <= m_t0 + m_span;
    zoomAround(steps, visible ? head : m_t0 + m_span / 2.0);
}

void MondjEditorView::wheelEvent(QWheelEvent* e) {
    m_lastUserMoveMs = QDateTime::currentMSecsSinceEpoch();
    const double steps = e->angleDelta().y() / 120.0;
    if (e->modifiers().testFlag(Qt::ShiftModifier) || std::abs(e->angleDelta().x()) > std::abs(e->angleDelta().y())) {
        const double d = (e->angleDelta().x() != 0 ? e->angleDelta().x() : e->angleDelta().y()) / 120.0;
        m_t0 -= d * m_span * 0.15;
    } else {
        zoomAround(steps, m_t0 + e->position().x() / std::max(1, width()) * m_span);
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

constexpr int kEditorWidth = 1180;
constexpr int kEditorHeight = 620;

const char* kWindowStyle = R"(
QWidget#MondjEditor { background-color: #141417; }
QWidget { color: #e9eaee; font-size: 11px; }
QWidget#Bar { background-color: #1b1c20; }
QWidget#Panel { background-color: #141417; }
QWidget#Inspector { background-color: #17181b; }
QLabel#TrackTitle { font-size: 13px; font-weight: 600; }
QLabel#Dim { color: #a4a7b0; }
QLabel#Mini { color: #8b8e97; font-size: 9px; font-weight: 700; letter-spacing: 1px; }
QLabel#DeckA { background-color: #8b6cf6; color: #0d0d10; font-size: 10px; font-weight: 700; padding: 3px 7px; border-radius: 4px; }
QLabel#DeckB { background-color: #22c3b5; color: #0d0d10; font-size: 10px; font-weight: 700; padding: 3px 7px; border-radius: 4px; }
QLabel#DeckC { background-color: #ff7a5c; color: #0d0d10; font-size: 10px; font-weight: 700; padding: 3px 7px; border-radius: 4px; }
QLabel#DeckD { background-color: #9bdc4a; color: #0d0d10; font-size: 10px; font-weight: 700; padding: 3px 7px; border-radius: 4px; }
QLabel#Saved { color: #33d14a; }
QLabel#Pos { font-size: 15px; font-weight: 600; }
QPushButton { background-color: #26272c; border: 0; border-radius: 6px; padding: 5px 8px; font-weight: 600; color: #e9eaee; }
QPushButton:hover { background-color: #303137; }
QPushButton:disabled { color: #55575f; }
QPushButton:checked { background-color: #e9eaee; color: #0d0d10; }
QPushButton#Seg { background-color: transparent; padding: 1px 7px; border-radius: 4px; }
QPushButton#Seg:hover { background-color: #2a2b30; }
QPushButton#Seg:checked { background-color: #e9eaee; color: #0d0d10; }
QPushButton#Chip { background-color: transparent; border: 1px solid #3a3b42; border-radius: 11px; padding: 2px 6px; }
QPushButton#Chip:checked { background-color: #e9eaee; color: #0d0d10; border-color: #e9eaee; }
QPushButton#Downbeat { background-color: #e5484d; color: #ffffff; }
QPushButton#Downbeat:hover { background-color: #f05a5f; }
QPushButton#Play { background-color: #121314; border: 2px solid #33d14a; font-size: 13px; }
QPushButton#Play:checked { background-color: #33d14a; color: #0d0d10; }
QPushButton#LoopBtn:checked { background-color: #33d14a; color: #0d0d10; }
QPushButton#Add { background-color: #2f6bff; color: #ffffff; }
QPushButton#Delete { background-color: #3a1d1f; color: #ff7a7a; }
QPushButton#Ghost { background-color: transparent; color: #c9ccd3; }
QPushButton#Outline { background-color: transparent; border: 1px solid #3a3b42; color: #c9ccd3; }
QPushButton#Help { border-radius: 12px; padding: 0; }
QWidget#SegBox { background-color: #1d1e23; border-radius: 6px; max-height: 26px; }
QPushButton#Seg:checked:disabled { background-color: #2a2b30; color: #55575f; }
QDoubleSpinBox { background-color: #1d1e23; border: 0; border-radius: 6px; padding: 3px 6px; font-size: 13px; font-weight: 600; }
QLineEdit { background-color: #26272c; border: 0; border-radius: 6px; padding: 4px 8px; }
QComboBox { background-color: #26272c; border: 0; border-radius: 6px; padding: 4px 8px; font-weight: 600; }
QComboBox QAbstractItemView { background-color: #1d1e23; color: #e9eaee; selection-background-color: #2f6bff; }
QTreeWidget { background-color: #141417; border: 0; font-size: 12px; }
QTreeWidget::item { height: 28px; }
QTreeWidget::item:selected { background-color: #2a2b33; color: #e9eaee; }
QMenu { background-color: #1d1e23; color: #e9eaee; border: 1px solid #3a3b42; }
QMenu::item:selected { background-color: #2f6bff; }
QScrollBar:vertical { background: #141417; width: 10px; margin: 0; }
QScrollBar::handle:vertical { background: #4a4c55; min-height: 40px; border-radius: 4px; margin: 1px 2px; }
QScrollBar::add-line, QScrollBar::sub-line { height: 0; width: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: none; }
QToolTip { background-color: #1d1e23; color: #e9eaee; border: 1px solid #3a3b42; padding: 4px; }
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
    w->setFixedSize(1, 24);
    w->setStyleSheet(QStringLiteral("background-color: #2a2b30;"));
    return w;
}

// petite case de couleur pour la liste des reperes
QIcon swatch(const QColor& c) {
    QPixmap pm(12, 12);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);
    p.setBrush(c);
    p.drawRoundedRect(QRectF(1, 1, 10, 10), 2, 2);
    return QIcon(pm);
}

// traduit a l'ouverture (les traductions ne sont pas chargees au lancement du programme)
QString shortcuts() {
    return mondj::texte("Space: play / pause\n"
                "← →: one beat (the selected marker, or the playhead)\n"
                "Shift + ← →: one bar\n"
                "Ctrl + ← →: Slip by 1 ms (Shift: 10 ms)\n"
                "X: Set Downbeat at the playhead\n"
                "1 to 8: hot cue A to H (sets it if empty)\n"
                "Delete: remove the selected marker\n"
                "Ctrl + Z / Ctrl + Y: Undo / Redo\n"
                "Wheel: zoom · Shift + wheel: scroll\n"
                "Alt + drag on the waveform: Slip\n"
                "Overview: click = move the view, double-click = play from here\n"
                "Double-click in the cue track: new hot cue");
}
} // namespace

void WMondjEditor::openFor(const QString& group, QWidget* pAnyWidget) {
    QPointer<WMondjEditor>& p = editors()[group];
    if (!p) {
        QWidget* pTop = pAnyWidget ? pAnyWidget->window() : nullptr;
        p = new WMondjEditor(group, pTop);
        if (pTop) {
            const QRect g = pTop->geometry();
            p->move(g.left() + std::max(0, (g.width() - kEditorWidth) / 2),
                    g.top() + std::max(0, (g.height() - kEditorHeight) / 3));
        }
    }
    p->show();
    p->raise();
    p->activateWindow();
}

void WMondjEditor::openForLocation(const QString& location, QWidget* pAnyWidget) {
    if (location.isEmpty() || !mondj::Services::playerManager) {
        return;
    }
    // la pre-ecoute porte la chanson ; l'editeur « bibliotheque » suit la pre-ecoute
    mondj::Services::playerManager->slotLoadLocationToPlayer(location, kPreview, false);
    openFor(kPreview, pAnyWidget);
}

WMondjEditor::WMondjEditor(const QString& group, QWidget* pParent)
        : QWidget(pParent,
                  Qt::Window | Qt::CustomizeWindowHint | Qt::WindowTitleHint | Qt::WindowCloseButtonHint),
          m_group(group),
          m_pSession(mondj::EditSession::forGroup(group)),
          m_pPrevPlay(std::make_unique<ControlProxy>(kPreview, QStringLiteral("play"), this)),
          m_pPrevPos(std::make_unique<ControlProxy>(kPreview, QStringLiteral("playposition"), this)),
          m_pPrevDuration(std::make_unique<ControlProxy>(kPreview, QStringLiteral("duration"), this)),
          m_pPrevEject(std::make_unique<ControlProxy>(kPreview, QStringLiteral("eject"), this)),
          m_pPrevLoop(std::make_unique<ControlProxy>(kPreview, QStringLiteral("beatloop_4_toggle"), this)),
          m_pPrevLoopOn(std::make_unique<ControlProxy>(kPreview, QStringLiteral("loop_enabled"), this)),
          m_pPrevJumpFrom(std::make_unique<ControlProxy>(kPreview, QStringLiteral("mondj_jump_from"), this, ControlFlag::NoAssertIfMissing)),
          m_pPrevJumpTo(std::make_unique<ControlProxy>(kPreview, QStringLiteral("mondj_jump_to"), this, ControlFlag::NoAssertIfMissing)) {
    setAttribute(Qt::WA_DeleteOnClose);
    setObjectName(QStringLiteral("MondjEditor"));
    setStyleSheet(QString::fromLatin1(kWindowStyle));
    // fenetre fixe : seulement le X (pas de reduction, pas d'agrandissement)
    setFixedSize(kEditorWidth, kEditorHeight);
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
        const bool playing = m_pPrevPlay->get() > 0.0;
        suivreRestructure(t, playing);
        // rien n'a bouge : on ne refait rien (l'editeur ne doit pas accaparer le logiciel)
        {
            // MonDJ : VIEW grise si la chanson n'est pas restructuree
            const mondj::SectionControl* cv = m_pSession->sections();
            const int etat = cv && cv->isFlipped() ? 1 : 0;
            if (etat != m_vueEtat) {
                m_vueEtat = etat;
                m_pVueBox->setEnabled(etat == 1);
                m_pView->update();
            }
        }
        // MonDJ : ▶ a l'arret, pause (deux barres fines et rapprochees) pendant la lecture
        {
            const int icone = playing ? 2 : 1;
            if (m_pPlay->property("icone").toInt() != icone) {
                m_pPlay->setProperty("icone", icone);
                m_pPlay->setIcon(iconePlayPause(playing));
            }
        }
        if (!playing && std::abs(t - m_lastTickT) < 0.0005 && !m_tickDirty) {
            m_pPlay->setChecked(false);
            return;
        }
        m_lastTickT = t;
        m_tickDirty = false;
        m_pPosition->setText(fmtTime(t));
        const std::vector<double>& beats = m_tickBeats;
        const mondj::SectionData& d = m_tickData;
        const std::vector<double>& downs = m_tickDowns;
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
        m_pPlay->setChecked(playing);
        m_pLoop->setChecked(m_pPrevLoopOn->get() > 0.0);
        const double acc = m_pView->accuracyMs();
        m_pAccuracy->setText(acc > 0.0 ? QStringLiteral("Grid ± %1 ms").arg(acc, 0, 'f', 0) : QString());
        {
            // la feuille de style n'est changee que si la couleur change (couteux)
            const int cls = acc < 10.0 ? 0 : (acc < 25.0 ? 1 : 2);
            if (cls != m_accuracyClass) {
                m_accuracyClass = cls;
                m_pAccuracy->setStyleSheet(cls == 0 ? QStringLiteral("color: #33d14a;")
                                                    : (cls == 1 ? QStringLiteral("color: #e8a317;")
                                                                : QStringLiteral("color: #ff7a7a;")));
            }
        }
        // « ZOOM » seulement ; le nombre de mesures visibles est dans l'info-bulle
        m_pZoomLabel->setText(QStringLiteral("ZOOM"));
        m_pZoomLabel->setToolTip(QStringLiteral("%1 bars").arg(std::max(1.0, std::round(m_pView->spanBars()))));
        m_pView->followPlayhead(playing);
        m_pView->update();
    });
    pTick->start(33);
    refresh();
}

void WMondjEditor::build() {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // ---- entete : deck, titre, artiste
    auto* top = new QWidget();
    top->setObjectName(QStringLiteral("Bar"));
    top->setFixedHeight(38);
    auto* tl = new QHBoxLayout(top);
    tl->setContentsMargins(12, 0, 12, 0);
    tl->setSpacing(10);
    const QString deckLetter = m_group.contains(QLatin1Char('1')) ? QStringLiteral("A")
            : m_group.contains(QLatin1Char('2'))                  ? QStringLiteral("B")
            : m_group.contains(QLatin1Char('3'))                  ? QStringLiteral("C")
                                                                  : QStringLiteral("D");
    m_pDeckTag = makeLabel(m_group == kPreview ? QStringLiteral("LIBRARY") : QStringLiteral("DECK ") + deckLetter,
            // chaque deck a sa couleur ; la bibliotheque (pre-ecoute) garde le violet
            m_group == kPreview ? QStringLiteral("DeckA") : QStringLiteral("Deck") + deckLetter);
    tl->addWidget(m_pDeckTag);
    m_pTitle = makeLabel(QString(), QStringLiteral("TrackTitle"));
    m_pTitle->setMaximumWidth(560);
    m_pArtist = makeLabel(QString(), QStringLiteral("Dim"));
    m_pArtist->setMaximumWidth(360);
    tl->addWidget(m_pTitle);
    tl->addWidget(m_pArtist);
    tl->addStretch(1);
    m_pSaved = makeLabel(mondj::texte("● Saved"), QStringLiteral("Saved"));
    tl->addWidget(m_pSaved);
    root->addWidget(top);

    // ---- outils
    auto* tools = new QWidget();
    tools->setFixedHeight(40);
    auto* ol = new QHBoxLayout(tools);
    ol->setContentsMargins(12, 0, 12, 0);
    ol->setSpacing(6);
    ol->addWidget(makeLabel(QStringLiteral("SNAP"), QStringLiteral("Mini")));
    auto* snapBox = new QWidget();
    snapBox->setObjectName(QStringLiteral("SegBox"));
    auto* sl = new QHBoxLayout(snapBox);
    sl->setContentsMargins(2, 2, 2, 2);
    sl->setSpacing(2);
    m_pSnapGroup = new QButtonGroup(this);
    // MonDJ : plus de snap « Phrase » (les phrases sont retirees)
    const QStringList snaps = {QStringLiteral("Off"), QStringLiteral("Beat"), QStringLiteral("Bar")};
    // le dernier mode de snap choisi est garde d'une ouverture a l'autre (et apres redemarrage)
    const int snapGarde = std::clamp(
            QSettings(QStringLiteral("DDJ-1000BOX"), QStringLiteral("Editeur"))
                    .value(QStringLiteral("snap"), 2)
                    .toInt(),
            0,
            static_cast<int>(snaps.size()) - 1);
    for (int i = 0; i < snaps.size(); ++i) {
        auto* b = makeButton(snaps[i], QStringLiteral("Seg"));
        b->setCheckable(true);
        b->setChecked(i == snapGarde);
        m_pSnapGroup->addButton(b, i);
        sl->addWidget(b);
    }
    connect(m_pSnapGroup, &QButtonGroup::idClicked, this, [this](int id) {
        m_pView->setSnap(static_cast<MondjEditorView::Snap>(id));
        QSettings(QStringLiteral("DDJ-1000BOX"), QStringLiteral("Editeur")).setValue(QStringLiteral("snap"), id);
    });
    ol->addWidget(snapBox);
    ol->addSpacing(4);
    ol->addWidget(vline());
    ol->addSpacing(4);
    ol->addWidget(makeLabel(QStringLiteral("GRID"), QStringLiteral("Mini")));
    m_pBpm = new QDoubleSpinBox();
    m_pBpm->setRange(20.0, 400.0);
    m_pBpm->setDecimals(2);
    m_pBpm->setSingleStep(0.01);
    m_pBpm->setSuffix(QStringLiteral(" BPM"));
    m_pBpm->setButtonSymbols(QAbstractSpinBox::NoButtons);
    m_pBpm->setKeyboardTracking(false);
    m_pBpm->setFixedWidth(96);
    // la case ne garde pas le clavier : on y tape une valeur, Entree, et les fleches
    // redeviennent celles de l'editeur (elles ne changent jamais le BPM en douce)
    m_pBpm->setFocusPolicy(Qt::ClickFocus);
    m_pBpm->installEventFilter(this);
    connect(m_pBpm, &QDoubleSpinBox::editingFinished, this, [this]() {
        QLineEdit* pEdit = m_pBpm->findChild<QLineEdit*>();
        const bool typed = pEdit && pEdit->isModified();
        if (pEdit) {
            pEdit->setModified(false);
        }
        if (typed && !m_updating && std::abs(m_pBpm->value() - m_pSession->bpm()) > 0.0001 &&
                !bloqueEnRestructure()) {
            m_pSession->setBpm(m_pBpm->value());
        }
        m_updating = true;
        m_pBpm->setValue(m_pSession->bpm());
        m_updating = false;
        m_pBpm->clearFocus();
        setFocus();
    });
    ol->addWidget(m_pBpm);
    auto* half = makeButton(QStringLiteral("÷2"));
    connect(half, &QPushButton::clicked, this, [this]() {
        if (!bloqueEnRestructure()) {
            m_pSession->scaleBpm(0.5);
        }
    });
    auto* dbl = makeButton(QStringLiteral("×2"));
    connect(dbl, &QPushButton::clicked, this, [this]() {
        if (!bloqueEnRestructure()) {
            m_pSession->scaleBpm(2.0);
        }
    });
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
        if (bloqueEnRestructure()) {
            return;
        }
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
    slipLeft->setToolTip(mondj::texte("Slip: the whole grid earlier (2 ms, Shift = 20 ms). Everything follows."));
    auto* slipLbl = makeLabel(QStringLiteral("Slip"));
    slipLbl->setStyleSheet(QStringLiteral("font-weight: 600; padding: 0 2px;"));
    auto* slipRight = makeButton(QStringLiteral("▶"), QStringLiteral("Seg"));
    slipRight->setToolTip(mondj::texte("Slip: the whole grid later (2 ms, Shift = 20 ms). Everything follows."));
    auto slipBy = [this](double dir) {
        if (bloqueEnRestructure()) {
            return;
        }
        const bool big = QApplication::keyboardModifiers().testFlag(Qt::ShiftModifier);
        m_pSession->slip(dir * (big ? 0.020 : 0.002));
    };
    connect(slipLeft, &QPushButton::clicked, this, [slipBy]() { slipBy(-1.0); });
    connect(slipRight, &QPushButton::clicked, this, [slipBy]() { slipBy(1.0); });
    slipL->addWidget(slipLeft);
    slipL->addWidget(slipLbl);
    slipL->addWidget(slipRight);
    ol->addWidget(slipBox);
    auto* setDown = makeButton(QStringLiteral("+ Set Downbeat"), QStringLiteral("Downbeat"));
    setDown->setToolTip(mondj::texte("The beat under the playhead becomes a “1”, right here (X).\n"
                "The grid is corrected from this point on; what comes before does not move.\n"
                "Hot cues, loops, sections and phrases follow."));
    connect(setDown, &QPushButton::clicked, this, [this]() {
        if (!bloqueEnRestructure()) {
            m_pSession->addDownbeat(playheadSec());
        }
    });
    ol->addWidget(setDown);
    ol->addSpacing(4);
    ol->addWidget(vline());
    ol->addSpacing(4);
    ol->addWidget(makeLabel(QStringLiteral("ANALYZE"), QStringLiteral("Mini")));
    auto* anaBox = new QWidget();
    anaBox->setObjectName(QStringLiteral("SegBox"));
    auto* al = new QHBoxLayout(anaBox);
    al->setContentsMargins(2, 2, 2, 2);
    al->setSpacing(2);
    auto* fixed = makeButton(QStringLiteral("Fixed"), QStringLiteral("Seg"));
    fixed->setToolTip(mondj::texte("Grid with a constant tempo (electro, house)"));
    auto* dynamic = makeButton(QStringLiteral("Dynamic"), QStringLiteral("Seg"));
    dynamic->setToolTip(mondj::texte("Grid that follows every real beat (live musicians, changing tempo)"));
    connect(fixed, &QPushButton::clicked, this, [this]() {
        if (!bloqueEnRestructure()) {
            m_pSession->analyzeFixed();
        }
    });
    connect(dynamic, &QPushButton::clicked, this, [this]() {
        if (!bloqueEnRestructure()) {
            m_pSession->analyzeDynamic();
        }
    });
    al->addWidget(fixed);
    al->addWidget(dynamic);
    ol->addWidget(anaBox);
    ol->addStretch(1);
    // MonDJ : VIEW Original | Restructured (grise si la chanson n'est pas restructuree)
    ol->addWidget(makeLabel(QStringLiteral("VIEW"), QStringLiteral("Mini")));
    m_pVueBox = new QWidget();
    m_pVueBox->setObjectName(QStringLiteral("SegBox"));
    {
        auto* vl = new QHBoxLayout(m_pVueBox);
        vl->setContentsMargins(2, 2, 2, 2);
        vl->setSpacing(2);
        m_pVueGroup = new QButtonGroup(this);
        const int vueGardee = QSettings(QStringLiteral("DDJ-1000BOX"), QStringLiteral("Editeur"))
                                      .value(QStringLiteral("vue"), 1)
                                      .toInt() == 0
                ? 0
                : 1;
        const QStringList vues = {QStringLiteral("Original"), QStringLiteral("Restructured")};
        for (int i = 0; i < vues.size(); ++i) {
            auto* b = makeButton(vues[i], QStringLiteral("Seg"));
            b->setCheckable(true);
            b->setChecked(i == vueGardee);
            m_pVueGroup->addButton(b, i);
            vl->addWidget(b);
        }
        m_pVueBox->setToolTip(mondj::texte("Original: the order of the file (edit the grid and sections here).\n"
                "Restructured: the rearranged version, as it plays."));
    }
    connect(m_pVueGroup, &QButtonGroup::idClicked, this, [this](int id) {
        m_pView->setRestructured(id == 1);
        QSettings(QStringLiteral("DDJ-1000BOX"), QStringLiteral("Editeur")).setValue(QStringLiteral("vue"), id);
    });
    ol->addWidget(m_pVueBox);
    ol->addSpacing(4);
    ol->addWidget(vline());
    ol->addSpacing(4);
    auto* zOut = makeButton(QStringLiteral("−"));
    zOut->setFixedWidth(26);
    auto* zIn = makeButton(QStringLiteral("+"));
    zIn->setFixedWidth(26);
    m_pZoomLabel = makeLabel(QString(), QStringLiteral("Dim"));
    m_pZoomLabel->setFixedWidth(56);
    m_pZoomLabel->setAlignment(Qt::AlignCenter);
    ol->addWidget(zOut);
    ol->addWidget(m_pZoomLabel);
    ol->addWidget(zIn);
    root->addWidget(tools);

    // ---- corps
    auto* body = new QHBoxLayout();
    body->setSpacing(0);
    auto* work = new QVBoxLayout();
    work->setSpacing(0);
    m_pView = new MondjEditorView(m_group, this);
    // mode de snap garde (choisi plus haut dans la barre d'outils)
    m_pView->setSnap(static_cast<MondjEditorView::Snap>(std::max(0, m_pSnapGroup->checkedId())));
    m_pView->setRestructured(m_pVueGroup->checkedId() == 1);
    connect(m_pView, &MondjEditorView::zoomChanged, this, [this]() { m_tickDirty = true; });
    m_pView->setFixedWidth(kEditorWidth - 330);
    work->addWidget(m_pView, 1);
    auto* trans = new QWidget();
    trans->setFixedHeight(46);
    auto* trl = new QHBoxLayout(trans);
    trl->setContentsMargins(12, 0, 12, 0);
    trl->setSpacing(8);
    auto* prev = makeButton(QStringLiteral("⏮"));
    prev->setToolTip(mondj::texte("Previous marker"));
    m_pPlay = makeButton(QString(), QStringLiteral("Play"));
    m_pPlay->setCheckable(true);
    m_pPlay->setIconSize(QSize(12, 12));
    m_pPlay->setIcon(iconePlayPause(false));
    m_pPlay->setProperty("icone", 1);
    m_pPlay->setFixedWidth(48);
    auto* next = makeButton(QStringLiteral("⏭"));
    next->setToolTip(mondj::texte("Next marker"));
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
    auto* posBox = new QVBoxLayout();
    posBox->setSpacing(0);
    m_pPosition = makeLabel(QString(), QStringLiteral("Pos"));
    m_pPositionInfo = makeLabel(QString(), QStringLiteral("Dim"));
    m_pPosition->setFixedWidth(270);
    m_pPositionInfo->setFixedWidth(270);
    posBox->addWidget(m_pPosition);
    posBox->addWidget(m_pPositionInfo);
    trl->addSpacing(6);
    trl->addLayout(posBox);
    trl->addStretch(1);
    m_pAccuracy = makeLabel(QString());
    m_pAccuracy->setFixedWidth(90);
    m_pAccuracy->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_pAccuracy->setToolTip(mondj::texte("Average gap between the grid and the kick drum"));
    trl->addWidget(m_pAccuracy);
    auto* help = makeButton(QStringLiteral("?"), QStringLiteral("Help"));
    help->setFixedSize(24, 24);
    help->setToolTip(shortcuts());
    trl->addWidget(help);
    work->addWidget(trans);
    body->addLayout(work);

    // ---- panneau des reperes
    auto* panel = new QWidget();
    panel->setObjectName(QStringLiteral("Panel"));
    panel->setFixedWidth(330);
    panel->setStyleSheet(QStringLiteral("QWidget#Panel { border-left: 1px solid #26272c; }"));
    auto* pl = new QVBoxLayout(panel);
    pl->setContentsMargins(0, 0, 0, 0);
    pl->setSpacing(0);
    auto* head = new QWidget();
    auto* hl = new QVBoxLayout(head);
    hl->setContentsMargins(12, 8, 12, 6);
    hl->setSpacing(6);
    auto* hRow = new QHBoxLayout();
    auto* markersLbl = makeLabel(QStringLiteral("Markers"));
    markersLbl->setStyleSheet(QStringLiteral("font-size: 13px; font-weight: 700;"));
    hRow->addWidget(markersLbl);
    m_pCount = makeLabel(QString(), QStringLiteral("Dim"));
    hRow->addWidget(m_pCount);
    hRow->addStretch(1);
    auto* add = makeButton(QStringLiteral("+ Add ▾"), QStringLiteral("Add"));
    connect(add, &QPushButton::clicked, this, [this, add]() {
        QMenu menu(this);
        const bool zone = m_pView->hasRange();
        if (zone) {
            QAction* head = menu.addAction(mondj::texte("Selected area"));
            head->setEnabled(false);
        }
        menu.addAction(QStringLiteral("Hot Cue"), this, [this]() { addAtPlayhead(0); });
        menu.addAction(zone ? QStringLiteral("Saved Loop (zone)") : QStringLiteral("Saved Loop (4 beats)"),
                this,
                [this]() { addAtPlayhead(1); });
        menu.addAction(zone ? QStringLiteral("Active Loop (zone)") : QStringLiteral("Active Loop (4 beats)"),
                this,
                [this]() { addAtPlayhead(5); });
        QMenu* sec = menu.addMenu(zone ? QStringLiteral("Section (zone)") : QStringLiteral("Section"));
        for (const auto& grp : kSectionGroups) {
            sec->addSection(grp.first);
            for (const QString& s : grp.second) {
                sec->addAction(s, this, [this, s]() { addAtPlayhead(2, s); });
            }
        }
        menu.addAction(QStringLiteral("Downbeat"), this, [this]() { addAtPlayhead(4); });
        menu.exec(add->mapToGlobal(QPoint(0, add->height())));
    });
    hRow->addWidget(add);
    hl->addLayout(hRow);
    auto* chips = new QGridLayout();
    chips->setHorizontalSpacing(4);
    chips->setVerticalSpacing(4);
    m_pFilterGroup = new QButtonGroup(this);
    const QStringList chipNames = {QStringLiteral("All"),
            QStringLiteral("Hot Cues"),
            QStringLiteral("Loops"),
            QStringLiteral("Sections"),
            QStringLiteral("Downbeats")}; // MonDJ : plus de « Phrases »
    const QStringList chipKeys = {QStringLiteral("all"),
            QStringLiteral("cue"),
            QStringLiteral("loop"),
            QStringLiteral("section"),
            QStringLiteral("grid")};
    for (int i = 0; i < chipNames.size(); ++i) {
        auto* b = makeButton(chipNames[i], QStringLiteral("Chip"));
        b->setCheckable(true);
        b->setChecked(i == 0);
        m_pFilterGroup->addButton(b, i);
        m_filterButtons.push_back(b);
        chips->addWidget(b, i / 3, i % 3);
    }
    connect(m_pFilterGroup, &QButtonGroup::idClicked, this, [this, chipKeys](int id) {
        m_filter = chipKeys.value(id, QStringLiteral("all"));
        updateList();
    });
    hl->addLayout(chips);
    pl->addWidget(head);
    m_pList = new QTreeWidget();
    m_pList->setColumnCount(3);
    m_pList->setHeaderHidden(true);
    m_pList->setRootIsDecorated(false);
    m_pList->setIndentation(0);
    m_pList->setFocusPolicy(Qt::NoFocus);
    m_pList->setSelectionMode(QAbstractItemView::SingleSelection);
    m_pList->setIconSize(QSize(12, 12));
    m_pList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_pList->header()->setStretchLastSection(false);
    m_pList->header()->setSectionResizeMode(0, QHeaderView::Fixed);
    m_pList->header()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_pList->header()->setSectionResizeMode(2, QHeaderView::Fixed);
    m_pList->setColumnWidth(0, 98);
    m_pList->setColumnWidth(2, 44);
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
            seek(m->t);
            m_pView->centerOn(m->t);
        }
    });
    pl->addWidget(m_pList, 1);

    // inspecteur
    m_pInspector = new QWidget();
    m_pInspector->setObjectName(QStringLiteral("Inspector"));
    m_pInspector->setStyleSheet(QStringLiteral("QWidget#Inspector { border-top: 1px solid #26272c; }"));
    auto* il = new QVBoxLayout(m_pInspector);
    il->setContentsMargins(12, 8, 12, 10);
    il->setSpacing(6);
    auto* selRow = new QHBoxLayout();
    m_pSelTag = makeLabel(QString());
    m_pSelTag->setFixedSize(12, 12);
    m_pSelName = makeLabel(QString());
    m_pSelName->setStyleSheet(QStringLiteral("font-size: 12px; font-weight: 600;"));
    m_pSelWhere = makeLabel(QString(), QStringLiteral("Dim"));
    selRow->addWidget(m_pSelTag);
    selRow->addWidget(m_pSelName, 1);
    selRow->addWidget(m_pSelWhere);
    il->addLayout(selRow);
    auto* fields = new QHBoxLayout();
    m_pType = new QComboBox();
    m_pType->setFocusPolicy(Qt::ClickFocus);
    m_pName = new QLineEdit();
    m_pName->setPlaceholderText(mondj::texte("Name"));
    fields->addWidget(m_pType, 1);
    fields->addWidget(m_pName, 1);
    il->addLayout(fields);
    connect(m_pType, &QComboBox::activated, this, [this](int index) {
        if (m_updating) {
            return;
        }
        if (m_sel.kind == MondjMarker::HotCue || m_sel.kind == MondjMarker::Loop) {
            const double beat = m_pSession->bpm() > 0.0 ? 60.0 / m_pSession->bpm() : 0.5;
            m_pSession->setCueKind(m_sel.idx, index, 4.0 * beat);
        } else if (m_sel.kind == MondjMarker::Section) {
            m_pSession->setSectionType(m_sel.idx, m_pType->currentText());
        }
    });
    connect(m_pName, &QLineEdit::editingFinished, this, [this]() {
        if (!m_updating && (m_sel.kind == MondjMarker::HotCue || m_sel.kind == MondjMarker::Loop)) {
            m_pSession->setCueLabel(m_sel.idx, m_pName->text().trimmed());
        }
    });
    auto* nudges = new QHBoxLayout();
    nudges->setSpacing(3);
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
        b->setStyleSheet(QStringLiteral("padding: 4px 2px; font-size: 10px;"));
        const double v = n.v;
        const bool ms = n.ms;
        connect(b, &QPushButton::clicked, this, [this, v, ms]() { nudge(v, ms); });
        m_nudges.push_back(b);
        nudges->addWidget(b);
    }
    il->addLayout(nudges);
    auto* acts = new QHBoxLayout();
    acts->setSpacing(4);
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
        case MondjMarker::Downbeat:
            m_pSession->removeDownbeat(m_sel.idx);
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

    // ---- pied : Undo / Redo seulement
    auto* foot = new QWidget();
    foot->setObjectName(QStringLiteral("Bar"));
    foot->setFixedHeight(40);
    auto* fl = new QHBoxLayout(foot);
    fl->setContentsMargins(12, 0, 12, 0);
    fl->setSpacing(8);
    m_pUndo = makeButton(QStringLiteral("↶ Undo"));
    m_pRedo = makeButton(QStringLiteral("↷ Redo"));
    connect(m_pUndo, &QPushButton::clicked, this, [this]() { m_pSession->undo(); });
    connect(m_pRedo, &QPushButton::clicked, this, [this]() { m_pSession->redo(); });
    fl->addWidget(m_pUndo);
    fl->addWidget(m_pRedo);
    fl->addStretch(1);
    auto* reanalyze = makeButton(QStringLiteral("Re-analyze sections"), QStringLiteral("Ghost"));
    reanalyze->setToolTip(mondj::texte("Analyzes the sections and phrases again (brand new analysis; your corrections are replaced)"));
    connect(reanalyze, &QPushButton::clicked, this, [this]() {
        if (!confirmerEcrasement(true)) {
            return;
        }
        m_pSession->reanalyze();
        m_previewLocation.clear();
    });
    auto* reset = makeButton(QStringLiteral("Reset to analysis"), QStringLiteral("Outline"));
    reset->setToolTip(mondj::texte("Puts the grid and structure back to what the analysis first found"));
    connect(reset, &QPushButton::clicked, this, [this]() {
        if (confirmerEcrasement(false)) {
            m_pSession->resetToAnalysis();
        }
    });
    // MonDJ : ravoir ses sections corrigees a la main (copie gardee avant une reanalyse)
    // (21 dec. soir) menu des 3 dernieres versions corrigees, datees
    m_pRestaurer = makeButton(QStringLiteral("Restore my sections ▾"), QStringLiteral("Outline"));
    m_pRestaurer->setToolTip(mondj::texte("Brings back one of the last 3 versions of the sections you corrected by hand"));
    connect(m_pRestaurer, &QPushButton::clicked, this, [this]() {
        const TrackPointer t = m_pSession->track();
        if (!t) {
            return;
        }
        const QString loc = t->getLocation();
        const QList<QDateTime> versions = mondj::SectionStore::instance()->history(loc);
        if (versions.isEmpty()) {
            return;
        }
        QMenu menu(this);
        const QLocale langue; // celle du logiciel
        for (int i = 0; i < versions.size(); ++i) {
            QString nom = langue.toString(versions.at(i), QStringLiteral("d MMMM yyyy, HH:mm"));
            if (i == 0) {
                nom += mondj::texte("  (most recent)");
            }
            QAction* a = menu.addAction(nom);
            connect(a, &QAction::triggered, this, [this, loc, i]() {
                if (mondj::SectionStore::instance()->restoreVersion(loc, i)) {
                    refresh();
                }
            });
        }
        menu.exec(m_pRestaurer->mapToGlobal(QPoint(0, -static_cast<int>(menu.sizeHint().height()) - 4)));
    });
    fl->addWidget(reanalyze);
    fl->addWidget(reset);
    fl->addWidget(m_pRestaurer);
    root->addWidget(foot);

    // ---- zoom
    connect(zIn, &QPushButton::clicked, this, [this]() {
        m_pView->zoomSteps(1.0);
    });
    connect(zOut, &QPushButton::clicked, this, [this]() {
        m_pView->zoomSteps(-1.0);
    });
    // bouton garde enfonce : le zoom continue
    for (QPushButton* pButton : {zIn, zOut}) {
        pButton->setAutoRepeat(true);
        pButton->setAutoRepeatDelay(300);
        pButton->setAutoRepeatInterval(60);
    }
    connect(m_pView, &MondjEditorView::selected, this, [this](const MondjSelection& s) { select(s); });
    connect(m_pView, &MondjEditorView::seekRequested, this, [this](double sec) { seek(sec); });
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
    if (m_group == kPreview) {
        // editeur ouvert depuis la bibliotheque : la chanson est deja dans la pre-ecoute
        m_pendingSeek = 0.0;
        return;
    }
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

// MonDJ (21 dec. soir) : en vue restructuree, la lecture de l'editeur suit le nouvel ordre
// (avant : elle jouait le fichier dans l'ordre). Meme principe que la platine : a la fin
// de la section en cours, saut programme a l'echantillon pres vers la suivante de l'ordre.
void WMondjEditor::suivreRestructure(double t, bool playing) {
    if (!m_pPrevJumpFrom->valid() || !m_pPrevJumpTo->valid()) {
        return;
    }
    const mondj::SectionControl* c = m_pSession->sections();
    const TrackPointer pTrk = m_pSession->track();
    const bool actif = playing && c && pTrk && m_pView->restructuredActive();
    if (!actif) {
        if (m_prevArmedFrom >= 0) {
            m_pPrevJumpFrom->set(-1.0);
            m_pPrevJumpTo->set(-1.0);
            m_prevArmedFrom = -1;
        }
        return;
    }
    const mondj::SectionData& d = c->data();
    if (!d.valid || d.order.empty()) {
        return;
    }
    const int cur = d.sectionAt(t + 0.05);
    if (cur < 0) {
        return;
    }
    const auto it = std::find(d.order.begin(), d.order.end(), cur);
    int next = -1;
    if (it != d.order.end() && it + 1 != d.order.end()) {
        next = *(it + 1);
    }
    if (next < 0 || next == cur + 1) {
        if (m_prevArmedFrom >= 0) {
            m_pPrevJumpFrom->set(-1.0);
            m_pPrevJumpTo->set(-1.0);
            m_prevArmedFrom = -1;
        }
        return;
    }
    if (m_prevArmedFrom != cur || m_pPrevJumpFrom->get() < 0.0) {
        const auto& s = d.sections[static_cast<size_t>(cur)];
        if (t < s.endSec - 0.08) {
            const double sr = pTrk->getSampleRate().isValid() ? pTrk->getSampleRate().toDouble() : 44100.0;
            m_pPrevJumpTo->set(d.sections[static_cast<size_t>(next)].startSec * sr);
            m_pPrevJumpFrom->set(s.endSec * sr);
            m_prevArmedFrom = cur;
        }
    }
}

bool WMondjEditor::confirmerEcrasement(bool reanalyse) {
    mondj::SectionControl* c = m_pSession->sections();
    // DDJ-1000BOX (22 dec.) : Re-analyze demande toujours une confirmation. L'etat est aussi lu
    // dans le fichier : le deck peut ne pas encore avoir les dernieres corrections.
    bool corrige = c && (c->data().edited || c->isFlipped());
    if (TrackPointer t = m_pSession->track(); t && !corrige) {
        const mondj::SectionData d = mondj::SectionStore::instance()->load(t->getLocation());
        corrige = d.valid && (d.edited || !d.order.empty());
    }
    if (!corrige && !reanalyse) {
        return true;
    }
    const QString texte = !corrige
            ? mondj::texte("Analyzing again starts a brand new analysis of the song.\n"
                "\n"
                "Analyze again?")
            : reanalyse
            ? mondj::texte("Analyzing again starts a brand new analysis of the song.\n"
                "\n"
                "Your corrections (sections, names, flip) will be LOST in the current version. The last 3 corrected versions stay in “Restore my sections ▾”, with their dates.\n"
                "\n"
                "Analyze again?")
            : mondj::texte("Returning to the analysis replaces your corrections with the original analysis.\n"
                "\n"
                "You can bring them back with “Restore my sections ▾” (the last 3 versions, with their dates).\n"
                "\n"
                "Continue?");
    return QMessageBox::question(this,
                   corrige ? mondj::texte("Sections corrected by hand") : mondj::texte("Analyze the song again"),
                   texte,
                   QMessageBox::Yes | QMessageBox::No,
                   QMessageBox::No) == QMessageBox::Yes;
}

void WMondjEditor::refresh() {
    m_updating = true;
    TrackPointer t = m_pSession->track();
    if (m_pRestaurer) {
        m_pRestaurer->setVisible(t && mondj::SectionStore::instance()->hasManualBackup(t->getLocation()));
    }
    const QFontMetrics fmT(m_pTitle->font());
    m_pTitle->setText(t ? fmT.elidedText(t->getTitle(), Qt::ElideRight, 540) : mondj::texte("No song"));
    if (t) {
        const int secs = static_cast<int>(t->getDuration());
        const QFontMetrics fmA(m_pArtist->font());
        m_pArtist->setText(fmA.elidedText(QStringLiteral("%1 · %2:%3")
                                                  .arg(t->getArtist())
                                                  .arg(secs / 60)
                                                  .arg(secs % 60, 2, 10, QChar('0')),
                Qt::ElideRight,
                340));
    } else {
        m_pArtist->setText(QString());
    }
    setWindowTitle(mondj::texte("Editor — %1 — %2").arg(m_pDeckTag->text(), t ? t->getTitle() : QString()));
    {
        // toujours a jour (apres Undo / Redo aussi), sauf pendant qu'on y tape
        QLineEdit* pEdit = m_pBpm->findChild<QLineEdit*>();
        if (!(m_pBpm->hasFocus() && pEdit && pEdit->isModified())) {
            m_updating = true;
            m_pBpm->setValue(m_pSession->bpm());
            m_updating = false;
        }
    }
    m_tickBeats = m_pSession->beats();
    {
        mondj::SectionControl* c = m_pSession->sections();
        m_tickData = c ? c->data() : mondj::SectionData();
        // les copies lourdes (grilles enregistrees) ne servent pas a l'affichage
        m_tickData.gridBase.clear();
        m_tickData.gridOrig.clear();
    }
    m_tickDowns = downbeatsOf(m_tickData, m_tickBeats);
    m_tickDirty = true;
    m_markers = collectMarkers(m_pSession);
    m_pView->setMarkers(m_markers);
    if (m_sel.valid() && !findMarker(m_markers, m_sel)) {
        m_sel = MondjSelection();
    }
    m_pView->setSelection(m_sel);
    updateList();
    updateInspector();
    m_pUndo->setEnabled(m_pSession->canUndo());
    m_pRedo->setEnabled(m_pSession->canRedo());
    m_pUndo->setToolTip(m_pSession->canUndo() ? mondj::texte("Undo: %1").arg(m_pSession->nextUndo()) : QString());
    m_pRedo->setToolTip(m_pSession->canRedo() ? mondj::texte("Redo: %1").arg(m_pSession->nextRedo()) : QString());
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
            return m.kind == MondjMarker::Downbeat;
        }
        return true;
    };
    const std::vector<double> beats = m_pSession->beats();
    mondj::SectionControl* c = m_pSession->sections();
    const mondj::SectionData d = c ? c->data() : mondj::SectionData();
    const std::vector<double> downs = downbeatsOf(d, beats);
    int shown = 0;
    for (const auto& m : m_markers) {
        if (!pass(m)) {
            continue;
        }
        ++shown;
        auto* it = new QTreeWidgetItem(m_pList);
        it->setIcon(0, swatch(m.color));
        it->setText(0, m.type);
        it->setForeground(0, QColor("#a4a7b0"));
        it->setText(1, m.name);
        it->setText(2, barBeat(beats, downs, m.t).section(QLatin1Char('.'), 0, 0));
        it->setForeground(2, QColor("#8b8e97"));
        it->setToolTip(1, QStringLiteral("%1 · %2").arg(m.name, fmtTime(m.t)));
        it->setData(0, Qt::UserRole, m.kind);
        it->setData(0, Qt::UserRole + 1, m.idx);
        it->setData(0, Qt::UserRole + 2, m.sub);
        if (findMarker(m_markers, m_sel) == &m) {
            it->setSelected(true);
            m_pList->scrollToItem(it);
        }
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
        m_pSelTag->setStyleSheet(QStringLiteral("background-color: #26272c; border-radius: 2px;"));
        m_pSelName->setText(mondj::texte("Choose a marker"));
        m_pSelWhere->setText(QString());
        m_pName->setText(QString());
        m_updating = was;
        return;
    }
    const std::vector<double> beats = m_pSession->beats();
    mondj::SectionControl* c = m_pSession->sections();
    const mondj::SectionData d = c ? c->data() : mondj::SectionData();
    m_pSelTag->setStyleSheet(QStringLiteral("background-color: %1; border-radius: 2px;").arg(m->color.name()));
    m_pSelName->setText(m->type + QStringLiteral(" · ") + m->name);
    m_pSelWhere->setText(QStringLiteral("bar %1 · %2").arg(barBeat(beats, downbeatsOf(d, beats), m->t), fmtTime(m->t)));
    const bool cue = m->kind == MondjMarker::HotCue || m->kind == MondjMarker::Loop;
    if (cue) {
        m_pType->addItems({QStringLiteral("Hot Cue"), QStringLiteral("Saved Loop"), QStringLiteral("Active Loop")});
        m_pType->setCurrentIndex(m->kind == MondjMarker::HotCue ? 0 : (m->active ? 2 : 1));
    } else if (m->kind == MondjMarker::Section) {
        addSectionTypes(m_pType);
        const auto& s = d.sections[static_cast<size_t>(std::clamp(m->idx, 0, static_cast<int>(d.sections.size()) - 1))];
        m_pType->setCurrentText(QString::fromStdString(s.label));
    } else {
        m_pType->addItem(m->type);
    }
    m_pType->setEnabled(cue || m->kind == MondjMarker::Section);
    m_pName->setEnabled(cue);
    TrackPointer t = m_pSession->track();
    CuePointer pCue = (cue && t) ? t->findHotcueByIndex(m->idx) : CuePointer();
    m_pName->setText(pCue ? pCue->getLabel() : QString());
    m_pDelete->setEnabled(true);
    m_updating = was;
}

void WMondjEditor::moveSelectedTo(double sec) {
    const MondjMarker* m = findMarker(m_markers, m_sel);
    if (!m) {
        return;
    }
    if ((m->kind == MondjMarker::Section || m->kind == MondjMarker::Downbeat ||
                m->kind == MondjMarker::Phrase) &&
            bloqueEnRestructure()) {
        return;
    }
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
    case MondjMarker::Downbeat:
        m_pSession->moveDownbeat(m->idx, sec);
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
        moveSelectedTo(m->t + v);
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
    const bool zone = m_pView->hasRange();
    const double za = m_pView->rangeStart();
    const double zb = m_pView->rangeEnd();
    // avec une zone choisie, on part de son debut ; sinon de la tete de lecture
    const double t = zone ? za : m_pView->snapTime(head);
    const double beat = m_pSession->bpm() > 0.0 ? 60.0 / m_pSession->bpm() : 0.5;
    MondjSelection s;
    QString err;
    switch (what) {
    case 0: {
        const int h = m_pSession->addHotCue(t);
        if (h >= 0) {
            s.kind = MondjMarker::HotCue;
            s.idx = h;
        } else {
            err = mondj::texte("All 8 Hot Cues (A to H) are already used");
        }
        break;
    }
    case 1:
    case 5: {
        const int h = m_pSession->addLoop(t, zone ? zb - za : 4.0 * beat, what == 5);
        if (h >= 0) {
            s.kind = MondjMarker::Loop;
            s.idx = h;
        } else {
            err = mondj::texte("All 8 Hot Cues (A to H) are already used");
        }
        break;
    }
    case 2: {
        err = zone ? m_pSession->addSectionRange(za, zb, label) : m_pSession->addSection(t, label);
        if (err.isEmpty()) {
            mondj::SectionControl* c = m_pSession->sections();
            if (c) {
                const int idx = c->data().sectionAt(t + 0.02);
                if (idx >= 0) {
                    s.kind = MondjMarker::Section;
                    s.idx = idx;
                }
            }
        }
        break;
    }
    case 3:
        m_pSession->addPhrase(t);
        break;
    case 4:
        m_pSession->addDownbeat(head); // un downbeat se pose sur le vrai temps entendu
        break;
    default:
        break;
    }
    if (!err.isEmpty()) {
        m_pView->flash(err);
        return;
    }
    if (zone) {
        m_pView->clearRange();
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

bool WMondjEditor::eventFilter(QObject* pObj, QEvent* e) {
    if (pObj == m_pBpm) {
        if (e->type() == QEvent::Wheel) {
            return true; // la molette ne change pas le BPM
        }
        if (e->type() == QEvent::KeyPress) {
            auto* k = static_cast<QKeyEvent*>(e);
            switch (k->key()) {
            case Qt::Key_Up:
            case Qt::Key_Down:
            case Qt::Key_PageUp:
            case Qt::Key_PageDown:
            case Qt::Key_Escape:
            case Qt::Key_Space: {
                // ces touches sont celles de l'editeur, pas de la case
                QLineEdit* pEdit = m_pBpm->findChild<QLineEdit*>();
                if (pEdit) {
                    pEdit->setModified(false);
                }
                m_updating = true;
                m_pBpm->setValue(m_pSession->bpm());
                m_updating = false;
                m_pBpm->clearFocus();
                setFocus();
                keyPressEvent(k);
                return true;
            }
            default:
                break;
            }
        }
    }
    return QWidget::eventFilter(pObj, e);
}

void WMondjEditor::keyPressEvent(QKeyEvent* e) {
    const bool shift = e->modifiers().testFlag(Qt::ShiftModifier);
    const bool ctrl = e->modifiers().testFlag(Qt::ControlModifier);
    switch (e->key()) {
    case Qt::Key_Space:
        m_pPrevPlay->set(m_pPrevPlay->get() > 0.0 ? 0.0 : 1.0);
        break;
    case Qt::Key_Left:
    case Qt::Key_Right: {
        const double dir = e->key() == Qt::Key_Left ? -1.0 : 1.0;
        if (ctrl) {
            if (!bloqueEnRestructure()) {
                m_pSession->slip(dir * (shift ? 0.010 : 0.001));
            }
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
        if (!bloqueEnRestructure()) {
            m_pSession->addDownbeat(playheadSec());
        }
        break;
    case Qt::Key_Delete:
    case Qt::Key_Backspace:
        if (m_pDelete->isEnabled() && m_sel.valid()) {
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
        m_pView->zoomSteps(1.0);
        break;
    case Qt::Key_Minus:
        m_pView->zoomSteps(-1.0);
        break;
    case Qt::Key_Escape:
        if (m_pView->hasRange()) {
            m_pView->clearRange(); // Echap retire d'abord la zone choisie
        } else {
            close();
        }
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

bool WMondjEditor::bloqueEnRestructure() {
    if (!m_pView || !m_pView->restructuredActive()) {
        return false;
    }
    m_pView->flash(QStringLiteral("Switch to Original to edit this"));
    return true;
}

void WMondjEditor::closeEvent(QCloseEvent* e) {
    m_pPrevPlay->set(0.0);
    m_pPrevEject->set(1.0);
    m_pPrevEject->set(0.0);
    e->accept();
}
