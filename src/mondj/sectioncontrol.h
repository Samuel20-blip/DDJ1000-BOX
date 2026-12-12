#pragma once

#include <QObject>
#include <QString>
#include <QTimer>
#include <memory>
#include <vector>

#include "mondj/sectionstore.h"
#include "track/track_decl.h"

class ControlProxy;
class ControlPushButton;
class ControlObject;

namespace mondj {

// Un par deck. Garde les sections de la piste chargee, gere les 8 pads de sections
// (SHIFT + HOT CUE sur le DDJ ou clic dans le logiciel) et le flip (ordre de lecture
// modifie en glissant les sections). Les sauts sont faits par le moteur audio a la
// mesure pres (mondj_jump_from / mondj_jump_to dans LoopingControl).
class SectionControl : public QObject {
    Q_OBJECT
  public:
    explicit SectionControl(const QString& group, QObject* pParent = nullptr);
    ~SectionControl() override;

    static SectionControl* forGroup(const QString& group);

    const SectionData& data() const {
        return m_data;
    }
    QString location() const {
        return m_location;
    }
    double positionSec() const;
    bool hasTrack() const {
        return !m_location.isEmpty();
    }

    // saut a la section i (a la fin de la mesure en cours si la piste joue)
    void jumpToSection(int index);
    // corrections de l'editeur de structure : sauvegarde immediate
    void applyEdit(const SectionData& edited);
    void resetToAnalysis();
    void setOrder(const std::vector<int>& order);

  signals:
    void dataChanged();

  private slots:
    void slotTrackChanged(const QString& group, TrackPointer pNew, TrackPointer pOld);
    void slotStoreChanged(const QString& location);
    void slotTick();

  private:
    void reload();
    double secToFrames(double sec) const;
    void armJump(double fromSec, double toSec);
    void clearJump();

    QString m_group;
    QString m_location;
    SectionData m_data;
    std::unique_ptr<ControlProxy> m_pPlayPos;
    std::unique_ptr<ControlProxy> m_pDuration;
    std::unique_ptr<ControlProxy> m_pSampleRate;
    std::unique_ptr<ControlProxy> m_pPlay;
    std::unique_ptr<ControlProxy> m_pJumpFrom;
    std::unique_ptr<ControlProxy> m_pJumpTo;
    std::vector<std::unique_ptr<ControlPushButton>> m_pads;
    std::unique_ptr<ControlObject> m_pSectionCount;
    std::vector<std::unique_ptr<ControlObject>> m_padTypes;
    std::unique_ptr<ControlObject> m_pActivePad;
    QTimer m_timer;
    int m_flipArmedFrom = -1; // section dont la fin est armee pour le flip
    bool m_padJumpPending = false;
};

} // namespace mondj
