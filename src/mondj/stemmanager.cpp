#include "mondj/stemmanager.h"

#ifdef __WINDOWS__
#include <windows.h>
#endif

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>
#include <algorithm>
#include <functional>

#include "engine/channels/enginedeck.h"
#include "engine/enginebuffer.h"
#include "mixer/playerinfo.h"
#include "moc_stemmanager.cpp"
#include "mondj/stemcache.h"
#include "mondj/stemkey.h"
#include "sources/audiosourcestereoproxy.h"
#include "sources/soundsourceproxy.h"
#include "track/track.h"
#include "util/logger.h"

namespace mondj {

namespace {

const mixxx::Logger kLogger("MonDJ Stems");
const QString kGroup = QStringLiteral("[MonDJStems]");
constexpr double kMaxMinutes = 20.0; // au-dela, les stems prendraient trop de memoire vive
constexpr SINT kDecodeFrames = 16384;
StemManager* s_pInstance = nullptr;

QByteArray line(const QJsonObject& message) {
    return QJsonDocument(message).toJson(QJsonDocument::Compact) + '\n';
}

QString enginePython(const UserSettingsPointer& pConfig) {
    const QString fromConfig = pConfig->getValueString(ConfigKey(kGroup, QStringLiteral("python")));
    if (!fromConfig.isEmpty()) {
        return fromConfig;
    }
    return QDir(QStandardPaths::writableLocation(QStandardPaths::DesktopLocation))
            .filePath(QStringLiteral("Mon logiciel DJ/outils/venv/Scripts/python.exe"));
}

/// La chanson, lue par le meme decodeur que le deck (donc alignee a l'echantillon pres).
bool decodeSong(const TrackPointer& pTrack, const QString& path, int* pSampleRate, std::int64_t* pFrames, const std::function<bool()>& stop) {
    mixxx::AudioSource::OpenParams params;
    params.setChannelCount(mixxx::audio::ChannelCount::stereo());
    mixxx::AudioSourcePointer pSource = SoundSourceProxy(pTrack).openAudioSource(params);
    if (!pSource) {
        return false;
    }
    if (pSource->getSignalInfo().getChannelCount() != mixxx::audio::ChannelCount::stereo()) {
        pSource = mixxx::AudioSourceStereoProxy::create(pSource, kDecodeFrames);
    }
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    mixxx::IndexRange range = pSource->frameIndexRange();
    if (range.empty() || range.start() < 0) {
        return false;
    }
    *pSampleRate = static_cast<int>(pSource->getSignalInfo().getSampleRate());
    *pFrames = range.end();
    mixxx::SampleBuffer buffer(kDecodeFrames * 2);
    // le fichier commence toujours a l'image 0, meme si le decodeur commence plus loin
    if (range.start() > 0) {
        file.write(QByteArray(static_cast<qsizetype>(range.start()) * 2 * sizeof(CSAMPLE), '\0'));
    }
    while (!range.empty()) {
        if (stop()) {
            return false;
        }
        const auto chunk = range.splitAndShrinkFront(std::min<SINT>(kDecodeFrames, range.length()));
        buffer.clear();
        const auto read = pSource->readSampleFrames(
                mixxx::WritableSampleFrames(chunk, mixxx::SampleBuffer::WritableSlice(buffer)));
        // une partie illisible reste du silence, a sa place
        mixxx::SampleBuffer placed(chunk.length() * 2);
        placed.clear();
        if (!read.frameIndexRange().empty()) {
            std::copy_n(read.readableData(),
                    read.frameLength() * 2,
                    placed.data() + (read.frameIndexRange().start() - chunk.start()) * 2);
        }
        const qint64 bytes = static_cast<qint64>(chunk.length()) * 2 * sizeof(CSAMPLE);
        if (file.write(reinterpret_cast<const char*>(placed.data()), bytes) != bytes) {
            return false; // disque plein
        }
    }
    return file.flush();
}

} // namespace

// ---- vie du gestionnaire ------------------------------------------------

StemManager* StemManager::instance() {
    return s_pInstance;
}

void StemManager::create(UserSettingsPointer pConfig, Decks decks) {
    destroy();
    s_pInstance = new StemManager(pConfig, std::move(decks));
}

void StemManager::destroy() {
    delete s_pInstance;
    s_pInstance = nullptr;
}

QString StemManager::defaultFolder() {
    return QDir(QStandardPaths::writableLocation(QStandardPaths::MusicLocation))
            .filePath(QStringLiteral("DDJ-1000BOX/Stems"));
}

StemManager::Settings StemManager::settings(const UserSettingsPointer& pConfig) {
    Settings s;
    s.onLoad = pConfig->getValue(ConfigKey(kGroup, QStringLiteral("on_load")), true);
    s.keep = pConfig->getValue(ConfigKey(kGroup, QStringLiteral("keep")), true);
    s.maxGb = std::clamp(pConfig->getValue(ConfigKey(kGroup, QStringLiteral("max_gb")), 5), 1, 50);
    s.folder = pConfig->getValueString(ConfigKey(kGroup, QStringLiteral("folder")));
    if (s.folder.isEmpty()) {
        s.folder = defaultFolder();
    }
    return s;
}

StemManager::StemManager(UserSettingsPointer pConfig, Decks decks)
        : m_pConfig(pConfig),
          m_listDecks(std::move(decks)),
          m_settings(settings(pConfig)),
          m_python(enginePython(pConfig)) {
    m_loader.setMaxThreadCount(1);
    m_loader.setThreadPriority(QThread::LowPriority);
    m_sharedSettings = m_settings;
    if (m_settings.onLoad && QFile::exists(m_python)) {
        // Le moteur s'ouvre en ~10 s : apres le demarrage et la connexion du DDJ, pour ne pas les ralentir.
        // Les chansons chargees d'ici la attendent leur tour.
        m_engineState = Engine::Starting;
        QTimer::singleShot(qEnvironmentVariableIsSet("MONDJ_STEMS_ESSAI") ? 0 : 8000, this, [this] {
            const QMutexLocker lock(&m_mutex);
            m_engineWanted = true;
            m_wake.wakeAll();
        });
    }
    connect(&PlayerInfo::instance(), &PlayerInfo::trackChanged, this, &StemManager::slotTick, Qt::QueuedConnection);
    connect(&m_timer, &QTimer::timeout, this, &StemManager::slotTick);
    m_timer.start(250);
    m_pThread.reset(QThread::create([this] { run(); }));
    m_pThread->setObjectName(QStringLiteral("MonDJ Stems"));
    m_pThread->start(QThread::LowPriority);
}

StemManager::~StemManager() {
    m_timer.stop();
    {
        const QMutexLocker lock(&m_mutex);
        m_stop = true;
        m_jobs.clear();
        m_wake.wakeAll();
    }
    m_pThread->wait();
    m_loader.clear();
    m_loader.waitForDone();
    if (!m_settings.keep) {
        StemCache::prune(m_settings.folder, 0);
    }
}

void StemManager::applySettings(const Settings& s) {
    const auto set = [this](const char* name, const auto& value) {
        m_pConfig->setValue(ConfigKey(kGroup, QString::fromLatin1(name)), value);
    };
    set("on_load", s.onLoad);
    set("keep", s.keep);
    set("max_gb", s.maxGb);
    set("folder", s.folder == defaultFolder() ? QString() : s.folder);
    if (s.folder != m_settings.folder) {
        // les stems deja faits suivent dans le nouveau dossier
        m_loader.start([this, from = m_settings.folder, to = s.folder] {
            StemCache::move(from, to);
            QMetaObject::invokeMethod(this, [this] { emit cacheChanged(); }, Qt::QueuedConnection);
        });
    }
    m_settings = s;
    m_failed.clear();
    {
        const QMutexLocker lock(&m_mutex);
        m_sharedSettings = s;
        if (s.onLoad && m_engineState != Engine::Ready) {
            m_engineWanted = true; // l'installation a pu changer : on reessaie
        }
        m_wake.wakeAll();
    }
    StemCache::prune(s.folder, qint64(s.maxGb) << 30, filesInUse());
    emit cacheChanged();
    slotTick();
}

double StemManager::speed() const {
    return m_pConfig->getValue(ConfigKey(kGroup, QStringLiteral("speed")), 0.0);
}

void StemManager::clearCache() {
    StemCache::prune(m_settings.folder, 0);
    emit cacheChanged();
}

QStringList StemManager::filesInUse() const {
    QStringList files;
    for (const DeckState& d : m_decks) {
        if (const TrackPointer pTrack = PlayerInfo::instance().getTrackInfo(d.group)) {
            files << QFileInfo(StemCache::fileFor(m_settings.folder, pTrack->getLocation(), pTrack->getDuration(), static_cast<int>(pTrack->getSampleRate())))
                             .absoluteFilePath();
        }
    }
    return files;
}

// ---- fil de l'interface -------------------------------------------------

void StemManager::refreshDecks() {
    const QList<EngineDeck*> decks = m_listDecks();
    for (qsizetype i = static_cast<qsizetype>(m_decks.size()); i < decks.size(); ++i) {
        m_decks.push_back(DeckState{decks[i]->getGroup(), decks[i]});
    }
}

// Regarde ce que chaque deck a et ce qui lui manque. Sans danger a n'importe quel moment.
void StemManager::slotTick() {
    refreshDecks();
    std::vector<Job> wanted;
    QSet<std::uint64_t> onDecks;
    for (DeckState& d : m_decks) {
        const auto show = [&d](State state) { d.pDeck->mondjSetStemsState(state, false); };
        StemMixer* const pMixer = d.pDeck->getEngineBuffer()->mondjStemMixer();
        pMixer->purge();
        const TrackPointer pTrack = PlayerInfo::instance().getTrackInfo(d.group);
        if (!pTrack) {
            show(None);
            continue;
        }
        if (!pTrack->getStemInfo().isEmpty()) { // vrai fichier .stem.mp4 : Mixxx s'en occupe
            d.pDeck->mondjSetStemsState(Ready, true);
            continue;
        }
        const QString location = pTrack->getLocation();
        const std::uint64_t key = stemKey(location);
        onDecks.insert(key);
        if (pMixer->expected() != key) {
            show(None); // chargement en cours
            continue;
        }
        if (!pMixer->ready()) {
            if (const auto pData = m_memory.value(key).lock()) {
                if (d.pDeck->mondjStemsState() == Preparing) {
                    d.pDeck->mondjResetStems();
                }
                pMixer->publish(pData);
            }
        }
        if (pMixer->ready()) {
            show(Ready);
            continue;
        }
        if (m_loading.contains(key)) {
            show(Preparing);
            continue;
        }
        const double duration = pTrack->getDuration();
        const int sampleRate = static_cast<int>(pTrack->getSampleRate());
        if (m_failed.contains(key) || duration <= 0 || duration > kMaxMinutes * 60 || sampleRate <= 0) {
            show(None);
            continue;
        }
        const QString cacheFile = StemCache::fileFor(m_settings.folder, location, duration, sampleRate);
        if (QFile::exists(cacheFile)) {
            startLoad(key, cacheFile);
            show(Preparing);
            continue;
        }
        const bool possible = m_settings.onLoad &&
                (m_engineState == Engine::Ready || m_engineState == Engine::Starting);
        show(possible ? Preparing : None);
        if (possible) {
            wanted.push_back(Job{key, pTrack, cacheFile});
        }
    }

    const QMutexLocker lock(&m_mutex);
    m_onDecks = onDecks;
    m_jobs.erase(std::remove_if(m_jobs.begin(), m_jobs.end(), [&](const Job& j) {
        return std::none_of(wanted.begin(), wanted.end(), [&](const Job& w) { return w.key == j.key; });
    }), m_jobs.end());
    for (Job& w : wanted) {
        if (w.key != m_current && std::none_of(m_jobs.begin(), m_jobs.end(), [&](const Job& j) { return j.key == w.key; })) {
            m_jobs.push_back(std::move(w));
            m_wake.wakeAll();
        }
    }
}

void StemManager::startLoad(std::uint64_t key, const QString& cacheFile) {
    m_loading.insert(key);
    m_loader.start([this, key, cacheFile] {
        std::shared_ptr<const StemData> pData = StemCache::load(cacheFile, key);
        if (pData) {
            StemCache::touch(cacheFile);
        }
        // fichier abime : efface par load(), la chanson sera separee de nouveau
        QMetaObject::invokeMethod(this, [this, key, pData] { finished(key, pData, false); }, Qt::QueuedConnection);
    });
}

void StemManager::finished(std::uint64_t key, std::shared_ptr<const StemData> pData, bool failed) {
    m_loading.remove(key);
    if (failed) {
        m_failed.insert(key);
    }
    if (pData) {
        m_memory.removeIf([](const auto& it) { return it.value().expired(); });
        m_memory.insert(key, pData);
    }
    slotTick(); // pData vit encore ici : chaque deck concerne en prend une reference
}

void StemManager::setEngineState(Engine state, const QString& card) {
    m_engineState = state;
    m_cardName = card;
    emit engineChanged();
    slotTick();
}

// ---- fil de separation --------------------------------------------------

bool StemManager::stopping() {
    const QMutexLocker lock(&m_mutex);
    return m_stop;
}

/// Plus sur aucun deck pendant qu'une autre chanson attend : on passe a la suivante.
bool StemManager::abandoned(std::uint64_t key) {
    const QMutexLocker lock(&m_mutex);
    return m_stop || (!m_onDecks.contains(key) && !m_jobs.empty());
}

bool StemManager::startEngine(QProcess* pProcess) {
    const auto report = [this](Engine state, const QString& card = QString()) {
        QMetaObject::invokeMethod(this, [this, state, card] { setEngineState(state, card); }, Qt::QueuedConnection);
    };
    if (!QFile::exists(m_python)) {
        kLogger.info() << "moteur absent :" << m_python;
        report(Engine::Missing);
        return false;
    }
    report(Engine::Starting);
    const QString script = QDir(m_pConfig->getSettingsPath()).filePath(QStringLiteral("mondj_stems.py"));
    QFile source(QStringLiteral(":/stems/mondj_stems.py"));
    QFile target(script);
    if (source.open(QIODevice::ReadOnly) && target.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        target.write(source.readAll());
        target.close();
    }
#ifdef __WINDOWS__
    // sans fenetre, et toujours derriere le son et l'affichage
    pProcess->setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments* pArgs) {
        pArgs->flags |= CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS;
    });
#endif
    pProcess->setProcessChannelMode(QProcess::SeparateChannels);
    pProcess->setStandardErrorFile(QDir(m_pConfig->getSettingsPath()).filePath(QStringLiteral("mondj_stems.log")));
    pProcess->start(m_python, {QStringLiteral("-I"), QStringLiteral("-u"), QStringLiteral("-X"), QStringLiteral("utf8"), script});
    QElapsedTimer timer;
    timer.start();
    while (pProcess->state() != QProcess::NotRunning && timer.elapsed() < 180000 && !stopping()) {
        if (!pProcess->canReadLine() && !pProcess->waitForReadyRead(100)) {
            continue;
        }
        while (pProcess->canReadLine()) {
            const QJsonObject m = QJsonDocument::fromJson(pProcess->readLine()).object();
            if (m.value(QStringLiteral("pret")).toBool()) {
                const QString card = m.value(QStringLiteral("carte")).toString();
                kLogger.info() << "moteur pret en" << timer.elapsed() << "ms sur" << card;
                report(Engine::Ready, card);
                return true;
            }
            if (m.contains(QStringLiteral("pret"))) {
                const QString error = m.value(QStringLiteral("erreur")).toString();
                kLogger.warning() << "moteur refuse :" << error;
                report(error == QStringLiteral("carte") ? Engine::NoCard : Engine::Error);
                return false;
            }
        }
    }
    if (!stopping()) {
        kLogger.warning() << "le moteur n'a pas demarre :" << pProcess->errorString();
        report(Engine::Error);
    }
    return false;
}

void StemManager::run() {
    QProcess process; // vit dans ce fil
    bool ready = false;
    int crashes = 0;
    int id = 0;
    const auto close = [&process] {
        if (process.state() != QProcess::NotRunning) {
            process.closeWriteChannel(); // il se ferme tout seul
            if (!process.waitForFinished(1500)) {
                process.kill();
                process.waitForFinished(3000);
            }
        }
    };
    while (true) {
        Job job;
        bool start = false;
        Settings s;
        {
            const QMutexLocker lock(&m_mutex);
            while (!m_stop && !m_engineWanted && !(ready && !m_jobs.empty())) {
                m_wake.wait(&m_mutex);
            }
            if (m_stop) {
                break;
            }
            start = m_engineWanted && !ready;
            m_engineWanted = false;
            s = m_sharedSettings;
            if (ready && !m_jobs.empty()) {
                job = m_jobs.front();
                m_jobs.erase(m_jobs.begin());
                m_current = job.key;
            }
        }
        if (start) {
            close();
            ready = startEngine(&process);
        }
        if (!job.key) {
            continue;
        }

        QElapsedTimer timer;
        timer.start();
        int sampleRate = 0;
        QString error;
        s_busy = true;
        const std::shared_ptr<StemData> pData = separate(&process, job, ++id, &sampleRate, &error);
        s_busy = false;
        const bool cancelled = !pData && error.isEmpty();
        if (pData) {
            const double speed = (pData->frames / static_cast<double>(sampleRate)) / std::max(0.1, timer.elapsed() / 1000.0);
            QMetaObject::invokeMethod(this, [this, speed] { m_pConfig->setValue(ConfigKey(kGroup, QStringLiteral("speed")), speed); }, Qt::QueuedConnection);
            kLogger.info() << "stems prets en" << timer.elapsed() << "ms :" << job.pTrack->getLocation();
            crashes = 0;
        } else if (!cancelled) {
            kLogger.warning() << "stems impossibles :" << job.pTrack->getLocation() << error;
        }
        const std::uint64_t key = job.key;
        {
            const QMutexLocker lock(&m_mutex);
            m_current = 0;
        }
        const bool failed = !pData && !cancelled;
        QMetaObject::invokeMethod(this, [this, key, pData, failed] { finished(key, pData, failed); }, Qt::QueuedConnection);
        if (pData) {
            // apres la remise au deck : l'ecriture ne retarde pas les pads
            if (!StemCache::save(job.cacheFile, *pData, sampleRate)) {
                kLogger.warning() << "reserve : ecriture impossible" << job.cacheFile;
            }
            StemCache::prune(s.folder, qint64(s.maxGb) << 30, {QFileInfo(job.cacheFile).absoluteFilePath()});
            QMetaObject::invokeMethod(this, [this] { emit cacheChanged(); }, Qt::QueuedConnection);
        }
        if (process.state() == QProcess::NotRunning && !stopping()) {
            ready = false;
            const QMutexLocker lock(&m_mutex);
            m_engineWanted = ++crashes <= 3;
            if (!m_engineWanted) {
                QMetaObject::invokeMethod(this, [this] { setEngineState(Engine::Error, {}); }, Qt::QueuedConnection);
            }
        }
    }
    close();
}

/// nullptr et *pError vide : abandonnee (la chanson n'est plus la).
std::shared_ptr<StemData> StemManager::separate(QProcess* pProcess, const Job& job, int id, int* pSampleRate, QString* pError) {
    const QString folder = QFileInfo(job.cacheFile).absolutePath();
    QDir().mkpath(folder);
    const QString input = QDir(folder).filePath(QStringLiteral("travail.f32"));
    const QString output = QDir(folder).filePath(QStringLiteral("travail.s16"));
    struct Cleanup {
        QString a, b;
        ~Cleanup() {
            QFile::remove(a);
            QFile::remove(b);
        }
    } cleanup{input, output};

    std::int64_t frames = 0;
    if (!decodeSong(job.pTrack, input, pSampleRate, &frames, [&] { return abandoned(job.key); })) {
        if (!abandoned(job.key)) {
            *pError = QStringLiteral("lecture de la chanson ou ecriture dans ") + folder;
        }
        return nullptr;
    }
    pProcess->write(line({{QStringLiteral("id"), id},
            {QStringLiteral("entree"), input},
            {QStringLiteral("sortie"), output},
            {QStringLiteral("rate"), *pSampleRate}}));
    bool cancelSent = false;
    while (true) {
        if (stopping()) {
            return nullptr;
        }
        if (!cancelSent && abandoned(job.key)) {
            pProcess->write(line({{QStringLiteral("annule"), id}}));
            cancelSent = true;
        }
        if (!pProcess->canReadLine() && !pProcess->waitForReadyRead(100)) {
            if (pProcess->state() == QProcess::NotRunning) {
                *pError = QStringLiteral("le moteur s'est ferme");
                return nullptr;
            }
            continue;
        }
        while (pProcess->canReadLine()) {
            const QJsonObject m = QJsonDocument::fromJson(pProcess->readLine()).object();
            if (m.value(QStringLiteral("id")).toInt() != id) {
                continue;
            }
            if (m.contains(QStringLiteral("erreur"))) {
                const QString error = m.value(QStringLiteral("erreur")).toString();
                if (error != QStringLiteral("annule")) {
                    *pError = error;
                }
                return nullptr;
            }
            if (!m.value(QStringLiteral("ok")).toBool()) {
                continue;
            }
            auto pData = std::make_shared<StemData>();
            pData->key = job.key;
            pData->frames = frames;
            pData->pcm.resize(static_cast<std::size_t>(frames) * StemData::kChannels);
            const qint64 bytes = static_cast<qint64>(pData->pcm.size() * sizeof(std::int16_t));
            QFile file(output);
            if (!file.open(QIODevice::ReadOnly) || file.read(reinterpret_cast<char*>(pData->pcm.data()), bytes) != bytes) {
                *pError = QStringLiteral("resultat incomplet");
                return nullptr;
            }
            return pData;
        }
    }
}

} // namespace mondj
