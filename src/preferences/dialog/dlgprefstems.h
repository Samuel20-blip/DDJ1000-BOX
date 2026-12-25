#pragma once

#include "preferences/dialog/dlgpreferencepage.h"
#include "preferences/usersettings.h"

class QCheckBox;
class QLabel;
class QLineEdit;
class QProgressBar;
class QSlider;

/// DDJ-1000BOX : page Stems des Preferences.
class DlgPrefStems : public DlgPreferencePage {
    Q_OBJECT
  public:
    DlgPrefStems(QWidget* pParent, UserSettingsPointer pConfig);

  public slots:
    void slotUpdate() override;
    void slotApply() override;
    void slotResetToDefaults() override;

  private slots:
    void slotRefreshUsed();
    void slotRefreshEngine();
    void slotBrowse();
    void slotClear();

  private:
    UserSettingsPointer m_pConfig;
    QCheckBox* m_pOnLoad;
    QCheckBox* m_pKeep;
    QCheckBox* m_pReset;
    QSlider* m_pMax;
    QLabel* m_pMaxLabel;
    QProgressBar* m_pUsed;
    QLineEdit* m_pFolder;
    QLabel* m_pEngine;
};
