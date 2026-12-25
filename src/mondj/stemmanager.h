#pragma once

#include <QHash>
#include <QList>
#include <QMutex>
#include <QObject>
#include <QSet>
#include <QString>
#include <QThread>
#include <QThreadPool>
#include <QTimer>
#include <QWaitCondition>
#include <atomic>
#include <functional>
#include <memory>
#include <vector>

#include "mondj/stemmixer.h"
#include "preferences/usersettings.h"
#include "track/track_decl.h"

class QProcess;
class EngineDeck;

namespace mondj {

/// Stems : separe les chansons chargees, sans jamais retarder la lecture.
/// La chanson joue tout de suite ; les stems arrivent dans le deck quand ils sont prets.
class StemManager : public QObject {
    Q_OBJECT
  public:
    /// Valeurs de [ChannelN],mondj_stems_etat
    enum State { None = 0, Preparing = 1, Ready = 2 };
    enum class Engine { Missing, Starting, Ready, NoCard, Error };

    struct Settings {
        bool onLoad = true;     // separer les chansons quand on les charge
        bool keep = true;       // garder les stems pour la prochaine fois
        int maxGb = 5;
        QString folder;
    };

    static StemManager* instance();
    using Decks = std::function<QList<EngineDeck*>()>; // decks 1 a 4 qui existent en ce moment
    static void create(UserSettingsPointer pConfig, Decks decks);
    static void destroy();

    StemManager(UserSettingsPointer pConfig, Decks decks);
    ~StemManager() override;

    static Settings settings(const UserSettingsPointer& pConfig);
    static QString defaultFolder();
    void applySettings(const Settings& settings);

    Engine engineState() const {
        return m_engineState;
    }
    QString cardName() const {
        return m_cardName;
    }
    /// Vide la reserve (les stems deja dans les decks restent en place).
    void clearCache();
    /// Duree de musique separee par seconde sur cet ordinateur (0 : pas encore mesuree).
    double speed() const;
    /// Une chanson est en train d'etre separee (la carte graphique travaille).
    static inline std::atomic<bool> s_busy{false};

  signals:
    void engineChanged();
    void cacheChanged();

  private slots:
    void slotTick();

  private:
    struct DeckState {
        QString group;
        EngineDeck* pDeck;
    };
    struct Job {
        std::uint64_t key = 0;
        TrackPointer pTrack;
        QString cacheFile;
    };

    void refreshDecks();
    void startLoad(std::uint64_t key, const QString& cacheFile);
    void finished(std::uint64_t key, std::shared_ptr<const StemData> pData, bool failed);
    void setEngineState(Engine state, const QString& card);
    QStringList filesInUse() const;

    // fil de separation
    void run();
    bool abandoned(std::uint64_t key);
    bool stopping();
    std::shared_ptr<StemData> separate(QProcess* pProcess, const Job& job, int id, int* pSampleRate, QString* pError);
    bool startEngine(QProcess* pProcess);

    UserSettingsPointer m_pConfig;
    Decks m_listDecks;
    Settings m_settings;
    std::vector<DeckState> m_decks;
    QTimer m_timer;
    QThreadPool m_loader;
    QHash<std::uint64_t, std::weak_ptr<const StemData>> m_memory; // meme chanson sur deux decks : une seule copie
    QSet<std::uint64_t> m_loading;
    QSet<std::uint64_t> m_failed;
    Engine m_engineState = Engine::Missing;
    QString m_cardName;
    QString m_python;

    std::unique_ptr<QThread> m_pThread;
    QMutex m_mutex;
    QWaitCondition m_wake;
    // proteges par m_mutex
    bool m_stop = false;
    bool m_engineWanted = false; // demarrer (ou reessayer) le moteur
    std::vector<Job> m_jobs; // chansons des decks a separer, dans l'ordre ou elles ont ete chargees
    std::uint64_t m_current = 0;
    QSet<std::uint64_t> m_onDecks;
    Settings m_sharedSettings;
};

} // namespace mondj
