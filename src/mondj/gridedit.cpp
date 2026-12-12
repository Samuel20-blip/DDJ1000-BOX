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

namespace mondj {

namespace {

QHash<QString, EditSession*>& registry() {
    static QHash<QString, EditSession*> r;
    return r;
}

constexpr int kMaxHistory = 200;
constexpr int kHotcueCount = 8;

QString cueLetter(int i) {
    return QString(QChar(static_cast<char16_t>(u'A' + std::clamp(i, 0, 25))));
}

// position au meme « numero de temps » (fractionnaire) d'une grille a l'autre
double mapByBeat(const std::vector<double>& o, const std::vector<double>& n, double t) {
    if (o.size() < 2 || n.size() != o.size()) {
        return t;
    }
    if (t <= o.front()) {
        return t + (n.front() - o.front());
    }
    if (t >= o.back()) {
        return t + (n.back() - o.back());
    }
    const auto it = std::upper_bound(o.begin(), o.end(), t);
    const size_t i = static_cast<size_t>(it - o.begin()) - 1;
    const double u = (t - o[i]) / std::max(1e-9, o[i + 1] - o[i]);
    return n[i] + u * (n[i + 1] - n[i]);
}

} // namespace

quint32 hotcueColor(int index) {
    // A rouge, B orange, C jaune, D vert, E cyan, F bleu, G violet, H rose (pads du DDJ)
    static const quint32 kColors[8] = {
            0xff3b30, 0xff8a1f, 0xffee00, 0x30d158, 0x22d3ee, 0x2a3cff, 0x9b5cff, 0xff4fb8};
    return kColors[((index % 8) + 8) % 8];
}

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

SectionData EditSession::currentData() const {
    SectionControl* c = sections();
    return c ? c->data() : SectionData();
}

void EditSession::storeData(const SectionData& d) {
    SectionControl* c = sections();
    if (c && c->hasTrack()) {
        c->applyEdit(d);
    }
}

// ------------------------------------------------------------------ grille
std::vector<double> EditSession::beatsOf(const mixxx::BeatsPointer& pBeats) const {
    std::vector<double> out;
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

std::vector<double> EditSession::beats() const {
    TrackPointer t = track();
    return t ? beatsOf(t->getBeats()) : std::vector<double>();
}

std::vector<double> EditSession::downbeatMarkers() const {
    return currentData().anchors;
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

mixxx::BeatsPointer EditSession::baseGrid(const SectionData& d) const {
    const double sr = sampleRate();
    if (d.gridBase.isEmpty() || sr <= 0.0) {
        TrackPointer t = track();
        return t ? t->getBeats() : mixxx::BeatsPointer();
    }
    return mixxx::Beats::fromByteArray(
            mixxx::audio::SampleRate(static_cast<mixxx::audio::SampleRate::value_t>(sr)),
            d.gridBaseVersion,
            d.gridBaseSubVersion,
            d.gridBase);
}

void EditSession::setBase(SectionData* d, const mixxx::BeatsPointer& pBase) const {
    if (!d) {
        return;
    }
    if (!pBase) {
        d->gridBase.clear();
        d->gridBaseVersion.clear();
        d->gridBaseSubVersion.clear();
        return;
    }
    d->gridBase = pBase->toByteArray();
    d->gridBaseVersion = pBase->getVersion();
    d->gridBaseSubVersion = pBase->getSubVersion();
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
            continue; // positions strictement croissantes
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

EditSession::Pins EditSession::pinsOf(const SectionData& d, const std::vector<double>& base) const {
    Pins pins;
    for (size_t i = 0; i < d.anchors.size(); ++i) {
        int k = i < d.anchorBeats.size() ? d.anchorBeats[i] : nearestBeat(base, d.anchors[i]);
        if (k >= 0 && k < static_cast<int>(base.size())) {
            pins.emplace_back(k, d.anchors[i]);
        }
    }
    return pins;
}

std::vector<double> EditSession::pinnedGrid(const std::vector<double>& base,
        Pins pins,
        std::vector<double>* pDowns) const {
    std::sort(pins.begin(), pins.end());
    pins.erase(std::unique(pins.begin(), pins.end(),
                       [](const auto& x, const auto& y) { return x.first == y.first; }),
            pins.end());
    pins.erase(std::remove_if(pins.begin(), pins.end(),
                       [&base](const auto& x) { return x.first < 0 || x.first >= static_cast<int>(base.size()); }),
            pins.end());
    std::vector<double> out = base;
    if (pDowns) {
        pDowns->clear();
    }
    if (pins.empty() || base.size() < 2) {
        return out;
    }
    for (size_t i = 0; i < out.size(); ++i) {
        const int k = static_cast<int>(i);
        if (k <= pins.front().first) {
            out[i] = base[i] + (pins.front().second - base[static_cast<size_t>(pins.front().first)]);
        } else if (k >= pins.back().first) {
            out[i] = base[i] + (pins.back().second - base[static_cast<size_t>(pins.back().first)]);
        } else {
            for (size_t p = 0; p + 1 < pins.size(); ++p) {
                const size_t a = static_cast<size_t>(pins[p].first);
                const size_t z = static_cast<size_t>(pins[p + 1].first);
                if (i >= a && i <= z) {
                    const double span = std::max(1e-9, base[z] - base[a]);
                    out[i] = pins[p].second + (base[i] - base[a]) * (pins[p + 1].second - pins[p].second) / span;
                    break;
                }
            }
        }
    }
    if (pDowns) {
        // un « 1 » tous les 4 temps a partir de chaque downbeat, jusqu'au suivant
        for (int k = pins.front().first - 4; k >= 0; k -= 4) {
            pDowns->push_back(out[static_cast<size_t>(k)]);
        }
        for (size_t p = 0; p < pins.size(); ++p) {
            const int end = p + 1 < pins.size() ? pins[p + 1].first : static_cast<int>(out.size());
            for (int k = pins[p].first; k < end; k += 4) {
                pDowns->push_back(out[static_cast<size_t>(k)]);
            }
        }
        std::sort(pDowns->begin(), pDowns->end());
    }
    return out;
}

void EditSession::followGrid(const std::function<double(double)>& f,
        SectionData d,
        const std::vector<double>& forcedDowns,
        bool snapCuesToBeats) {
    const std::vector<double> nb = beats();
    auto snapBeat = [&](double t) {
        const int k = nearestBeat(nb, t);
        return k >= 0 ? nb[static_cast<size_t>(k)] : t;
    };
    if (d.valid) {
        std::vector<double> downs = forcedDowns;
        if (downs.empty()) {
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
            return downs[static_cast<size_t>(nearestBeat(downs, t))];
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
    }
    storeData(d);
    TrackPointer t = track();
    const double sr = sampleRate();
    if (!t || sr <= 0.0) {
        return;
    }
    auto moved = [&](double sec) {
        double x = f(sec);
        if (snapCuesToBeats) {
            const double b = snapBeat(x);
            if (std::abs(b - x) < 0.06) {
                x = b;
            }
        }
        return x;
    };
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
        const double s0 = pos.startPosition.value() / sr;
        const double s1 = moved(s0);
        auto end = mixxx::audio::kInvalidFramePos;
        if (pos.endPosition.isValid()) {
            const double e0 = pos.endPosition.value() / sr;
            end = mixxx::audio::FramePos(std::round((snapCuesToBeats ? s1 + (e0 - s0) : f(e0)) * sr));
        }
        pCue->setStartAndEndPosition(mixxx::audio::FramePos(std::round(s1 * sr)), end);
    }
    const auto main = t->getMainCuePosition();
    if (main.isValid()) {
        t->setMainCuePosition(mixxx::audio::FramePos(std::round(moved(main.value() / sr) * sr)));
    }
}

void EditSession::applyGrid(const std::vector<double>& oldBeats,
        const std::vector<double>& newBeats,
        SectionData d,
        const std::vector<double>& forcedDowns) {
    const auto pNew = gridFromPositions(newBeats);
    if (!pNew) {
        return;
    }
    setGrid(pNew);
    followGrid([oldBeats, newBeats](double x) { return mapByBeat(oldBeats, newBeats, x); },
            d,
            forcedDowns,
            false);
}

void EditSession::rebuildFromPins(Pins pins, SectionData d) {
    const mixxx::BeatsPointer pBase = baseGrid(d);
    const std::vector<double> base = beatsOf(pBase);
    if (base.size() < 4) {
        return;
    }
    const std::vector<double> oldGrid = pinnedGrid(base, pinsOf(d, base), nullptr);
    std::vector<double> downs;
    const std::vector<double> newGrid = pinnedGrid(base, pins, &downs);
    for (size_t i = 1; i < newGrid.size(); ++i) {
        if (newGrid[i] <= newGrid[i - 1] + 0.05) {
            return; // downbeats croises : refuse
        }
    }
    std::sort(pins.begin(), pins.end(),
            [](const auto& x, const auto& y) { return x.second < y.second; });
    d.anchors.clear();
    d.anchorBeats.clear();
    for (const auto& p : pins) {
        d.anchorBeats.push_back(p.first);
        d.anchors.push_back(p.second);
    }
    if (pins.empty()) {
        // plus de downbeat pose a la main : on revient a la grille de base telle quelle
        setBase(&d, mixxx::BeatsPointer());
        setGrid(pBase);
        followGrid([oldGrid, base](double x) { return mapByBeat(oldGrid, base, x); }, d, {}, false);
        emit changed();
        return;
    }
    setBase(&d, pBase);
    applyGrid(oldGrid, newGrid, d, downs);
    emit changed();
}

void EditSession::addDownbeat(double sec) {
    if (!valid()) {
        return;
    }
    SectionData d = currentData();
    begin(QStringLiteral("Set Downbeat"));
    rememberOriginalGrid(&d);
    const std::vector<double> base = beatsOf(baseGrid(d));
    Pins pins = pinsOf(d, base);
    const std::vector<double> cur = pinnedGrid(base, pins, nullptr);
    // le temps de la grille le plus proche devient un « 1 », pile a cette position
    const int k = nearestBeat(cur, sec);
    if (k < 0) {
        return;
    }
    bool replaced = false;
    for (auto& p : pins) {
        if (p.first == k) {
            p.second = sec;
            replaced = true;
        }
    }
    if (!replaced) {
        pins.emplace_back(k, sec);
    }
    rebuildFromPins(pins, d);
}

void EditSession::moveDownbeat(int index, double sec) {
    SectionData d = currentData();
    const std::vector<double> base = beatsOf(baseGrid(d));
    Pins pins = pinsOf(d, base);
    if (index < 0 || index >= static_cast<int>(pins.size())) {
        return;
    }
    begin(QStringLiteral("Downbeat déplacé"));
    pins[static_cast<size_t>(index)].second = sec; // garde son temps de la grille
    rebuildFromPins(pins, d);
}

void EditSession::removeDownbeat(int index) {
    SectionData d = currentData();
    const std::vector<double> base = beatsOf(baseGrid(d));
    Pins pins = pinsOf(d, base);
    if (index < 0 || index >= static_cast<int>(pins.size())) {
        return;
    }
    begin(QStringLiteral("Downbeat supprimé"));
    pins.erase(pins.begin() + index);
    rebuildFromPins(pins, d);
}

void EditSession::slipImpl(double sec) {
    TrackPointer t = track();
    const double sr = sampleRate();
    if (!t || !t->getBeats() || sr <= 0.0 || std::abs(sec) < 1e-6) {
        return;
    }
    SectionData d = currentData();
    rememberOriginalGrid(&d);
    const auto r = t->getBeats()->tryTranslate(std::round(sec * sr));
    if (!r || !*r) {
        return;
    }
    setGrid(*r);
    for (double& a : d.anchors) {
        a += sec;
    }
    if (!d.gridBase.isEmpty()) {
        const mixxx::BeatsPointer pBase = baseGrid(d);
        if (pBase) {
            const auto rb = pBase->tryTranslate(std::round(sec * sr));
            if (rb && *rb) {
                setBase(&d, *rb);
            }
        }
    }
    followGrid([sec](double x) { return x + sec; }, d, {}, false);
    emit changed();
}

void EditSession::slip(double sec) {
    begin(QStringLiteral("Slip %1 ms").arg(sec * 1000.0, 0, 'f', 0));
    slipImpl(sec);
}

void EditSession::jogSlip(double sec) {
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (now - m_lastJogMs > 1500 || m_undo.empty()) {
        begin(QStringLiteral("Slip (SHIFT + jog)"));
    }
    m_lastJogMs = now;
    slipImpl(sec);
}

void EditSession::setBpm(double newBpm) {
    TrackPointer t = track();
    const double sr = sampleRate();
    if (!t || !t->getBeats() || sr <= 0.0 || newBpm < 20.0 || newBpm > 400.0) {
        return;
    }
    begin(QStringLiteral("BPM %1").arg(newBpm, 0, 'f', 2));
    SectionData d = currentData();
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
    d.anchorBeats.clear();
    setBase(&d, mixxx::BeatsPointer());
    followGrid([](double x) { return x; }, d, {}, true);
    emit changed();
}

void EditSession::scaleBpm(double factor) {
    const double now = bpm();
    if (now > 0.0) {
        setBpm(now * factor);
    }
}

void EditSession::analyzeFixed() {
    TrackPointer t = track();
    const double sr = sampleRate();
    if (!t || sr <= 0.0) {
        return;
    }
    const SectionData a = SectionStore::instance()->loadAnalysis(t->getLocation());
    const std::vector<double>& ab = a.beats;
    if (ab.size() < 16) {
        return;
    }
    std::vector<double> diffs;
    for (size_t i = 1; i < ab.size(); ++i) {
        diffs.push_back(ab[i] - ab[i - 1]);
    }
    std::nth_element(diffs.begin(), diffs.begin() + diffs.size() / 2, diffs.end());
    double T = diffs[diffs.size() / 2];
    // tempo arrondi au centieme de BPM, puis phase mediane des temps detectes
    T = 60.0 / (std::round(60.0 / T * 100.0) / 100.0);
    std::vector<double> off;
    for (double x : ab) {
        double r = std::fmod(x - ab.front(), T);
        if (r > T / 2.0) {
            r -= T;
        }
        off.push_back(r);
    }
    std::nth_element(off.begin(), off.begin() + off.size() / 2, off.end());
    double first = ab.front() + off[off.size() / 2];
    first -= std::floor(first / T) * T;
    begin(QStringLiteral("Analyze : Fixed"));
    SectionData d = currentData();
    rememberOriginalGrid(&d);
    const auto pNew = mixxx::Beats::fromConstTempo(
            mixxx::audio::SampleRate(static_cast<mixxx::audio::SampleRate::value_t>(sr)),
            mixxx::audio::FramePos(std::round(first * sr)),
            mixxx::Bpm(60.0 / T),
            t->getBeats() ? t->getBeats()->getSubVersion() : QString());
    if (!pNew) {
        return;
    }
    setGrid(pNew);
    d.anchors.clear();
    d.anchorBeats.clear();
    setBase(&d, mixxx::BeatsPointer());
    const std::vector<double> nb = beats();
    std::vector<double> downs;
    for (double x : a.downbeats) {
        const int k = nearestBeat(nb, x);
        if (k >= 0) {
            downs.push_back(nb[static_cast<size_t>(k)]);
        }
    }
    followGrid([](double x) { return x; }, d, downs, true);
    emit changed();
}

void EditSession::analyzeDynamic() {
    TrackPointer t = track();
    if (!t) {
        return;
    }
    const SectionData a = SectionStore::instance()->loadAnalysis(t->getLocation());
    if (a.beats.size() < 16) {
        return;
    }
    const auto pNew = gridFromPositions(a.beats);
    if (!pNew) {
        return;
    }
    begin(QStringLiteral("Analyze : Dynamic"));
    SectionData d = currentData();
    rememberOriginalGrid(&d);
    setGrid(pNew);
    d.anchors.clear();
    d.anchorBeats.clear();
    setBase(&d, mixxx::BeatsPointer());
    const std::vector<double> nb = beats();
    std::vector<double> downs;
    for (double x : a.downbeats) {
        const int k = nearestBeat(nb, x);
        if (k >= 0) {
            downs.push_back(nb[static_cast<size_t>(k)]);
        }
    }
    followGrid([](double x) { return x; }, d, downs, true);
    emit changed();
}

// ------------------------------------------------------------------ hot cues et loops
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
            begin(QStringLiteral("Hot Cue %1 ajouté").arg(cueLetter(i)));
            t->createAndAddCue(mixxx::CueType::HotCue,
                    i,
                    mixxx::audio::FramePos(std::round(sec * sr)),
                    mixxx::audio::kInvalidFramePos,
                    mixxx::RgbColor(hotcueColor(i)));
            emit changed();
            return i;
        }
    }
    return -1;
}

int EditSession::addLoop(double sec, double lengthSec, bool active) {
    TrackPointer t = track();
    const double sr = sampleRate();
    if (!t || sr <= 0.0 || lengthSec <= 0.0) {
        return -1;
    }
    for (int i = 0; i < kHotcueCount; ++i) {
        if (!t->findHotcueByIndex(i)) {
            begin(QStringLiteral("%1 %2 ajoutée")
                            .arg(active ? QStringLiteral("Active Loop") : QStringLiteral("Saved Loop"),
                                    cueLetter(i)));
            t->createAndAddCue(mixxx::CueType::Loop,
                    i,
                    mixxx::audio::FramePos(std::round(sec * sr)),
                    mixxx::audio::FramePos(std::round((sec + lengthSec) * sr)),
                    mixxx::RgbColor(hotcueColor(i)));
            SectionData d = currentData();
            d.activeLoops.erase(std::remove(d.activeLoops.begin(), d.activeLoops.end(), i), d.activeLoops.end());
            if (active) {
                d.activeLoops.push_back(i);
            }
            storeData(d);
            emit changed();
            return i;
        }
    }
    return -1;
}

bool EditSession::isActiveLoop(int hotcue) const {
    const SectionData d = currentData();
    return std::find(d.activeLoops.begin(), d.activeLoops.end(), hotcue) != d.activeLoops.end();
}

void EditSession::moveCue(int hotcue, double sec) {
    TrackPointer t = track();
    const double sr = sampleRate();
    CuePointer pCue = t ? t->findHotcueByIndex(hotcue) : CuePointer();
    if (!pCue || sr <= 0.0) {
        return;
    }
    begin(QStringLiteral("%1 déplacé").arg(cueLetter(hotcue)));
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
    begin(QStringLiteral("%1 renommé").arg(cueLetter(hotcue)));
    pCue->setLabel(label);
    emit changed();
}

void EditSession::deleteCue(int hotcue) {
    TrackPointer t = track();
    CuePointer pCue = t ? t->findHotcueByIndex(hotcue) : CuePointer();
    if (!pCue) {
        return;
    }
    begin(QStringLiteral("%1 supprimé").arg(cueLetter(hotcue)));
    t->removeCue(pCue);
    SectionData d = currentData();
    const auto before = d.activeLoops.size();
    d.activeLoops.erase(std::remove(d.activeLoops.begin(), d.activeLoops.end(), hotcue), d.activeLoops.end());
    if (d.activeLoops.size() != before) {
        storeData(d);
    }
    emit changed();
}

void EditSession::setCueKind(int hotcue, int kind, double loopLengthSec) {
    TrackPointer t = track();
    const double sr = sampleRate();
    CuePointer pCue = t ? t->findHotcueByIndex(hotcue) : CuePointer();
    if (!pCue || sr <= 0.0) {
        return;
    }
    const bool isLoop = pCue->getType() == mixxx::CueType::Loop;
    const bool wasActive = isActiveLoop(hotcue);
    const int now = !isLoop ? KindHotCue : (wasActive ? KindActiveLoop : KindSavedLoop);
    if (now == kind) {
        return;
    }
    static const char* kNames[] = {"Hot Cue", "Saved Loop", "Active Loop"};
    begin(QStringLiteral("%1 → %2").arg(cueLetter(hotcue), QString::fromLatin1(kNames[std::clamp(kind, 0, 2)])));
    const bool wantLoop = kind != KindHotCue;
    if (wantLoop != isLoop) {
        const auto start = pCue->getPosition();
        const QString label = pCue->getLabel();
        t->removeCue(pCue);
        CuePointer pNew = t->createAndAddCue(wantLoop ? mixxx::CueType::Loop : mixxx::CueType::HotCue,
                hotcue,
                start,
                wantLoop ? mixxx::audio::FramePos(std::round(start.value() + loopLengthSec * sr))
                         : mixxx::audio::kInvalidFramePos,
                mixxx::RgbColor(hotcueColor(hotcue)));
        if (pNew && !label.isEmpty()) {
            pNew->setLabel(label);
        }
    }
    SectionData d = currentData();
    d.activeLoops.erase(std::remove(d.activeLoops.begin(), d.activeLoops.end(), hotcue), d.activeLoops.end());
    if (kind == KindActiveLoop) {
        d.activeLoops.push_back(hotcue);
    }
    storeData(d);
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
    storeData(d);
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
    d.sections[static_cast<size_t>(index)].separate = true;
    SectionControl::normalizeData(&d);
    storeData(d);
    emit changed();
}

QString EditSession::addSection(double sec, const QString& label) {
    SectionControl* c = sections();
    if (!c || !c->data().valid) {
        return QStringLiteral("Pas encore de sections pour ce morceau");
    }
    SectionData d = c->data();
    const int idx = d.sectionAt(sec);
    if (idx < 0) {
        return QStringLiteral("Hors des sections : place la lecture dans le morceau");
    }
    Section first = d.sections[static_cast<size_t>(idx)];
    if (sec <= first.startSec + 0.1 || sec >= first.endSec - 0.1) {
        return QStringLiteral("Une section commence déjà ici");
    }
    begin(QStringLiteral("Section %1 ajoutée").arg(label));
    Section second = first;
    first.endSec = sec;
    second.startSec = sec;
    second.label = label.toStdString();
    second.separate = true;
    std::vector<double> ph1, ph2;
    for (double p : first.phrases) {
        (p < sec ? ph1 : ph2).push_back(p);
    }
    first.phrases = ph1;
    second.phrases = ph2;
    d.sections[static_cast<size_t>(idx)] = first;
    d.sections.insert(d.sections.begin() + idx + 1, second);
    SectionControl::normalizeData(&d);
    storeData(d);
    emit changed();
    return QString();
}

QString EditSession::addSectionRange(double a, double b, const QString& label) {
    SectionControl* c = sections();
    if (!c || !c->data().valid) {
        return QStringLiteral("Pas encore de sections pour ce morceau");
    }
    if (a > b) {
        std::swap(a, b);
    }
    SectionData d = c->data();
    a = std::max(0.0, a);
    if (durationSec() > 0.0) {
        b = std::min(b, durationSec());
    }
    if (b - a < 0.2) {
        return QStringLiteral("Sélection trop courte");
    }
    begin(QStringLiteral("Section %1 ajoutée").arg(label));
    std::vector<Section> out;
    Section mine;
    mine.startSec = a;
    mine.endSec = b;
    mine.label = label.toStdString();
    mine.separate = true;
    bool placed = false;
    auto place = [&]() {
        if (!placed) {
            out.push_back(mine);
            placed = true;
        }
    };
    for (const Section& s : d.sections) {
        if (s.endSec <= a + 0.02) { // entierement avant
            out.push_back(s);
            continue;
        }
        if (s.startSec >= b - 0.02) { // entierement apres
            place();
            out.push_back(s);
            continue;
        }
        if (s.startSec < a - 0.02) { // morceau d'avant
            Section left = s;
            left.endSec = a;
            left.phrases.clear();
            for (double p : s.phrases) {
                if (p < a - 0.02) {
                    left.phrases.push_back(p);
                }
            }
            out.push_back(left);
        }
        if (s.endSec > b + 0.02) { // morceau d'apres
            place();
            Section right = s;
            right.startSec = b;
            right.phrases.clear();
            for (double p : s.phrases) {
                if (p > b + 0.02) {
                    right.phrases.push_back(p);
                }
            }
            out.push_back(right);
        }
    }
    place();
    d.sections = out;
    SectionControl::normalizeData(&d);
    storeData(d);
    emit changed();
    return QString();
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
    storeData(d);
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
    storeData(d);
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
    storeData(d);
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
    storeData(d);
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
        s.cues.push_back(c);
    }
    const auto main = t->getMainCuePosition();
    s.mainCue = main.isValid() ? main.value() / sr : -1.0;
    s.data = currentData();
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
                mixxx::RgbColor(hotcueColor(c.hotcue)));
        if (pCue && !c.label.isEmpty()) {
            pCue->setLabel(c.label);
        }
    }
    if (s.mainCue >= 0.0) {
        t->setMainCuePosition(mixxx::audio::FramePos(std::round(s.mainCue * sr)));
    }
    storeData(s.data);
}

void EditSession::begin(const QString& what) {
    m_undo.push_back(capture(what));
    if (static_cast<int>(m_undo.size()) > kMaxHistory) {
        m_undo.erase(m_undo.begin());
    }
    m_redo.clear();
}

bool EditSession::canUndo() const {
    TrackPointer t = track();
    return t && !m_undo.empty() && m_undo.back().location == t->getLocation();
}

bool EditSession::canRedo() const {
    TrackPointer t = track();
    return t && !m_redo.empty() && m_redo.back().location == t->getLocation();
}

QString EditSession::nextUndo() const {
    return canUndo() ? m_undo.back().what : QString();
}

QString EditSession::nextRedo() const {
    return canRedo() ? m_redo.back().what : QString();
}

void EditSession::undo() {
    if (!canUndo()) {
        return;
    }
    Snapshot top = m_undo.back();
    m_undo.pop_back();
    m_redo.push_back(capture(top.what));
    restore(top);
    emit changed();
}

void EditSession::redo() {
    if (!canRedo()) {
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
    const SectionData d = currentData();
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
    // les loops actives restent actives
    if (!d.activeLoops.empty()) {
        SectionData r = SectionStore::instance()->load(t->getLocation());
        r.activeLoops = d.activeLoops;
        SectionStore::instance()->save(t->getLocation(), r);
    }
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
