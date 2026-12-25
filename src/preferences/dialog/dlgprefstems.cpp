#include "preferences/dialog/dlgprefstems.h"

#include <QCheckBox>
#include <QDir>
#include <QFileDialog>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QProgressBar>
#include <QPushButton>
#include <QSlider>
#include <QVBoxLayout>

#include "moc_dlgprefstems.cpp"
#include "mondj/stemcache.h"
#include "mondj/stemmanager.h"
#include "util/mondjtexte.h"

using mondj::StemManager;
using mondj::texte;

namespace {
const ConfigKey kAutoReset("[Mixer Profile]", "stem_auto_reset");

QLabel* note(const QString& text) {
    auto* const pLabel = new QLabel(text);
    pLabel->setWordWrap(true);
    return pLabel;
}
} // namespace

DlgPrefStems::DlgPrefStems(QWidget* pParent, UserSettingsPointer pConfig)
        : DlgPreferencePage(pParent),
          m_pConfig(pConfig) {
    auto* const pPage = new QVBoxLayout(this);

    auto* pBox = new QGroupBox(texte("Separate the songs"));
    auto* pColumn = new QVBoxLayout(pBox);
    m_pOnLoad = new QCheckBox(texte("Separate the songs when I load them on a deck"));
    pColumn->addWidget(m_pOnLoad);
    pColumn->addWidget(note(texte("The song plays right away. The STEMS pads blink while it is being separated, then light up when the stems are ready.")));
    pPage->addWidget(pBox);

    pBox = new QGroupBox(texte("Keep the stems on the disk"));
    auto* const pGrid = new QGridLayout(pBox);
    m_pKeep = new QCheckBox(texte("Keep the stems for the next time"));
    pGrid->addWidget(m_pKeep, 0, 0, 1, 3);
    m_pMax = new QSlider(Qt::Horizontal);
    m_pMax->setRange(1, 50);
    m_pMax->setPageStep(5);
    m_pMaxLabel = new QLabel;
    m_pMaxLabel->setMinimumWidth(60);
    pGrid->addWidget(new QLabel(texte("Maximum space")), 1, 0);
    pGrid->addWidget(m_pMax, 1, 1);
    pGrid->addWidget(m_pMaxLabel, 1, 2);
    m_pUsed = new QProgressBar;
    m_pUsed->setAlignment(Qt::AlignCenter);
    auto* const pClear = new QPushButton(texte("Empty"));
    pGrid->addWidget(new QLabel(texte("Used")), 2, 0);
    pGrid->addWidget(m_pUsed, 2, 1);
    pGrid->addWidget(pClear, 2, 2);
    m_pFolder = new QLineEdit;
    m_pFolder->setReadOnly(true);
    auto* const pBrowse = new QPushButton(texte("Change…"));
    pGrid->addWidget(new QLabel(texte("Folder")), 3, 0);
    pGrid->addWidget(m_pFolder, 3, 1);
    pGrid->addWidget(pBrowse, 3, 2);
    pGrid->addWidget(note(texte("When the space is full, the stems you have not used for the longest time are erased. Your songs are never touched.")), 4, 0, 1, 3);
    pPage->addWidget(pBox);

    pBox = new QGroupBox(texte("On the decks"));
    pColumn = new QVBoxLayout(pBox);
    m_pReset = new QCheckBox(texte("Bring back all the stems when I load a new song"));
    pColumn->addWidget(m_pReset);
    pPage->addWidget(pBox);

    pBox = new QGroupBox(texte("Graphics card"));
    pColumn = new QVBoxLayout(pBox);
    m_pEngine = note(QString());
    pColumn->addWidget(m_pEngine);
    pPage->addWidget(pBox);
    pPage->addStretch();

    connect(m_pMax, &QSlider::valueChanged, this, [this](int gb) {
        m_pMaxLabel->setText(texte("%1 GB").arg(gb));
        slotRefreshUsed();
    });
    connect(pClear, &QPushButton::clicked, this, &DlgPrefStems::slotClear);
    connect(pBrowse, &QPushButton::clicked, this, &DlgPrefStems::slotBrowse);
    if (StemManager* const pManager = StemManager::instance()) {
        connect(pManager, &StemManager::engineChanged, this, &DlgPrefStems::slotRefreshEngine);
        connect(pManager, &StemManager::cacheChanged, this, &DlgPrefStems::slotRefreshUsed);
    }
    slotUpdate();
    setScrollSafeGuardForAllInputWidgets(this);
}

void DlgPrefStems::slotUpdate() {
    const StemManager::Settings s = StemManager::settings(m_pConfig);
    m_pOnLoad->setChecked(s.onLoad);
    m_pKeep->setChecked(s.keep);
    m_pFolder->setText(QDir::toNativeSeparators(s.folder));
    m_pMax->setValue(s.maxGb);
    m_pMaxLabel->setText(texte("%1 GB").arg(s.maxGb));
    m_pReset->setChecked(m_pConfig->getValue(kAutoReset, true));
    slotRefreshUsed();
    slotRefreshEngine();
}

void DlgPrefStems::slotApply() {
    m_pConfig->setValue(kAutoReset, m_pReset->isChecked());
    StemManager::Settings s;
    s.onLoad = m_pOnLoad->isChecked();
    s.keep = m_pKeep->isChecked();
    s.maxGb = m_pMax->value();
    s.folder = QDir::fromNativeSeparators(m_pFolder->text());
    if (StemManager* const pManager = StemManager::instance()) {
        pManager->applySettings(s);
    }
}

void DlgPrefStems::slotResetToDefaults() {
    const StemManager::Settings s;
    m_pOnLoad->setChecked(s.onLoad);
    m_pKeep->setChecked(s.keep);
    m_pMax->setValue(s.maxGb);
    m_pFolder->setText(QDir::toNativeSeparators(StemManager::defaultFolder()));
    m_pReset->setChecked(true);
}

void DlgPrefStems::slotRefreshUsed() {
    const QString folder = StemManager::settings(m_pConfig).folder;
    const double used = static_cast<double>(mondj::StemCache::used(folder)) / (1 << 30);
    m_pUsed->setRange(0, 1000);
    m_pUsed->setValue(std::min(1000, static_cast<int>(1000 * used / std::max(1, m_pMax->value()))));
    m_pUsed->setFormat(texte("%1 GB of %2 GB, %3 songs")
                               .arg(QLocale().toString(used, 'f', 1))
                               .arg(m_pMax->value())
                               .arg(mondj::StemCache::count(folder)));
}

void DlgPrefStems::slotRefreshEngine() {
    const StemManager* const pManager = StemManager::instance();
    QString text;
    switch (pManager ? pManager->engineState() : StemManager::Engine::Missing) {
    case StemManager::Engine::Ready: {
        text = texte("%1, ready.").arg(pManager->cardName());
        if (pManager->speed() > 0) {
            text += QLatin1Char(' ') + texte("About %1 seconds for a 4-minute song.").arg(qRound(240.0 / pManager->speed()));
        }
        break;
    }
    case StemManager::Engine::Starting:
        text = texte("Getting ready…");
        break;
    case StemManager::Engine::NoCard:
        text = texte("No NVIDIA graphics card was found: the songs cannot be separated on this computer.");
        break;
    case StemManager::Engine::Error:
        text = texte("The separation could not start. Click OK to try again, or restart the software.");
        break;
    case StemManager::Engine::Missing:
        text = texte("The stem separation is off, or not installed on this computer.");
        break;
    }
    m_pEngine->setText(text);
}

void DlgPrefStems::slotBrowse() {
    const QString folder = QFileDialog::getExistingDirectory(this, texte("Folder for the stems"), m_pFolder->text());
    if (!folder.isEmpty()) {
        m_pFolder->setText(QDir::toNativeSeparators(folder));
    }
}

void DlgPrefStems::slotClear() {
    if (StemManager* const pManager = StemManager::instance()) {
        pManager->clearCache();
    }
}
