#include "mondj/sectioncontrol.h"

#include <QCoreApplication>
#include <QHash>
#include <algorithm>

#include "control/controlobject.h"
#include "control/controlproxy.h"
#include "control/controlpushbutton.h"
#include "mixer/playerinfo.h"
#include "moc_sectioncontrol.cpp"
#include "track/track.h"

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
    connect(&PlayerInfo::instance(), &PlayerInfo::trackChanged, this, &SectionControl::slotTrackChanged);
    connect(SectionStore::instance(), &SectionStore::changed, this, &SectionControl::slotStoreChanged);
    connect(&m_timer, &QTimer::timeout, this, &SectionControl::slotTick);
    m_timer.start(40);
    registry().insert(group, this);
    TrackPointer pTrack = PlayerInfo::instance().getTrackInfo(group);
    m_location = pTrack ? pTrack->getLocation() : QString();
    reload();
}

SectionControl::~SectionControl() {
    registry().remove(m_group);
}

SectionControl* SectionControl::forGroup(const QString& group) {
    SectionControl* p = registry().value(group, nullptr);
    if (!p && group.startsWith(QStringLiteral("[Channel"))) {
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
    clearJump();
    reload();
}

void SectionControl::slotStoreChanged(const QString& location) {
    if (location == m_location) {
        reload();
    }
}

void SectionControl::reload() {
    m_data = m_location.isEmpty() ? SectionData() : SectionStore::instance()->load(m_location);
    m_pSectionCount->set(static_cast<double>(m_data.sections.size()));
    static const char* const kTypes[] = {"Intro", "Groove", "Buildup", "Drop", "Break", "Outro"};
    const std::vector<int> pads = m_data.valid ? m_data.smartPads() : std::vector<int>(8, -1);
    for (size_t i = 0; i < m_padTypes.size(); ++i) {
        double t = 0.0;
        const int si = i < pads.size() ? pads[i] : -1;
        if (si >= 0 && si < static_cast<int>(m_data.sections.size())) {
            for (int k = 0; k < 6; ++k) {
                if (m_data.sections[static_cast<size_t>(si)].label == kTypes[k]) {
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
    // en lecture : saut a la prochaine mesure, comme en quantize
    const double now = positionSec() + 0.06;
    const auto it = std::upper_bound(m_data.downbeats.begin(), m_data.downbeats.end(), now);
    if (it == m_data.downbeats.end()) {
        return;
    }
    armJump(*it, target);
    m_padJumpPending = true;
}

void SectionControl::slotTick() {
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
    if (m_padJumpPending) {
        if (m_pJumpFrom->get() < 0.0) {
            m_padJumpPending = false; // le saut a eu lieu
        }
        return;
    }
    if (!m_data.valid || m_data.order.empty() || m_pPlay->get() <= 0.0) {
        return;
    }
    // flip : a la fin de la section en cours, on enchaine sur la suivante de l'ordre choisi
    const int cur = m_data.sectionAt(positionSec());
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
        if (positionSec() < s.endSec - 0.03) {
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
    emit dataChanged();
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

} // namespace mondj
