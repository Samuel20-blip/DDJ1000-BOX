#include "mondj/gridedit.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QHash>
#include <QVector>
#include <algorithm>
#include <cmath>
#include <utility>

#include "mixer/playerinfo.h"
#include "mixer/playermanager.h"
#include "mondj/sectioncontrol.h"
#include "mondj/services.h"
#include "moc_gridedit.cpp"
#include "track/cue.h"
#include "track/track.h"
#include "util/color/predefinedcolorpalettes.h"

namespace mondj {

namespace {

QHash<QString, EditSession*>& registry() {
    static QHash<QString, EditSession*> r;
    return r;
}

constexpr int kMaxHistory = 200;
constexpr int kHotcueCount = 8;

} // namespace

EditSession::EditSession(const QString& group, QObject* pParent)
        : QObject(pParent),
          m_group(group) {
    registry().insert(group, this);
}

EditSession* EditSession::forGroup(const QString& group) {
    EditSession* p = registry().value(group, nullptr);
    if (!p) {
        p = new EditSession(group, qApp);
    }
    return p;
}

TrackPointer EditSession::track() const {
    return PlayerInfo::instance().getTrackInfo(m_group);
}

SectionControl* EditSession::sections() const {
    return SectionControl::forGroup(m_group);
}

bool EditSession::valid() const {
    TrackPointer t = track();
    return t && t->getBeats() && sampleRate() > 0.0;
}

double EditSession::sampleRate() const {
    TrackPointer t = track();
    if (!t) {
        return 0.0;
    }
    const auto sr = t->getSampleRate();
    return sr.isValid() ? static_cast<double>(sr.value()) : 44100.0;
}

double EditSession::durationSec() const {
    TrackPointer t = track();
    return t ? t->getDuration() : 0.0;
}

// ------------------------------------------------------------------ grille
std::vector<double> EditSession::beats() const {
    std::vector<double> out;
    TrackPointer t = track();
    if (!t) {
        return out;
    }
    const mixxx::BeatsPointer pBeats = t->getBeats();
    const double sr = sampleRate();
    if (!pBeats || sr <= 0.0) {
        return out;
    }
    const double endFrame = (durationSec() + 1.0) * sr;
    auto it = pBeats->iteratorFrom(mixxx::audio::kStartFramePos);
    for (int n = 0; n < 60000 && it != pBeats->cend(); ++n, ++it) {
        const double f = (*it).value();
        if (f > endFrame) {
            break;
        }
        if (f >= 0.0) {
            out.push_back(f / sr);
        }
    }
    return out;
}

std::vector<double> EditSession::anchors() const {
    SectionControl* c = sections();
    return c ? c->data().anchors : std::vector<double>();
}

double EditSession::bpm() const {
    TrackPointer t = track();
    return t ? t->getBpm() : 0.0;
}

int EditSession::nearestBeat(const std::vector<double>& b, double sec) const {
    if (b.empty()) {
        return -1;
    }
    auto it = std::lower_bound(b.begin(), b.end(), sec);
    if (it == b.end()) {
        return static_cast<int>(b.size()) - 1;
    }
    if (it == b.begin()) {
        return 0;
    }
    const auto prev = it - 1;
    return static_cast<int>((sec - *prev <= *it - sec) ? prev - b.begin() : it - b.begin());
}

bool EditSession::setGrid(const mixxx::BeatsPointer& pBeats) {
    TrackPointer t = track();
    if (!t || !pBeats) {
        return false;
    }
    const bool locked = t->isBpmLocked();
    if (locked) {
        t->setBpmLocked(false);
    }
    t->trySetBeats(pBeats);
    if (locked) {
        t->setBpmLocked(true);
    }
    return true;
}

void EditSession::rememberOriginalGrid(SectionData* d) const {
    if (!d || !d->gridOrig.isEmpty()) {
        return;
    }
    TrackPointer t = track();
    const mixxx::BeatsPointer pBeats = t ? t->getBeats() : mixxx::BeatsPointer();
    if (!pBeats) {
        return;
    }
    d->gridOrig = pBeats->toByteArray();
    d->gridOrigVersion = pBeats->getVersion();
    d->gridOrigSubVersion = pBeats->getSubVersion();
}

mixxx::BeatsPointer EditSession::gridFromPositions(const std::vector<double>& secs) const {
    TrackPointer t = track();
    const double sr = sampleRate();
    if (!t || sr <= 0.0 || secs.size() < 2) {
        return mixxx::BeatsPointer();
    }
    QVector<mixxx::audio::FramePos> frames;
    frames.reserve(static_cast<int>(secs.size()));
    double last = -1.0;
    for (double s : secs) {
        const double f = std::round(s * sr);
        if (f < 0.0 || f <= last) {
            continue; // garde des positions strictement croissantes
        }
        frames.append(mixxx::audio::FramePos(f));
        last = f;
    }
    if (frames.size() < 2) {
        return mixxx::BeatsPointer();
    }
    const mixxx::BeatsPointer pOld = t->getBeats();
    return mixxx::Beats::fromBeatPositions(
            mixxx::audio::SampleRate(static_cast<mixxx::audio::SampleRate::value_t>(sr)),
            frames,
            pOld ? pOld->getSubVersion() : QString());
}

// Les ancres epinglent un temps de la grille a une position ; entre deux ancres, le
// decalage est reparti regulierement ; avant la premiere et apres la derniere, il reste
// constant.
mixxx::BeatsPointer EditSession::rebuildWithAnchors(
        const std::vector<double>& anchorTimes, int movedIndex, double movedFrom, bool respace) const {
    const std::vector<double> b = beats();
    if (b.size() < 2) {
        return mixxx::BeatsPointer();
    }
    std::vector<std::pair<int, double>> pins;
    for (size_t i = 0; i < anchorTimes.size(); ++i) {
        // une ancre deplacee garde « son » temps (celui ou elle etait avant)
        const double from = static_cast<int>(i) == movedIndex ? movedFrom : anchorTimes[i];
        const int k = nearestBeat(b, from);
        if (k >= 0) {
            pins.emplace_back(k, anchorTimes[i]);
        }
    }
    std::sort(pins.begin(), pins.end());
    pins.erase(std::unique(pins.begin(), pins.end(),
                       [](const auto& x, const auto& y) { return x.first == y.first; }),
            pins.end());
    std::vector<double> out = b;
    if (!pins.empty()) {
        for (size_t i = 0; i < out.size(); ++i) {
            const int k = static_cast<int>(i);
            double delta = 0.0;
            if (k <= pins.front().first) {
                delta = pins.front().second - b[static_cast<size_t>(pins.front().first)];
            } else if (k >= pins.back().first) {
                delta = pins.back().second - b[static_cast<size_t>(pins.back().first)];
            } else {
                for (size_t p = 0; p + 1 < pins.size(); ++p) {
                    const int a = pins[p].first;
                    const int z = pins[p + 1].first;
                    if (k >= a && k <= z && respace) {
                        // temps repartis regulierement entre les deux ancres
                        const double u = z > a ? static_cast<double>(k - a) / (z - a) : 0.0;
                        delta = pins[p].second + (pins[p + 1].second - pins[p].second) * u - b[i];
                        break;
                    }
                    if (k >= a && k <= z) {
                        const double da = pins[p].second - b[static_cast<size_t>(a)];
                        const double dz = pins[p + 1].second - b[static_cast<size_t>(z)];
                        const double u = z > a ? static_cast<double>(k - a) / (z - a) : 0.0;
                        delta = da + (dz - da) * u;
                        break;
                    }
                }
            }
            out[i] = b[i] + delta;
        }
    }
    for (size_t i = 1; i < out.size(); ++i) {
        if (out[i] <= out[i - 1] + 0.05) {
            return mixxx::BeatsPointer(); // ancres croisees : refuse
        }
    }
    return gridFromPositions(out);
}

template<typename F>
void EditSession::followGrid(F f, bool cuesFollow, SectionData d, std::vector<double> forcedDowns) {
    const std::vector<double> nb = beats();
    auto snapBeat = [&](double t) {
        const int k = nearestBeat(nb, t);
        return k >= 0 ? nb[static_cast<size_t>(k)] : t;
    };
    if (d.valid) {
        std::vector<double> downs;
        if (!forcedDowns.empty()) {
            downs = std::move(forcedDowns);
        } else {
            for (double x : d.downbeats) {
                downs.push_back(snapBeat(f(x)));
            }
        }
        std::sort(downs.begin(), downs.end());
        downs.erase(std::unique(downs.begin(), downs.end(),
                            [](double a, double b) { return std::abs(a - b) < 0.002; }),
                downs.end());
        auto snapDown = [&](double t) {
            if (downs.empty()) {
                return t;
            }
            const int k = nearestBeat(downs, t);
            return downs[static_cast<size_t>(k)];
        };
        for (size_t i = 0; i < d.sections.size(); ++i) {
            auto& s = d.sections[i];
            s.startSec = i == 0 ? std::max(0.0, f(s.startSec)) : snapDown(f(s.startSec));
            s.endSec = i + 1 == d.sections.size() ? f(s.endSec) : snapDown(f(s.endSec));
            for (double& p : s.phrases) {
                p = snapDown(f(p));
            }
        }
        for (size_t i = 1; i < d.sections.size(); ++i) {
            d.sections[i].startSec = d.sections[i - 1].endSec;
        }
        d.beats = nb;
        d.downbeats = downs;
        SectionControl::normalizeData(&d);
        applySections(d);
    }
    if (!cuesFollow) {
        return;
    }
    TrackPointer t = track();
    const double sr = sampleRate();
    if (!t || sr <= 0.0) {
        return;
    }
    for (const CuePointer& pCue : t->getCuePoints()) {
        if (!pCue) {
            continue;
        }
        const auto type = pCue->getType();
        if (type != mixxx::CueType::HotCue && type != mixxx::CueType::Loop) {
            continue;
        }
        const auto pos = pCue->getStartAndEndPosition();
        if (!pos.startPosition.isValid()) {
            continue;
        }
        const auto start = mixxx::audio::FramePos(std::round(f(pos.startPosition.value() / sr) * sr));
        const auto end = pos.endPosition.isValid()
                ? mixxx::audio::FramePos(std::round(f(pos.endPosition.value() / sr) * sr))
                : mixxx::audio::kInvalidFramePos;
        pCue->setStartAndEndPosition(start, end);
    }
    const auto main = t->getMainCuePosition();
    if (main.isValid()) {
        t->setMainCuePosition(mixxx::audio::FramePos(std::round(f(main.value() / sr) * sr)));
    }
}

void EditSession::applySections(SectionData d) {
    SectionControl* c = sections();
    if (c && c->hasTrack() && d.valid) {
        c->applyEdit(d);
    }
}

void EditSession::slipImpl(double sec, bool cuesFollow) {
    TrackPointer t = track();
    const double sr = sampleRate();
    if (!t || !t->getBeats() || sr <= 0.0 || std::abs(sec) < 1e-6) {
        return;
    }
    SectionControl* c = sections();
    SectionData d = c ? c->data() : SectionData();
    rememberOriginalGrid(&d);
    const auto r = t->getBeats()->tryTranslate(std::round(sec * sr));
    if (!r || !*r) {
        return;
    }
    setGrid(*r);
    for (double& a : d.anchors) {
        a += sec;
    }
    followGrid([sec](double x) { return x + sec; }, cuesFollow, d);
    emit changed();
}

void EditSession::slip(double sec, bool cuesFollow) {
    begin(QStringLiteral("Slip %1 ms").arg(sec * 1000.0, 0, 'f', 0));
    slipImpl(sec, cuesFollow);
}

void EditSession::jogSlip(double sec, bool cuesFollow) {
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (now - m_lastJogMs > 1500 || m_undo.empty()) {
        begin(QStringLiteral("Slip (SHIFT + jog)"));
    }
    m_lastJogMs = now;
    slipImpl(sec, cuesFollow);
}

void EditSession::setBpm(double newBpm) {
    TrackPointer t = track();
    const double sr = sampleRate();
    if (!t || !t->getBeats() || sr <= 0.0 || newBpm < 20.0 || newBpm > 400.0) {
        return;
    }
    begin(QStringLiteral("BPM %1").arg(newBpm, 0, 'f', 2));
    SectionControl* c = sections();
    SectionData d = c ? c->data() : SectionData();
    rememberOriginalGrid(&d);
    const std::vector<double> b = beats();
    const double first = b.empty() ? 0.0 : b.front();
    const auto pNew = mixxx::Beats::fromConstTempo(
            mixxx::audio::SampleRate(static_cast<mixxx::audio::SampleRate::value_t>(sr)),
            mixxx::audio::FramePos(std::round(first * sr)),
            mixxx::Bpm(newBpm),
            t->getBeats()->getSubVersion());
    if (!pNew) {
        return;
    }
    setGrid(pNew);
    d.anchors.clear();
    followGrid([](double x) { return x; }, false, d);
    emit changed();
}

void EditSession::scaleBpm(double factor) {
    const double now = bpm();
    if (now > 0.0) {
        setBpm(now * factor);
    }
}

void EditSession::setDownbeat(double sec, bool cuesFollow) {
    TrackPointer t = track();
    const double sr = sampleRate();
    const std::vector<double> old = beats();
    if (!t || old.empty() || sr <= 0.0) {
        return;
    }
    begin(QStringLiteral("Set Downbeat"));
    SectionControl* c = sections();
    SectionData d = c ? c->data() : SectionData();
    rememberOriginalGrid(&d);
    const int k = nearestBeat(old, sec);
    const double delta = sec - old[static_cast<size_t>(k)];
    if (std::abs(delta) > 0.0005) {
        if (d.anchors.empty()) {
            const auto r = t->getBeats()->tryTranslate(std::round(delta * sr));
            if (r && *r) {
                setGrid(*r);
            }
        } else {
            std::vector<double> an = d.anchors;
            an.push_back(sec);
            const auto p = rebuildWithAnchors(an);
            if (p) {
                setGrid(p);
                d.anchors = an;
            }
        }
    }
    const std::vector<double> nb = beats();
    const int kk = nearestBeat(nb, sec);
    std::vector<double> downs;
    for (int i = kk % 4; i >= 0 && i < static_cast<int>(nb.size()); i += 4) {
        downs.push_back(nb[static_cast<size_t>(i)]);
    }
    const bool shifted = d.anchors.empty() && std::abs(delta) > 0.0005;
    followGrid([shifted, delta](double x) { return shifted ? x + delta : x; },
            cuesFollow && shifted,
            d,
            downs);
    emit changed();
}

void EditSession::addAnchor(double sec) {
    SectionControl* c = sections();
    SectionData d = c ? c->data() : SectionData();
    std::vector<double> an = d.anchors;
    an.push_back(sec);
    begin(QStringLiteral("+ Anchor"));
    rememberOriginalGrid(&d);
    const auto p = rebuildWithAnchors(an);
    if (!p) {
        return;
    }
    setGrid(p);
    std::sort(an.begin(), an.end());
    d.anchors = an;
    followGrid([](double x) { return x; }, false, d);
    emit changed();
}

void EditSession::moveAnchor(int index, double sec) {
    SectionControl* c = sections();
    SectionData d = c ? c->data() : SectionData();
    if (index < 0 || index >= static_cast<int>(d.anchors.size())) {
        return;
    }
    std::vector<double> an = d.anchors;
    an[static_cast<size_t>(index)] = sec;
    begin(QStringLiteral("Anchor déplacée"));
    const auto p = rebuildWithAnchors(an, index, d.anchors[static_cast<size_t>(index)]);
    if (!p) {
        return;
    }
    setGrid(p);
    d.anchors = an;
    followGrid([](double x) { return x; }, false, d);
    emit changed();
}

void EditSession::removeAnchor(int index) {
    SectionControl* c = sections();
    SectionData d = c ? c->data() : SectionData();
    if (index < 0 || index >= static_cast<int>(d.anchors.size())) {
        return;
    }
    begin(QStringLiteral("Anchor supprimée"));
    std::vector<double> an = d.anchors;
    an.erase(an.begin() + index);
    // sans cette ancre, son temps reprend la place que lui donnent ses voisines
    const auto p = an.empty() ? mixxx::BeatsPointer() : rebuildWithAnchors(an, -1, 0.0, true);
    if (p) {
        setGrid(p);
    }
    d.anchors = an;
    followGrid([](double x) { return x; }, false, d);
    emit changed();
}

// ------------------------------------------------------------------ hot cues
int EditSession::addHotCue(double sec, int index) {
    TrackPointer t = track();
    const double sr = sampleRate();
    if (!t || sr <= 0.0) {
        return -1;
    }
    for (int i = 0; i < kHotcueCount; ++i) {
        if (index >= 0 && i != index) {
            continue;
        }
        if (!t->findHotcueByIndex(i)) {
            begin(QStringLiteral("Hot Cue %1 ajouté").arg(QChar(static_cast<char16_t>(u'A' + i))));
            t->createAndAddCue(mixxx::CueType::HotCue,
                    i,
                    mixxx::audio::FramePos(std::round(sec * sr)),
                    mixxx::audio::kInvalidFramePos,
                    mixxx::PredefinedColorPalettes::kDefaultCueColor);
            emit changed();
            return i;
        }
    }
    return -1;
}

int EditSession::addLoop(double sec, double lengthSec) {
    TrackPointer t = track();
    const double sr = sampleRate();
    if (!t || sr <= 0.0 || lengthSec <= 0.0) {
        return -1;
    }
    for (int i = 0; i < kHotcueCount; ++i) {
        if (!t->findHotcueByIndex(i)) {
            begin(QStringLiteral("Loop %1 ajoutée").arg(QChar(static_cast<char16_t>(u'A' + i))));
            t->createAndAddCue(mixxx::CueType::Loop,
                    i,
                    mixxx::audio::FramePos(std::round(sec * sr)),
                    mixxx::audio::FramePos(std::round((sec + lengthSec) * sr)),
                    mixxx::RgbColor(0x33d14a));
            emit changed();
            return i;
        }
    }
    return -1;
}

void EditSession::moveCue(int hotcue, double sec) {
    TrackPointer t = track();
    const double sr = sampleRate();
    CuePointer pCue = t ? t->findHotcueByIndex(hotcue) : CuePointer();
    if (!pCue || sr <= 0.0) {
        return;
    }
    begin(QStringLiteral("Hot Cue %1 déplacé").arg(QChar(static_cast<char16_t>(u'A' + hotcue))));
    const auto pos = pCue->getStartAndEndPosition();
    const auto start = mixxx::audio::FramePos(std::round(sec * sr));
    auto end = mixxx::audio::kInvalidFramePos;
    if (pos.endPosition.isValid() && pos.startPosition.isValid()) {
        end = mixxx::audio::FramePos(start.value() + (pos.endPosition.value() - pos.startPosition.value()));
    }
    pCue->setStartAndEndPosition(start, end);
    emit changed();
}

void EditSession::setCueLabel(int hotcue, const QString& label) {
    TrackPointer t = track();
    CuePointer pCue = t ? t->findHotcueByIndex(hotcue) : CuePointer();
    if (!pCue || pCue->getLabel() == label) {
        return;
    }
    begin(QStringLiteral("Hot Cue %1 renommé").arg(QChar(static_cast<char16_t>(u'A' + hotcue))));
    pCue->setLabel(label);
    emit changed();
}

void EditSession::setCueColor(int hotcue, quint32 rgb) {
    TrackPointer t = track();
    CuePointer pCue = t ? t->findHotcueByIndex(hotcue) : CuePointer();
    if (!pCue) {
        return;
    }
    begin(QStringLiteral("Couleur du Hot Cue %1").arg(QChar(static_cast<char16_t>(u'A' + hotcue))));
    pCue->setColor(mixxx::RgbColor(rgb & 0xffffff));
    emit changed();
}

void EditSession::deleteCue(int hotcue) {
    TrackPointer t = track();
    CuePointer pCue = t ? t->findHotcueByIndex(hotcue) : CuePointer();
    if (!pCue) {
        return;
    }
    begin(QStringLiteral("Hot Cue %1 supprimé").arg(QChar(static_cast<char16_t>(u'A' + hotcue))));
    t->removeCue(pCue);
    emit changed();
}

void EditSession::setCueType(int hotcue, bool loop, double lengthSec) {
    TrackPointer t = track();
    const double sr = sampleRate();
    CuePointer pCue = t ? t->findHotcueByIndex(hotcue) : CuePointer();
    if (!pCue || sr <= 0.0) {
        return;
    }
    const bool isLoop = pCue->getType() == mixxx::CueType::Loop;
    if (isLoop == loop) {
        return;
    }
    begin(QStringLiteral("%1 → %2")
                    .arg(QChar(static_cast<char16_t>(u'A' + hotcue)))
                    .arg(loop ? QStringLiteral("Loop") : QStringLiteral("Hot Cue")));
    const auto start = pCue->getPosition();
    const auto color = pCue->getColor();
    const QString label = pCue->getLabel();
    t->removeCue(pCue);
    CuePointer pNew = t->createAndAddCue(loop ? mixxx::CueType::Loop : mixxx::CueType::HotCue,
            hotcue,
            start,
            loop ? mixxx::audio::FramePos(std::round(start.value() + lengthSec * sr))
                 : mixxx::audio::kInvalidFramePos,
            color);
    if (pNew && !label.isEmpty()) {
        pNew->setLabel(label);
    }
    emit changed();
}

// ------------------------------------------------------------------ sections
void EditSession::moveSectionStart(int index, double sec) {
    SectionControl* c = sections();
    if (!c || !c->data().valid) {
        return;
    }
    SectionData d = c->data();
    if (index < 0 || index >= static_cast<int>(d.sections.size())) {
        return;
    }
    auto& s = d.sections[static_cast<size_t>(index)];
    if (sec >= s.endSec - 0.1) {
        return;
    }
    if (index > 0) {
        auto& prev = d.sections[static_cast<size_t>(index - 1)];
        if (sec <= prev.startSec + 0.1) {
            return;
        }
        prev.endSec = sec;
    } else if (sec < 0.0) {
        return;
    }
    begin(QStringLiteral("Début de %1 déplacé").arg(QString::fromStdString(s.label)));
    s.startSec = sec;
    SectionControl::normalizeData(&d);
    applySections(d);
    emit changed();
}

void EditSession::setSectionType(int index, const QString& label) {
    SectionControl* c = sections();
    if (!c || !c->data().valid) {
        return;
    }
    SectionData d = c->data();
    if (index < 0 || index >= static_cast<int>(d.sections.size())) {
        return;
    }
    begin(QStringLiteral("Section → %1").arg(label));
    d.sections[static_cast<size_t>(index)].label = label.toStdString();
    SectionControl::normalizeData(&d);
    applySections(d);
    emit changed();
}

void EditSession::addSection(double sec, const QString& label) {
    SectionControl* c = sections();
    if (!c || !c->data().valid) {
        return;
    }
    SectionData d = c->data();
    const int idx = d.sectionAt(sec);
    if (idx < 0) {
        return;
    }
    Section first = d.sections[static_cast<size_t>(idx)];
    if (sec <= first.startSec + 0.1 || sec >= first.endSec - 0.1) {
        return;
    }
    begin(QStringLiteral("Section %1 ajoutée").arg(label));
    Section second = first;
    first.endSec = sec;
    second.startSec = sec;
    second.label = label.toStdString();
    d.sections[static_cast<size_t>(idx)] = first;
    d.sections.insert(d.sections.begin() + idx + 1, second);
    SectionControl::normalizeData(&d);
    applySections(d);
    emit changed();
}

void EditSession::deleteSection(int index) {
    SectionControl* c = sections();
    if (!c || !c->data().valid) {
        return;
    }
    SectionData d = c->data();
    if (d.sections.size() < 2 || index < 0 || index >= static_cast<int>(d.sections.size())) {
        return;
    }
    begin(QStringLiteral("Section %1 supprimée")
                    .arg(QString::fromStdString(d.sections[static_cast<size_t>(index)].label)));
    if (index > 0) {
        d.sections[static_cast<size_t>(index - 1)].endSec = d.sections[static_cast<size_t>(index)].endSec;
    } else {
        d.sections[1].startSec = d.sections[0].startSec;
    }
    d.sections.erase(d.sections.begin() + index);
    SectionControl::normalizeData(&d);
    applySections(d);
    emit changed();
}

void EditSession::addPhrase(double sec) {
    SectionControl* c = sections();
    if (!c || !c->data().valid) {
        return;
    }
    SectionData d = c->data();
    const int idx = d.sectionAt(sec);
    if (idx < 0) {
        return;
    }
    auto& s = d.sections[static_cast<size_t>(idx)];
    if (sec <= s.startSec + 0.1 || sec >= s.endSec - 0.1) {
        return;
    }
    begin(QStringLiteral("Phrase ajoutée"));
    s.phrases.push_back(sec);
    SectionControl::normalizeData(&d);
    applySections(d);
    emit changed();
}

void EditSession::movePhrase(int section, int phrase, double sec) {
    SectionControl* c = sections();
    if (!c || !c->data().valid) {
        return;
    }
    SectionData d = c->data();
    if (section < 0 || section >= static_cast<int>(d.sections.size())) {
        return;
    }
    auto& s = d.sections[static_cast<size_t>(section)];
    if (phrase < 0 || phrase >= static_cast<int>(s.phrases.size()) ||
            sec <= s.startSec + 0.1 || sec >= s.endSec - 0.1) {
        return;
    }
    begin(QStringLiteral("Phrase déplacée"));
    s.phrases[static_cast<size_t>(phrase)] = sec;
    SectionControl::normalizeData(&d);
    applySections(d);
    emit changed();
}

void EditSession::deletePhrase(int section, int phrase) {
    SectionControl* c = sections();
    if (!c || !c->data().valid) {
        return;
    }
    SectionData d = c->data();
    if (section < 0 || section >= static_cast<int>(d.sections.size())) {
        return;
    }
    auto& s = d.sections[static_cast<size_t>(section)];
    if (phrase < 0 || phrase >= static_cast<int>(s.phrases.size())) {
        return;
    }
    begin(QStringLiteral("Phrase supprimée"));
    s.phrases.erase(s.phrases.begin() + phrase);
    SectionControl::normalizeData(&d);
    applySections(d);
    emit changed();
}

// ------------------------------------------------------------------ historique
EditSession::Snapshot EditSession::capture(const QString& what) const {
    Snapshot s;
    s.what = what;
    TrackPointer t = track();
    if (!t) {
        return s;
    }
    s.location = t->getLocation();
    s.beats = t->getBeats();
    const double sr = sampleRate();
    for (const CuePointer& pCue : t->getCuePoints()) {
        if (!pCue) {
            continue;
        }
        const auto type = pCue->getType();
        if (type != mixxx::CueType::HotCue && type != mixxx::CueType::Loop) {
            continue;
        }
        CueState c;
        c.type = static_cast<int>(type);
        c.hotcue = pCue->getHotCue();
        const auto pos = pCue->getStartAndEndPosition();
        c.start = pos.startPosition.isValid() ? pos.startPosition.value() / sr : -1.0;
        c.end = pos.endPosition.isValid() ? pos.endPosition.value() / sr : -1.0;
        c.label = pCue->getLabel();
        c.color = static_cast<quint32>(pCue->getColor());
        s.cues.push_back(c);
    }
    const auto main = t->getMainCuePosition();
    s.mainCue = main.isValid() ? main.value() / sr : -1.0;
    SectionControl* c = sections();
    if (c) {
        s.data = c->data();
    }
    return s;
}

void EditSession::restore(const Snapshot& s) {
    TrackPointer t = track();
    if (!t || t->getLocation() != s.location) {
        return;
    }
    const double sr = sampleRate();
    if (s.beats) {
        setGrid(s.beats);
    }
    t->removeCuesOfType(mixxx::CueType::HotCue);
    t->removeCuesOfType(mixxx::CueType::Loop);
    for (const CueState& c : s.cues) {
        if (c.start < 0.0) {
            continue;
        }
        CuePointer pCue = t->createAndAddCue(static_cast<mixxx::CueType>(c.type),
                c.hotcue,
                mixxx::audio::FramePos(std::round(c.start * sr)),
                c.end >= 0.0 ? mixxx::audio::FramePos(std::round(c.end * sr))
                             : mixxx::audio::kInvalidFramePos,
                mixxx::RgbColor(c.color & 0xffffff));
        if (pCue && !c.label.isEmpty()) {
            pCue->setLabel(c.label);
        }
    }
    if (s.mainCue >= 0.0) {
        t->setMainCuePosition(mixxx::audio::FramePos(std::round(s.mainCue * sr)));
    }
    if (s.data.valid) {
        applySections(s.data);
    }
}

void EditSession::begin(const QString& what) {
    m_undo.push_back(capture(what));
    if (static_cast<int>(m_undo.size()) > kMaxHistory) {
        m_undo.erase(m_undo.begin());
    }
    m_redo.clear();
}

QStringList EditSession::history() const {
    QStringList out;
    TrackPointer t = track();
    const QString loc = t ? t->getLocation() : QString();
    for (auto it = m_undo.rbegin(); it != m_undo.rend(); ++it) {
        if (it->location == loc) {
            out << it->what;
        }
    }
    return out;
}

void EditSession::undo() {
    if (m_undo.empty()) {
        return;
    }
    Snapshot top = m_undo.back();
    m_undo.pop_back();
    m_redo.push_back(capture(top.what));
    restore(top);
    emit changed();
}

void EditSession::redo() {
    if (m_redo.empty()) {
        return;
    }
    Snapshot top = m_redo.back();
    m_redo.pop_back();
    m_undo.push_back(capture(top.what));
    restore(top);
    emit changed();
}

void EditSession::resetToAnalysis() {
    TrackPointer t = track();
    SectionControl* c = sections();
    if (!t || !c) {
        return;
    }
    begin(QStringLiteral("Reset to analysis"));
    const SectionData d = c->data();
    const double sr = sampleRate();
    if (!d.gridOrig.isEmpty() && sr > 0.0) {
        const auto pOrig = mixxx::Beats::fromByteArray(
                mixxx::audio::SampleRate(static_cast<mixxx::audio::SampleRate::value_t>(sr)),
                d.gridOrigVersion,
                d.gridOrigSubVersion,
                d.gridOrig);
        if (pOrig) {
            setGrid(pOrig);
        }
    }
    c->resetToAnalysis();
    emit changed();
}

void EditSession::reanalyze() {
    TrackPointer t = track();
    if (!t) {
        return;
    }
    SectionStore::instance()->forget(t->getLocation());
    // la pre-ecoute recharge la piste : Mixxx lance alors l'analyse de la structure
    if (Services::playerManager) {
        Services::playerManager->slotLoadLocationToPlayer(
                t->getLocation(), QStringLiteral("[PreviewDeck1]"), false);
    }
    emit changed();
}

} // namespace mondj
