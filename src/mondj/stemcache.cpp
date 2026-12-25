#include "mondj/stemcache.h"

#ifdef __WINDOWS__
#define ENABLE_SNDFILE_WINDOWS_PROTOTYPES 1
#include <windows.h>
#endif
#include <sndfile.h>

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <cstring>

namespace mondj {

namespace {

const QString kSuffix = QStringLiteral(".stems.flac");

SNDFILE* openSound(const QString& path, int mode, SF_INFO* pInfo) {
#ifdef __WINDOWS__
    return sf_wchar_open(QDir::toNativeSeparators(path).toStdWString().c_str(), mode, pInfo);
#else
    return sf_open(QFile::encodeName(path).constData(), mode, pInfo);
#endif
}

QFileInfoList files(const QString& folder) {
    // du plus ancien au plus recent
    return QDir(folder).entryInfoList({QLatin1Char('*') + kSuffix}, QDir::Files, QDir::Time | QDir::Reversed);
}

} // namespace

QString StemCache::fileFor(const QString& folder, const QString& songLocation, double durationSec, int sampleRate) {
    const QString id = songLocation + QLatin1Char('|') + QString::number(qRound64(durationSec * 100)) + QLatin1Char('|') +
            QString::number(sampleRate);
    const QByteArray hash = QCryptographicHash::hash(id.toUtf8(), QCryptographicHash::Sha1).toHex().left(20);
    return QDir(folder).filePath(QString::fromLatin1(hash) + kSuffix);
}

std::shared_ptr<StemData> StemCache::load(const QString& path, std::uint64_t key) {
    if (!QFile::exists(path)) {
        return nullptr;
    }
    SF_INFO info;
    std::memset(&info, 0, sizeof(info));
    SNDFILE* const pFile = openSound(path, SFM_READ, &info);
    std::shared_ptr<StemData> pData;
    if (pFile && info.channels == StemData::kChannels && info.frames > 0) {
        pData = std::make_shared<StemData>();
        pData->key = key;
        pData->frames = info.frames;
        pData->pcm.resize(static_cast<std::size_t>(info.frames) * StemData::kChannels);
        if (sf_readf_short(pFile, pData->pcm.data(), info.frames) != info.frames) {
            pData.reset();
        }
    }
    if (pFile) {
        sf_close(pFile);
    }
    if (!pData) {
        QFile::remove(path);
    }
    return pData;
}

bool StemCache::save(const QString& path, const StemData& data, int sampleRate) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    const QString temp = path + QStringLiteral(".part");
    SF_INFO info;
    std::memset(&info, 0, sizeof(info));
    info.channels = StemData::kChannels;
    info.samplerate = sampleRate;
    info.format = SF_FORMAT_FLAC | SF_FORMAT_PCM_16;
    SNDFILE* const pFile = openSound(temp, SFM_WRITE, &info);
    if (!pFile) {
        return false;
    }
    const sf_count_t written = sf_writef_short(pFile, data.pcm.data(), data.frames);
    const bool ok = sf_close(pFile) == 0 && written == data.frames;
    if (ok) {
        QFile::remove(path);
    }
    if (!ok || !QFile::rename(temp, path)) {
        QFile::remove(temp);
        return false;
    }
    return true;
}

void StemCache::touch(const QString& path) {
    QFile file(path);
    if (file.open(QIODevice::ReadWrite | QIODevice::ExistingOnly)) {
        file.setFileTime(QDateTime::currentDateTime(), QFileDevice::FileModificationTime);
    }
}

qint64 StemCache::used(const QString& folder) {
    qint64 total = 0;
    for (const QFileInfo& f : files(folder)) {
        total += f.size();
    }
    return total;
}

int StemCache::count(const QString& folder) {
    return static_cast<int>(files(folder).size());
}

void StemCache::move(const QString& from, const QString& to) {
    QDir().mkpath(to);
    for (const QFileInfo& f : files(from)) {
        QFile::rename(f.absoluteFilePath(), QDir(to).filePath(f.fileName()));
    }
}

int StemCache::prune(const QString& folder, qint64 maxBytes, const QStringList& keep) {
    qint64 total = used(folder);
    int removed = 0;
    for (const QFileInfo& f : files(folder)) {
        if (total <= maxBytes) {
            break;
        }
        if (!keep.contains(f.absoluteFilePath()) && QFile::remove(f.absoluteFilePath())) {
            total -= f.size();
            ++removed;
        }
    }
    return removed;
}

} // namespace mondj
