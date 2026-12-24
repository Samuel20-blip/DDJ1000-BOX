#include "mondj/sectioncontrol.h"

#include <QColor>
#include <QCoreApplication>
#include <QDebug>
#include <QHash>
#include <algorithm>
#include <array>
#include <cmath>

#include "control/controlobject.h"
#include "control/controlproxy.h"
#include "control/controlpushbutton.h"
#include <QFile>
#include <QSet>
#include "util/cmdlineargs.h"
#include "mondj/enginedjgrid.h"
#include "mondj/gridedit.h"
#include "mixer/playerinfo.h"
#include "moc_sectioncontrol.cpp"
#include "track/beats.h"
#include "track/cue.h"
#include "track/track.h"
#include "waveform/waveform.h"

namespace mondj {
namespace {
QHash<QString, SectionControl*>& registry() {
    static QHash<QString, SectionControl*> s_registry;
    return s_registry;
}
} // namespace

SectionControl::SectionControl(const QString& group, QObject* pParent)
        : QObject(pParent),
          m_group(group) {
    m_pPlayPos = std::make_unique<ControlProxy>(group, QStringLiteral("playposition"), this);
    m_pDuration = std::make_unique<ControlProxy>(group, QStringLiteral("duration"), this);
    m_pSampleRate = std::make_unique<ControlProxy>(group, QStringLiteral("track_samplerate"), this);
    m_pPlay = std::make_unique<ControlProxy>(group, QStringLiteral("play"), this);
    m_pJumpFrom = std::make_unique<ControlProxy>(group, QStringLiteral("mondj_jump_from"), this);
    m_pJumpTo = std::make_unique<ControlProxy>(group, QStringLiteral("mondj_jump_to"), this);
    m_pSectionCount = std::make_unique<ControlObject>(ConfigKey(group, QStringLiteral("mondj_section_count")));
    for (int i = 0; i < 8; ++i) {
        auto pPad = std::make_unique<ControlPushButton>(
                ConfigKey(group, QStringLiteral("mondj_section_pad_%1").arg(i + 1)));
        connect(pPad.get(), &ControlObject::valueChanged, this, [this, i](double v) {
            if (v > 0.0) {
                const std::vector<int> pads = m_data.smartPads();
                if (pads[static_cast<size_t>(i)] >= 0) {
                    jumpToSection(pads[static_cast<size_t>(i)]);
                }
            }
        });
        m_pads.push_back(std::move(pPad));
        // type de la section du pad, pour les couleurs des pads du DDJ :
        // 0 aucune, 1 Intro, 2 Groove, 3 Buildup, 4 Drop, 5 Break, 6 Outro
        m_padTypes.push_back(std::make_unique<ControlObject>(
                ConfigKey(group, QStringLiteral("mondj_section_pad_%1_type").arg(i + 1))));
    }
    m_pActivePad = std::make_unique<ControlObject>(ConfigKey(group, QStringLiteral("mondj_section_pad_active")));
    m_pTrackId = std::make_unique<ControlObject>(ConfigKey(group, QStringLiteral("mondj_track_id")));
    // garde d'une session a l'autre ; 4 temps par defaut
    m_pSectionQuant = std::make_unique<ControlObject>(
            ConfigKey(group, QStringLiteral("mondj_section_q")), true, false, true, 1.0);
    m_pQuantize = std::make_unique<ControlProxy>(group, QStringLiteral("quantize"), this);
    m_pCuesFollow = std::make_unique<ControlObject>(
            ConfigKey(group, QStringLiteral("mondj_cues_follow")), true, false, true, 1.0);
    m_pFlipDecalage = std::make_unique<ControlObject>(ConfigKey(group, QStringLiteral("mondj_flip_decalage")));
    m_pFlipTotal = std::make_unique<ControlObject>(ConfigKey(group, QStringLiteral("mondj_flip_total")));
    m_pFlipTotal->set(-1.0);
    m_pGridSlip = std::make_unique<ControlObject>(ConfigKey(group, QStringLiteral("mondj_grid_slip")));
    connect(m_pGridSlip.get(), &ControlObject::valueChanged, this, [this](double ms) {
        if (ms == 0.0) {
            return;
        }
        if (!hasTrack() && !PlayerInfo::instance().getTrackInfo(m_group)) {
            qInfo() << "[MonDJ]" << m_group << "slip de la grille ignore : aucune piste";
            return;
        }
        qInfo() << "[MonDJ]" << m_group << "slip de la grille (SHIFT + jog)" << ms << "ms";
        EditSession::forGroup(m_group)->jogSlip(ms / 1000.0);
    });
    m_pLoopStart = std::make_unique<ControlProxy>(group, QStringLiteral("loop_start_position"), this);
    m_pLoopEnd = std::make_unique<ControlProxy>(group, QStringLiteral("loop_end_position"), this);
    m_pLoopEnabled = std::make_unique<ControlProxy>(group, QStringLiteral("loop_enabled"), this);
    m_pReloop = std::make_unique<ControlProxy>(group, QStringLiteral("reloop_toggle"), this);
    connect(&PlayerInfo::instance(), &PlayerInfo::trackChanged, this, &SectionControl::slotTrackChanged);
    connect(SectionStore::instance(), &SectionStore::changed, this, &SectionControl::slotStoreChanged);
    connect(&m_timer, &QTimer::timeout, this, &SectionControl::slotTick);
    m_timer.start(40);
    registry().insert(group, this);
    TrackPointer pTrack = PlayerInfo::instance().getTrackInfo(group);
    m_location = pTrack ? pTrack->getLocation() : QString();
    m_pTrackId->set(pTrack && pTrack->getId().isValid() ? pTrack->getId().toVariant().toInt() : 0);
    watchTrack(pTrack);
    reload();
}

SectionControl::~SectionControl() {
    registry().remove(m_group);
}

SectionControl* SectionControl::forGroup(const QString& group) {
    SectionControl* p = registry().value(group, nullptr);
    if (!p && (group.startsWith(QStringLiteral("[Channel")) || group == QStringLiteral("[PreviewDeck1]"))) {
        // cree a la demande (les decks 3 et 4 n'existent qu'apres le chargement du skin)
        p = new SectionControl(group, qApp);
    }
    return p;
}

double SectionControl::positionSec() const {
    return m_pPlayPos->get() * m_pDuration->get();
}

double SectionControl::secToFrames(double sec) const {
    const double sr = m_pSampleRate->get();
    return sec * (sr > 0.0 ? sr : 44100.0);
}

void SectionControl::slotTrackChanged(const QString& group, TrackPointer pNew, TrackPointer pOld) {
    Q_UNUSED(pOld);
    if (group != m_group) {
        return;
    }
    m_location = pNew ? pNew->getLocation() : QString();
    m_pTrackId->set(pNew && pNew->getId().isValid() ? pNew->getId().toVariant().toInt() : 0);
    clearJump();
    m_armedLoops.clear();
    watchTrack(pNew);
    reload();
    if (pNew) {
        applyEngineDjGrid(pNew);
        calerHotCuesUneFois(pNew);
    }
}

// Une seule fois par piste : chaque hot cue a moins de 60 ms d'un temps de la grille est pose
// exactement sur ce temps (cues de Mixed In Key decales de ~28 ms par le recalage des MP3).
// Les hot cues poses volontairement entre deux temps (plus de 60 ms) ne bougent pas.
void SectionControl::calerHotCuesUneFois(const TrackPointer& pTrack) {
    if (!pTrack) {
        return;
    }
    const mixxx::BeatsPointer pBeats = pTrack->getBeats();
    if (!pBeats) {
        return; // refait quand la grille arrivera (slotBeatsUpdated)
    }
    QString dossier = CmdlineArgs::Instance().getSettingsPath();
    if (!dossier.endsWith('/')) {
        dossier += '/';
    }
    static QSet<QString> s_faits;
    static bool s_charge = false;
    const QString fichier = dossier + QStringLiteral("mondj-hotcues-sur-grille.txt");
    if (!s_charge) {
        s_charge = true;
        QFile f(fichier);
        if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            while (!f.atEnd()) {
                s_faits.insert(QString::fromUtf8(f.readLine()).trimmed());
            }
        }
    }
    const QString location = pTrack->getLocation();
    if (location.isEmpty() || s_faits.contains(location)) {
        return;
    }
    const double sr = pTrack->getSampleRate();
    if (sr <= 0.0) {
        return;
    }
    const double tolerance = 0.060 * sr;
    int cales = 0;
    for (const CuePointer& pCue : pTrack->getCuePoints()) {
        if (!pCue || pCue->getType() != mixxx::CueType::HotCue) {
            continue;
        }
        const auto pos = pCue->getPosition();
        if (!pos.isValid()) {
            continue;
        }
        const auto proche = pBeats->findClosestBeat(pos);
        if (!proche.isValid()) {
            continue;
        }
        const double ecart = proche.value() - pos.value();
        if (std::abs(ecart) > 0.5 && std::abs(ecart) <= tolerance) {
            pCue->setStartPosition(proche);
            ++cales;
        }
    }
    s_faits.insert(location);
    QFile f(fichier);
    if (f.open(QIODevice::Append | QIODevice::Text)) {
        f.write(location.toUtf8() + '\n');
    }
    if (cales > 0) {
        qInfo() << "MonDJ : hot cues poses sur la grille" << location << cales;
    }
}

// Grille d'Engine DJ (le DJ analyse toute sa musique dans Engine d'abord) : elle remplace
// SEULEMENT une grille calculee par l'analyse de Mixxx (souvent un demi-temps a cote).
// Jamais une grille importee (Virtual DJ), verrouillee ou corrigee a la main.
bool SectionControl::applyEngineDjGrid(const TrackPointer& pTrack) {
    if (!pTrack || pTrack->isBpmLocked()) {
        return false;
    }
    const mixxx::BeatsPointer pBeats = pTrack->getBeats();
    if (pBeats) {
        const QString sub = pBeats->getSubVersion();
        if (!sub.contains(QStringLiteral("vamp_plugin_id")) &&
                !sub.contains(QStringLiteral("soundtouch"), Qt::CaseInsensitive)) {
            return false; // importee, corrigee a la main ou deja Engine DJ
        }
    }
    const QString location = pTrack->getLocation();
    const SectionData d = SectionStore::instance()->load(location);
    if (!d.gridOrig.isEmpty()) {
        return false; // grille deja corrigee dans l'editeur
    }
    const auto g = mondj::engineDjGridFor(location);
    if (!g) {
        return false;
    }
    const double sr = pTrack->getSampleRate();
    if (sr <= 0.0) {
        return false;
    }
    const auto pNew = mixxx::Beats::fromConstTempo(
            mixxx::audio::SampleRate(static_cast<mixxx::audio::SampleRate::value_t>(sr)),
            mixxx::audio::FramePos(std::round(g->firstBeatSec * sr)),
            mixxx::Bpm(g->bpm),
            QStringLiteral("mondj=enginedj"));
    if (!pNew) {
        return false;
    }
    qInfo() << "MonDJ : grille Engine DJ" << location << "BPM" << g->bpm
            << "premier temps" << g->firstBeatSec << "s (BPM avant :" << pTrack->getBpm() << ")";
    pTrack->trySetBeats(pNew);
    if (m_data.valid && m_pTrack == pTrack) {
        m_data.aligned = 0; // les mesures seront recalees sur la nouvelle grille
    }
    return true;
}

void SectionControl::watchTrack(const TrackPointer& pTrack) {
    if (m_pTrack) {
        disconnect(m_pTrack.get(), nullptr, this, nullptr);
    }
    m_pTrack = pTrack;
    if (m_pTrack) {
        connect(m_pTrack.get(), &Track::cuesUpdated, this, &SectionControl::slotEnforceCueColors, Qt::QueuedConnection);
        connect(m_pTrack.get(), &Track::beatsUpdated, this, &SectionControl::slotBeatsUpdated, Qt::QueuedConnection);
        slotEnforceCueColors();
    }
}

// A..H ont toujours la couleur de leur pad (aussi dans le logiciel et sur les jogs)
void SectionControl::slotEnforceCueColors() {
    if (!m_pTrack) {
        return;
    }
    for (const CuePointer& pCue : m_pTrack->getCuePoints()) {
        if (!pCue) {
            continue;
        }
        const auto type = pCue->getType();
        const int h = pCue->getHotCue();
        if ((type != mixxx::CueType::HotCue && type != mixxx::CueType::Loop) || h < 0) {
            continue;
        }
        const auto want = mixxx::RgbColor(hotcueColor(h));
        if (pCue->getColor() != want) {
            pCue->setColor(want);
        }
    }
}

void SectionControl::checkActiveLoops() {
    if (!m_pTrack || m_data.activeLoops.empty() || m_pPlay->get() <= 0.0) {
        return;
    }
    const double sr = m_pSampleRate->get();
    if (sr <= 0.0) {
        return;
    }
    const double pos = positionSec();
    for (int h : m_data.activeLoops) {
        CuePointer pCue = m_pTrack->findHotcueByIndex(h);
        if (!pCue || pCue->getType() != mixxx::CueType::Loop) {
            continue;
        }
        const auto p = pCue->getStartAndEndPosition();
        if (!p.startPosition.isValid() || !p.endPosition.isValid()) {
            continue;
        }
        const double s = p.startPosition.value() / sr;
        const double e = p.endPosition.value() / sr;
        if (pos < s - 1.5 || pos > e + 0.2) {
            m_armedLoops.remove(h); // re-armee si on repasse avant son debut
            continue;
        }
        if (m_armedLoops.contains(h) || m_pLoopEnabled->get() > 0.0) {
            continue;
        }
        if (pos >= s - 1.0 && pos < s - 0.005) {
            // la boucle est devant : reloop_toggle l'active sans sauter, le moteur la ferme pile
            const double start = p.startPosition.toEngineSamplePos();
            const double end = p.endPosition.toEngineSamplePos();
            if (m_pLoopStart->get() > end) {
                m_pLoopStart->set(start);
                m_pLoopEnd->set(end);
            } else {
                m_pLoopEnd->set(end);
                m_pLoopStart->set(start);
            }
            m_pReloop->set(1.0);
            m_pReloop->set(0.0);
            m_armedLoops.insert(h);
        }
    }
}

void SectionControl::slotStoreChanged(const QString& location) {
    if (location == m_location && !m_aligning) {
        reload();
    }
}

void SectionControl::reload() {
    m_selected = -1;
    m_data = m_location.isEmpty() ? SectionData() : SectionStore::instance()->load(m_location);
    alignToMixxxGrid();
    rebuildColors();
    m_pSectionCount->set(static_cast<double>(m_data.sections.size()));
    static const char* const kTypes[] = {"Intro", "Groove", "Buildup", "Drop", "Break", "Outro"};
    const std::vector<int> pads = m_data.valid ? m_data.smartPads() : std::vector<int>(8, -1);
    for (size_t i = 0; i < m_padTypes.size(); ++i) {
        double t = 0.0;
        const int si = i < pads.size() ? pads[i] : -1;
        if (si >= 0 && si < static_cast<int>(m_data.sections.size())) {
            for (int k = 0; k < 6; ++k) {
                if (SectionData::familyOf(m_data.sections[static_cast<size_t>(si)].label) == kTypes[k]) {
                    t = k + 1;
                }
            }
        }
        m_padTypes[i]->set(t);
    }
    m_flipArmedFrom = -1;
    emit dataChanged();
}

void SectionControl::armJump(double fromSec, double toSec) {
    m_pJumpTo->set(secToFrames(toSec));
    m_pJumpFrom->set(secToFrames(fromSec));
}

void SectionControl::clearJump() {
    m_pJumpFrom->set(-1.0);
    m_pJumpTo->set(-1.0);
    m_padJumpPending = false;
    m_flipArmedFrom = -1;
}

void SectionControl::jumpToSection(int index) {
    if (!m_data.valid || index < 0 || index >= static_cast<int>(m_data.sections.size())) {
        return;
    }
    const double target = m_data.sections[static_cast<size_t>(index)].startSec;
    const double dur = m_pDuration->get();
    if (m_pPlay->get() <= 0.0 || dur <= 0.0) {
        // a l'arret : on se place directement au debut de la section
        if (dur > 0.0) {
            m_pPlayPos->set(target / dur);
        }
        return;
    }
    // QUANTIZE eteint : saut immediat
    if (m_pQuantize->get() <= 0.0) {
        m_pPlayPos->set(target / dur);
        return;
    }
    // QUANTIZE allume : au prochain temps / mesure / 16 temps / 32 temps (reglage du deck).
    // Les instants sont pris sur la grille de Mixxx (celle qu'on entend et que voit le moteur),
    // pas sur les temps de l'analyse des sections, qui peuvent etre decales d'une fraction de temps.
    TrackPointer pTrack = PlayerInfo::instance().getTrackInfo(m_group);
    const mixxx::BeatsPointer pBeats = pTrack ? pTrack->getBeats() : mixxx::BeatsPointer();
    const double sr = m_pSampleRate->get() > 0.0 ? m_pSampleRate->get() : 44100.0;
    auto surGrille = [&](double sec) {
        if (!pBeats) {
            return sec;
        }
        const auto b = pBeats->findClosestBeat(mixxx::audio::FramePos(sec * sr));
        return b.isValid() ? b.value() / sr : sec;
    };
    // tout petit delai pour que le moteur recoive le saut avant le temps vise
    const double now = positionSec() + 0.012;
    const int q = std::clamp(static_cast<int>(m_pSectionQuant->get()), 0, 3);
    double at = -1.0;
    if (q == 0) {
        if (pBeats) {
            const auto b = pBeats->findNextBeat(mixxx::audio::FramePos(now * sr));
            if (b.isValid()) {
                at = b.value() / sr;
            }
        } else {
            const auto b = std::upper_bound(m_data.beats.begin(), m_data.beats.end(), now);
            if (b != m_data.beats.end()) {
                at = *b;
            }
        }
    } else {
        const int everyBars = q == 1 ? 1 : (q == 2 ? 4 : 8);
        for (size_t i = 0; i < m_data.downbeats.size(); ++i) {
            if (static_cast<int>(i) % everyBars != 0) {
                continue;
            }
            const double t = surGrille(m_data.downbeats[i]);
            if (t > now) {
                at = t;
                break;
            }
        }
    }
    if (at < 0.0) {
        return;
    }
    armJump(at, surGrille(target));
    m_padJumpPending = true;
    m_pendingIndex = index;
    m_pendingFromSec = at;
}

void SectionControl::slotTick() {
    checkActiveLoops();
    // version restructuree : compteurs de temps et alerte de fin de piste sur le temps de la
    // version restructuree (lus par DeckVisuals)
    {
        const double dur = m_data.durationSec;
        if (m_data.valid && isFlipped() && dur > 0.0 && !m_data.sections.empty()) {
            const double frac = m_pPlayPos->get();
            m_pFlipDecalage->set(toDisplay(frac) - frac);
            const auto pieces = displayPieces();
            double total = m_data.sections.front().startSec;
            for (const auto& pc : pieces) {
                total += pc.srcEnd - pc.srcStart;
            }
            total += std::max(0.0, dur - m_data.sections.back().endSec);
            m_pFlipTotal->set(total / dur);
        } else if (m_pFlipTotal->get() >= 0.0) {
            m_pFlipTotal->set(-1.0);
            m_pFlipDecalage->set(0.0);
        }
    }
    if (m_data.valid && m_data.aligned < kAlignVersion && m_pTrack && ++m_alignRetry % 20 == 0) {
        if (alignToMixxxGrid()) {
            rebuildColors();
            emit dataChanged();
        }
    }
    if (m_data.valid) {
        const int cur = m_data.sectionAt(positionSec());
        const std::vector<int> pads = m_data.smartPads();
        double active = 0.0;
        for (size_t i = 0; i < pads.size(); ++i) {
            if (cur >= 0 && pads[i] == cur) {
                active = static_cast<double>(i + 1);
                break;
            }
        }
        if (m_pActivePad->get() != active) {
            m_pActivePad->set(active);
        }
    }
    // La tete a fait un bond (plus de 0,3 s en 40 ms, vers l'avant ou vers l'arriere) :
    // le saut programme a eu lieu (ou l'utilisateur s'est deplace). On l'efface, sinon un
    // saut vers l'arriere (re-appui sur la section en cours avec QUANTIZE) se redeclenche
    // a chaque passage : boucle.
    {
        const double pos = positionSec();
        const bool bond = m_dernierePos >= 0.0 && std::abs(pos - m_dernierePos) > 0.3;
        m_dernierePos = pos;
        if (bond && m_padJumpPending) {
            clearJump();
            return;
        }
    }
    if (m_padJumpPending) {
        const int ici = m_data.valid ? m_data.sectionAt(positionSec() + 0.05) : -1;
        if (m_pJumpFrom->get() < 0.0) {
            m_padJumpPending = false; // le saut a eu lieu
        } else if (ici == m_pendingIndex && positionSec() > m_pendingFromSec) {
            // La tete est deja dans la section visee : le saut a eu lieu meme si le moteur
            // n'a pas efface le saut programme (vu sur l'Outro, derniere section). Sans ca,
            // on le reprogrammait a chaque mesure : boucle de 4 temps au debut de la section.
            clearJump();
        } else if (m_pPlay->get() > 0.0 && positionSec() > m_pendingFromSec + 0.03) {
            // le moteur a manque l'instant (appui a la toute fin du temps) : on vise le suivant
            m_padJumpPending = false;
            jumpToSection(m_pendingIndex);
        }
        return;
    }
    if (!m_data.valid || m_data.order.empty() || m_pPlay->get() <= 0.0) {
        return;
    }
    // flip : a la fin de la section en cours, on enchaine sur la suivante de l'ordre choisi.
    // (+50 ms : juste apres un saut, la tete peut etre une fraction avant le debut de la
    // section visee ; sans cette marge on la croyait encore dans la section d'avant et
    // on resautait en boucle)
    const int cur = m_data.sectionAt(positionSec() + 0.05);
    if (cur < 0) {
        return;
    }
    const auto it = std::find(m_data.order.begin(), m_data.order.end(), cur);
    int next = -1;
    if (it != m_data.order.end() && it + 1 != m_data.order.end()) {
        next = *(it + 1);
    }
    if (next < 0 || next == cur + 1) {
        if (m_flipArmedFrom >= 0) {
            m_pJumpFrom->set(-1.0);
            m_pJumpTo->set(-1.0);
            m_flipArmedFrom = -1;
        }
        return;
    }
    if (m_flipArmedFrom != cur || m_pJumpFrom->get() < 0.0) {
        const auto& s = m_data.sections[static_cast<size_t>(cur)];
        if (positionSec() < s.endSec - 0.08) {
            armJump(s.endSec, m_data.sections[static_cast<size_t>(next)].startSec);
            m_flipArmedFrom = cur;
        }
    }
}

void SectionControl::applyEdit(const SectionData& edited) {
    if (m_location.isEmpty()) {
        return;
    }
    SectionData d = edited;
    d.edited = true;
    d.valid = !d.sections.empty();
    SectionStore::instance()->save(m_location, d);
    m_data = d;
    rebuildColors();
    emit dataChanged();
}

// ------------------------------------------------------------------ editeur
namespace {

int countBars(const SectionData& d, double a, double b) {
    int n = 0;
    for (double t : d.downbeats) {
        if (t >= a - 0.02 && t < b - 0.02) {
            ++n;
        }
    }
    return std::max(1, n);
}

// fusionne les voisines de meme type, recalcule les mesures, revient a l'ordre naturel
void normalize(SectionData* d) {
    std::vector<Section> out;
    for (const auto& s : d->sections) {
        if (s.endSec - s.startSec < 0.05) {
            continue;
        }
        if (!out.empty() && out.back().label == s.label && !s.separate && !out.back().separate) {
            out.back().phrases.push_back(s.startSec);
            out.back().phrases.insert(out.back().phrases.end(), s.phrases.begin(), s.phrases.end());
            out.back().endSec = s.endSec;
        } else {
            out.push_back(s);
        }
    }
    for (auto& s : out) {
        std::vector<double> ph;
        for (double p : s.phrases) {
            if (p > s.startSec + 0.05 && p < s.endSec - 0.05) {
                ph.push_back(p);
            }
        }
        std::sort(ph.begin(), ph.end());
        s.phrases = ph;
        s.bars = countBars(*d, s.startSec, s.endSec);
    }
    d->sections = out;
    d->order.clear();
}

double nearestDownbeat(const SectionData& d, double sec) {
    if (d.downbeats.empty()) {
        return sec;
    }
    return *std::min_element(d.downbeats.begin(), d.downbeats.end(), [sec](double a, double b) {
        return std::abs(a - sec) < std::abs(b - sec);
    });
}

int nearestBeatIndex(const SectionData& d, double sec) {
    int best = -1;
    double bd = 1e9;
    for (size_t i = 0; i < d.beats.size(); ++i) {
        const double e = std::abs(d.beats[i] - sec);
        if (e < bd) {
            bd = e;
            best = static_cast<int>(i);
        }
    }
    return best;
}

} // namespace

void SectionControl::normalizeData(SectionData* d) {
    normalize(d);
}

void SectionControl::setSelected(int index) {
    m_selected = (index >= 0 && index < static_cast<int>(m_data.sections.size())) ? index : -1;
    emit dataChanged();
}

int SectionControl::editTarget() const {
    if (m_selected >= 0 && m_selected < static_cast<int>(m_data.sections.size())) {
        return m_selected;
    }
    const int at = m_data.sectionAt(positionSec());
    if (at >= 0 || m_data.sections.empty()) {
        return at;
    }
    // avant la premiere section (debut de piste) : la premiere ; apres la derniere : la derniere
    return positionSec() < m_data.sections.front().startSec
            ? 0
            : static_cast<int>(m_data.sections.size()) - 1;
}

void SectionControl::editSetType(int idx, const std::string& label) {
    if (idx < 0 || idx >= static_cast<int>(m_data.sections.size())) {
        return;
    }
    SectionData d = m_data;
    d.sections[static_cast<size_t>(idx)].label = label;
    normalize(&d);
    m_selected = -1;
    applyEdit(d);
}

void SectionControl::editMoveEnd(int idx, int deltaBars) {
    SectionData d = m_data;
    if (idx < 0 || idx + 1 >= static_cast<int>(d.sections.size())) {
        return;
    }
    auto& s = d.sections[static_cast<size_t>(idx)];
    const int nb = d.barAt(s.endSec + 0.02) + deltaBars;
    if (nb < 0 || nb >= static_cast<int>(d.downbeats.size())) {
        return;
    }
    const double t = d.downbeats[static_cast<size_t>(nb)];
    auto& next = d.sections[static_cast<size_t>(idx + 1)];
    if (t <= s.startSec + 0.05 || t >= next.endSec - 0.05) {
        return;
    }
    s.endSec = t;
    next.startSec = t;
    normalize(&d);
    applyEdit(d);
}

void SectionControl::editSplit(int idx, double atSec) {
    SectionData d = m_data;
    if (idx < 0 || idx >= static_cast<int>(d.sections.size())) {
        return;
    }
    const double t = nearestDownbeat(d, atSec);
    Section s = d.sections[static_cast<size_t>(idx)];
    if (t <= s.startSec + 0.05 || t >= s.endSec - 0.05) {
        return;
    }
    Section second = s;
    s.endSec = t;
    second.startSec = t;
    second.label = s.label == "Break" ? "Buildup" : (s.label == "Drop" ? "Groove" : "Break");
    d.sections[static_cast<size_t>(idx)] = s;
    d.sections.insert(d.sections.begin() + idx + 1, second);
    normalize(&d);
    m_selected = -1;
    applyEdit(d);
}

void SectionControl::editRemove(int idx) {
    SectionData d = m_data;
    if (d.sections.size() < 2 || idx < 0 || idx >= static_cast<int>(d.sections.size())) {
        return;
    }
    if (idx > 0) {
        d.sections[static_cast<size_t>(idx - 1)].endSec = d.sections[static_cast<size_t>(idx)].endSec;
    } else {
        d.sections[1].startSec = d.sections[0].startSec;
    }
    d.sections.erase(d.sections.begin() + idx);
    normalize(&d);
    m_selected = -1;
    applyEdit(d);
}

void SectionControl::editDownbeatHere(double sec) {
    // le temps le plus proche devient un « 1 » ; tout ce qui suit est recale
    SectionData d = m_data;
    const int bi = nearestBeatIndex(d, sec);
    if (bi < 0 || d.downbeats.empty()) {
        return;
    }
    const double t = d.beats[static_cast<size_t>(bi)];
    double prevDown = d.downbeats.front();
    for (double x : d.downbeats) {
        if (x <= t + 0.01) {
            prevDown = x;
        }
    }
    const int pd = nearestBeatIndex(d, prevDown);
    const int shift = ((bi - pd) % 4 + 4) % 4;
    if (shift == 0) {
        return;
    }
    auto moved = [&d, t, shift](double x) {
        if (x < t - 0.02) {
            return x;
        }
        const int k = nearestBeatIndex(d, x) + shift;
        return k < static_cast<int>(d.beats.size()) ? d.beats[static_cast<size_t>(k)] : x;
    };
    std::vector<double> downs;
    for (double x : d.downbeats) {
        if (x < t - 0.02) {
            downs.push_back(x);
        }
    }
    for (size_t k = static_cast<size_t>(bi); k < d.beats.size(); k += 4) {
        downs.push_back(d.beats[k]);
    }
    for (size_t i = 0; i < d.sections.size(); ++i) {
        auto& s = d.sections[i];
        s.startSec = moved(s.startSec);
        if (i + 1 < d.sections.size()) {
            s.endSec = moved(s.endSec);
        }
        for (double& ph : s.phrases) {
            ph = moved(ph);
        }
    }
    for (size_t i = 1; i < d.sections.size(); ++i) {
        d.sections[i].startSec = d.sections[i - 1].endSec;
    }
    d.downbeats = downs;
    normalize(&d);
    applyEdit(d);
}

// ------------------------------------------------------------------ couleurs
void SectionControl::rebuildColors() {
    m_colorSpans.clear();
    const bool b = m_group.contains(QLatin1Char('2')) || m_group.contains(QLatin1Char('4'));
    const QColor deck = b ? QColor(0x22, 0xc3, 0xb5) : QColor(0x8b, 0x6c, 0xf6);
    m_deckR = static_cast<float>(deck.redF());
    m_deckG = static_cast<float>(deck.greenF());
    m_deckB = static_cast<float>(deck.blueF());
    if (!m_data.valid) {
        return;
    }
    for (const auto& s : m_data.sections) {
        const QColor col(SectionData::colorFor(s.label));
        m_colorSpans.push_back(ColorSpan{s.startSec, s.endSec, static_cast<float>(col.redF()),
                static_cast<float>(col.greenF()), static_cast<float>(col.blueF())});
    }
}

void SectionControl::colorAt(double sec, float* r, float* g, float* b) const {
    if (m_colorSpans.empty()) {
        *r = m_deckR;
        *g = m_deckG;
        *b = m_deckB;
        return;
    }
    // premiere section qui finit apres sec
    auto it = std::upper_bound(m_colorSpans.begin(), m_colorSpans.end(), sec,
            [](double t, const ColorSpan& s) { return t < s.end; });
    if (it == m_colorSpans.end()) {
        it = m_colorSpans.end() - 1; // apres la derniere section : couleur de l'outro
    }
    *r = it->r;
    *g = it->g;
    *b = it->b;
}

// ------------------------------------------------------------------ vue flippee
std::vector<SectionControl::Piece> SectionControl::displayPieces() const {
    std::vector<Piece> out;
    if (!m_data.valid || m_data.sections.empty()) {
        return out;
    }
    const auto& secs = m_data.sections;
    std::vector<int> order = m_data.order;
    if (order.empty()) {
        for (size_t i = 0; i < secs.size(); ++i) {
            order.push_back(static_cast<int>(i));
        }
    }
    double x = secs.front().startSec;
    for (int i : order) {
        if (i < 0 || i >= static_cast<int>(secs.size())) {
            continue;
        }
        const auto& s = secs[static_cast<size_t>(i)];
        out.push_back(Piece{i, s.startSec, s.endSec, x});
        x += s.endSec - s.startSec;
    }
    return out;
}

double SectionControl::toDisplay(double fraction) const {
    const double dur = m_data.durationSec;
    if (!isFlipped() || dur <= 0.0) {
        return fraction;
    }
    const double sec = fraction * dur;
    for (const auto& p : displayPieces()) {
        if (sec >= p.srcStart && sec < p.srcEnd) {
            return (p.dstStart + sec - p.srcStart) / dur;
        }
    }
    return fraction; // avant la premiere ou apres la derniere section : inchange
}

double SectionControl::fromDisplay(double displayFraction) const {
    const double dur = m_data.durationSec;
    if (!isFlipped() || dur <= 0.0) {
        return displayFraction;
    }
    const double sec = displayFraction * dur;
    for (const auto& p : displayPieces()) {
        const double len = p.srcEnd - p.srcStart;
        if (sec >= p.dstStart && sec < p.dstStart + len) {
            return (p.srcStart + sec - p.dstStart) / dur;
        }
    }
    return displayFraction;
}

void SectionControl::resetToAnalysis() {
    if (!m_location.isEmpty()) {
        clearJump();
        SectionStore::instance()->reset(m_location);
    }
}

void SectionControl::setOrder(const std::vector<int>& order) {
    SectionData d = m_data;
    bool natural = true;
    for (size_t i = 0; i < order.size(); ++i) {
        natural = natural && order[i] == static_cast<int>(i);
    }
    d.order = natural ? std::vector<int>() : order;
    clearJump();
    applyEdit(d);
}

// ------------------------------------------------------------------ recalage sur la grille
// Les mesures de l'analyse des sections viennent de son propre detecteur de temps ; elles
// ne tombent pas toujours sur la grille de Mixxx (parfois un demi-temps a cote). Une fois
// par morceau, on les ramene sur la grille : decalage global d'abord (si l'analyse est
// systematiquement a cote), puis chaque mesure sur le temps de la grille le plus proche.
// Les mesures irregulieres (temps ajoutes avant un drop) sont gardees.
void SectionControl::slotBeatsUpdated() {
    if (m_pTrack) {
        calerHotCuesUneFois(m_pTrack);
    }
    // l'analyse de Mixxx vient de finir : on prend la grille d'Engine DJ si elle existe
    if (m_pTrack && applyEngineDjGrid(m_pTrack)) {
        return; // beatsUpdated arrivera de nouveau avec la grille d'Engine DJ
    }
    if (m_data.valid && m_data.aligned < kAlignVersion) {
        if (alignToMixxxGrid()) {
            rebuildColors();
            emit dataChanged();
        }
    }
}

namespace {

// energie (forme d'onde) de chaque temps de la grille, 0 si la forme d'onde n'est pas prete
std::vector<double> beatEnergies(const TrackPointer& pTrack, const std::vector<double>& grid, double dur) {
    std::vector<double> e;
    const ConstWaveformPointer pW = pTrack ? pTrack->getWaveform() : ConstWaveformPointer();
    if (!pW || dur <= 0.0) {
        return e;
    }
    const int n = pW->getDataSize();
    if (n < 64 || pW->getCompletion() < n - 4) {
        return e;
    }
    const double perSec = n / dur; // echantillons entrelaces (G, D)
    e.resize(grid.size(), 0.0);
    for (size_t k = 0; k + 1 < grid.size(); ++k) {
        int i0 = static_cast<int>(grid[k] * perSec);
        int i1 = static_cast<int>(grid[k + 1] * perSec);
        i0 = std::clamp(i0 - i0 % 2, 0, n - 2);
        i1 = std::clamp(i1, i0 + 2, n);
        double sum = 0.0;
        int cnt = 0;
        for (int i = i0; i + 1 < i1; i += 2) {
            const double v = static_cast<double>(pW->getAll(i)) + pW->getAll(i + 1) +
                    0.5 * (static_cast<double>(pW->getLow(i)) + pW->getLow(i + 1));
            sum += v * v;
            ++cnt;
        }
        e[k] = cnt > 0 ? std::sqrt(sum / cnt) : 0.0;
    }
    if (!e.empty()) {
        e.back() = e.size() > 1 ? e[e.size() - 2] : 0.0;
    }
    return e;
}

// « montee » au temps k : la musique change (drop, break, entree) au debut d'une mesure
std::vector<double> beatRises(const std::vector<double>& e) {
    std::vector<double> r(e.size(), 0.0);
    for (size_t k = 2; k + 2 < e.size(); ++k) {
        const double after = e[k] + e[k + 1];
        const double before = e[k - 1] + e[k - 2];
        if (after > 0.0 && before > 0.0) {
            const double d = std::log(after / before);
            r[k] = d > 0.0 ? d * d : 0.25 * d * d; // une chute marque aussi un debut de mesure
        }
    }
    return r;
}

} // namespace

bool SectionControl::alignToMixxxGrid() {
    constexpr double kTwoPi = 6.283185307179586;
    if (!m_pTrack || !m_data.valid || m_data.aligned >= kAlignVersion || m_location.isEmpty()) {
        return false;
    }
    const mixxx::BeatsPointer pBeats = m_pTrack->getBeats();
    const double sr = m_pTrack->getSampleRate().toDouble();
    if (!pBeats || sr <= 0.0 || m_data.downbeats.empty()) {
        return false;
    }
    const double dur = m_data.durationSec > 0.0 ? m_data.durationSec : m_pTrack->getDuration();
    std::vector<double> grid;
    {
        auto it = pBeats->iteratorFrom(mixxx::audio::kStartFramePos);
        for (int n = 0; n < 60000 && it != pBeats->cend(); ++n, ++it) {
            const double t = (*it).value() / sr;
            if (t > dur + 1.0) {
                break;
            }
            if (t >= 0.0) {
                grid.push_back(t);
            }
        }
    }
    if (grid.size() < 16) {
        return false;
    }
    // les downbeats poses a la main (editeur) font foi : on ne change pas leur « 1 »
    // (et une structure corrigee a la main n'est pas deplacee d'un temps). Le drapeau
    // « edited » ne suffit pas : ouvrir l'editeur le met deja (copie de la grille).
    bool userDowns = !m_data.anchors.empty();
    for (const auto& sec : m_data.sections) {
        userDowns = userDowns || sec.separate;
    }
    // la forme d'onde sert a voter le « 1 » ; pas prete -> on reessaiera (slotTick)
    const std::vector<double> energy = userDowns ? std::vector<double>() : beatEnergies(m_pTrack, grid, dur);
    if (!userDowns && energy.empty()) {
        return false;
    }
    auto segment = [&grid](double t) {
        auto it = std::upper_bound(grid.begin(), grid.end(), t);
        size_t j = it == grid.begin() ? 0 : static_cast<size_t>(it - grid.begin()) - 1;
        return std::min(j, grid.size() - 2);
    };
    // 1. decalage moyen des mesures de l'analyse par rapport a la grille (demi-temps)
    double cs = 0.0;
    double sn = 0.0;
    int nphi = 0;
    for (double t : m_data.downbeats) {
        if (t < grid.front() || t > grid.back()) {
            continue;
        }
        const size_t j = segment(t);
        const double frac = (t - grid[j]) / std::max(1e-3, grid[j + 1] - grid[j]);
        cs += std::cos(kTwoPi * frac);
        sn += std::sin(kTwoPi * frac);
        ++nphi;
    }
    double phi = 0.0;
    if (nphi >= 4 && std::sqrt(cs * cs + sn * sn) / nphi > 0.5) {
        phi = std::atan2(sn, cs) / kTwoPi;
    }
    auto nearestIdx = [&](double t) {
        if (std::abs(phi) > 0.12) {
            const size_t j = segment(t);
            t -= phi * (grid[j + 1] - grid[j]);
        }
        auto it = std::lower_bound(grid.begin(), grid.end(), t);
        if (it == grid.end()) {
            return static_cast<int>(grid.size()) - 1;
        }
        if (it != grid.begin() && t - *(it - 1) <= *it - t) {
            --it;
        }
        return static_cast<int>(it - grid.begin());
    };
    // 2. mesures de l'analyse -> numeros de temps de la grille
    std::vector<int> idx;
    for (double t : m_data.downbeats) {
        const int k = nearestIdx(t);
        if (idx.empty() || k > idx.back() + 1) {
            idx.push_back(k);
        }
    }
    if (!userDowns && idx.size() >= 4) {
        // 3. le « 1 » vote sur toute la chanson : les grands changements (drops, breaks)
        //    tombent sur le debut des mesures
        const std::vector<double> rise = beatRises(energy);
        auto score = [&](int p, int from, int to) {
            double s = 0.0;
            for (int k = std::max(0, from); k <= to && k < static_cast<int>(rise.size()); ++k) {
                if (((k % 4) + 4) % 4 == p) {
                    s += rise[static_cast<size_t>(k)];
                }
            }
            return s;
        };
        std::array<double, 4> global{};
        for (int p = 0; p < 4; ++p) {
            global[static_cast<size_t>(p)] = score(p, 0, static_cast<int>(grid.size()) - 1);
        }
        const int g = static_cast<int>(std::max_element(global.begin(), global.end()) - global.begin());
        // 4. bouts entre deux mesures irregulieres : on garde leur « 1 » seulement si la
        //    musique de ce bout le confirme clairement ; sinon il prend le « 1 » de la chanson
        std::vector<int> fixed;
        size_t a = 0;
        while (a < idx.size()) {
            size_t b = a;
            while (b + 1 < idx.size() && idx[b + 1] - idx[b] == 4) {
                ++b;
            }
            const int ps = ((idx[a] % 4) + 4) % 4;
            int shift = 0;
            if (ps != g) {
                const int from = idx[a];
                const int to = b + 1 < idx.size() ? idx[b + 1] - 1 : static_cast<int>(grid.size()) - 1;
                const double own = score(ps, from, to);
                const double glob = score(g, from, to);
                if (!(own > 1.6 * glob && own > 0.05)) {
                    shift = g - ps;
                    if (shift > 2) {
                        shift -= 4;
                    } else if (shift < -1) {
                        shift += 4;
                    }
                }
            }
            for (size_t i = a; i <= b; ++i) {
                const int k = idx[i] + shift;
                if (k >= 0 && k < static_cast<int>(grid.size()) && (fixed.empty() || k > fixed.back() + 1)) {
                    fixed.push_back(k);
                }
            }
            a = b + 1;
        }
        // un bout recale laisse un trou de 8 temps (ou plus) : on remet les mesures manquantes
        std::vector<int> filled;
        for (size_t i = 0; i < fixed.size(); ++i) {
            if (!filled.empty()) {
                const int gap = fixed[i] - filled.back();
                if (gap > 4 && gap % 4 == 0) {
                    for (int k = filled.back() + 4; k < fixed[i]; k += 4) {
                        filled.push_back(k);
                    }
                }
            }
            filled.push_back(fixed[i]);
        }
        idx = filled;
    }
    if (idx.empty()) {
        return false;
    }
    // 5. la musique commence souvent sur le tout premier temps : mesures jusqu'au debut
    while (idx.front() - 4 >= 0) {
        idx.insert(idx.begin(), idx.front() - 4);
    }
    SectionData d = m_data;
    double moved = 0.0;
    std::vector<double> downs;
    for (int k : idx) {
        downs.push_back(grid[static_cast<size_t>(k)]);
    }
    d.downbeats = downs;
    std::vector<double> beats;
    for (double t : grid) {
        if (t <= dur) {
            beats.push_back(t);
        }
    }
    d.beats = beats;
    // 6. sections et phrases sur les debuts de mesure
    auto toDown = [&](double t) {
        auto it = std::lower_bound(downs.begin(), downs.end(), t);
        if (it == downs.end()) {
            return downs.back();
        }
        if (it != downs.begin() && t - *(it - 1) <= *it - t) {
            --it;
        }
        return *it;
    };
    for (size_t i = 1; i < d.sections.size(); ++i) {
        const double s = toDown(d.sections[i].startSec);
        moved = std::max(moved, std::abs(s - d.sections[i].startSec));
        d.sections[i].startSec = s;
        d.sections[i - 1].endSec = s;
    }
    if (!d.sections.empty()) {
        // l'Intro commence au premier temps de la grille (pas au tout debut du fichier)
        d.sections.front().startSec = downs.front();
    }
    std::vector<Section> kept;
    for (auto& sec : d.sections) {
        std::vector<double> ph;
        for (double p : sec.phrases) {
            const double s = toDown(p);
            if (s > sec.startSec + 0.05 && s < sec.endSec - 0.05 && (ph.empty() || s > ph.back() + 0.05)) {
                ph.push_back(s);
            }
        }
        sec.phrases = ph;
        if (sec.endSec - sec.startSec < 0.05) {
            continue; // devenue vide
        }
        if (!kept.empty()) {
            kept.back().endSec = sec.startSec;
        }
        kept.push_back(sec);
    }
    if (kept.empty()) {
        return false;
    }
    d.sections = kept;
    for (auto& sec : d.sections) {
        sec.bars = countBars(d, sec.startSec, sec.endSec);
    }
    d.aligned = kAlignVersion;
    qInfo() << "MonDJ : mesures recalees sur la grille" << m_location << "decalage" << phi
            << "deplacement max" << moved << "s";
    m_aligning = true;
    SectionStore::instance()->save(m_location, d);
    m_aligning = false;
    m_data = d;
    return true;
}

} // namespace mondj
