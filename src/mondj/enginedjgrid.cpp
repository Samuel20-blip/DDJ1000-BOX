#include "mondj/enginedjgrid.h"

#include <QAtomicInt>
#include <QByteArray>
#include <QDataStream>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QStringList>
#include <QVariant>
#include <QtEndian>
#include <cmath>
#include <cstring>

namespace mondj {

namespace {

// dossier « Engine Library » : Musique de Windows, sinon <profil>/Music
QString libraryDir() {
    const QStringList candidats = {
            QDir(QStandardPaths::writableLocation(QStandardPaths::MusicLocation))
                    .filePath(QStringLiteral("Engine Library")),
            QDir(QDir::homePath()).filePath(QStringLiteral("Music/Engine Library")),
    };
    for (const QString& c : candidats) {
        if (QFileInfo::exists(QDir(c).filePath(QStringLiteral("Database2/m.db")))) {
            return c;
        }
    }
    return candidats.first();
}

double readBigDouble(const char* p) {
    quint64 v = qFromBigEndian<quint64>(reinterpret_cast<const uchar*>(p));
    double d;
    std::memcpy(&d, &v, sizeof(d));
    return d;
}

double readLittleDouble(const char* p) {
    quint64 v = qFromLittleEndian<quint64>(reinterpret_cast<const uchar*>(p));
    double d;
    std::memcpy(&d, &v, sizeof(d));
    return d;
}

qint64 readBigInt64(const char* p) {
    return qFromBigEndian<qint64>(reinterpret_cast<const uchar*>(p));
}

qint64 readLittleInt64(const char* p) {
    return qFromLittleEndian<qint64>(reinterpret_cast<const uchar*>(p));
}

// beatData = qCompress( double frequence (BE), double longueur (BE), u8 grille posee,
//   i64 n (BE) + n marqueurs, i64 n2 (BE) + n2 marqueurs ajustes ) ;
// marqueur (LE) = double position (echantillons), i64 numero du temps, i32, i32.
std::optional<EngineDjGrid> decode(const QByteArray& blob) {
    const QByteArray raw = qUncompress(blob);
    if (raw.size() < 25) {
        return std::nullopt;
    }
    const char* d = raw.constData();
    const double sr = readBigDouble(d);
    if (!(sr > 1000.0 && sr < 400000.0) || d[16] == 0) {
        return std::nullopt;
    }
    const qint64 n = readBigInt64(d + 17);
    qint64 off = 25 + n * 24;
    if (n < 0 || n > 100000 || off + 8 > raw.size()) {
        return std::nullopt;
    }
    qint64 n2 = readBigInt64(d + off);
    off += 8;
    if (n2 < 2 || n2 > 100000 || off + n2 * 24 > raw.size()) {
        // pas de grille ajustee : on prend la grille d'origine
        n2 = n;
        off = 25;
        if (n2 < 2) {
            return std::nullopt;
        }
    }
    const double s0 = readLittleDouble(d + off);
    const qint64 b0 = readLittleInt64(d + off + 8);
    const double s1 = readLittleDouble(d + off + 24 * (n2 - 1));
    const qint64 b1 = readLittleInt64(d + off + 24 * (n2 - 1) + 8);
    if (b1 == b0) {
        return std::nullopt;
    }
    const double periodSec = (s1 - s0) / static_cast<double>(b1 - b0) / sr;
    if (!(periodSec > 60.0 / 400.0 && periodSec < 60.0 / 30.0)) {
        return std::nullopt;
    }
    double first = s0 / sr - static_cast<double>(b0) * periodSec;
    first -= std::floor(first / periodSec) * periodSec; // premier temps >= 0
    EngineDjGrid g;
    g.bpm = 60.0 / periodSec;
    g.firstBeatSec = first;
    return g;
}

QString normalized(const QString& path) {
    return QDir::cleanPath(QDir::fromNativeSeparators(path)).toLower();
}

} // namespace

std::optional<EngineDjGrid> engineDjGridFor(const QString& location) {
    if (location.isEmpty()) {
        return std::nullopt;
    }
    const QString dir = libraryDir();
    const QString dbPath = QDir(dir).filePath(QStringLiteral("Database2/m.db"));
    if (!QFileInfo::exists(dbPath)) {
        return std::nullopt;
    }
    static QAtomicInt s_counter;
    const QString name = QStringLiteral("mondj_enginedj_%1").arg(s_counter.fetchAndAddRelaxed(1));
    std::optional<EngineDjGrid> result;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), name);
        db.setDatabaseName(dbPath);
        db.setConnectOptions(QStringLiteral("QSQLITE_OPEN_READONLY;QSQLITE_BUSY_TIMEOUT=500"));
        if (!db.open()) {
            qWarning() << "MonDJ : base Engine DJ illisible" << db.lastError().text();
        } else {
            QSqlQuery q(db);
            q.prepare(QStringLiteral(
                    "SELECT t.path, p.beatData FROM Track t JOIN PerformanceData p "
                    "ON p.trackId = t.id WHERE t.filename = ? AND p.beatData IS NOT NULL"));
            q.addBindValue(QFileInfo(location).fileName());
            const QString want = normalized(location);
            if (q.exec()) {
                while (q.next()) {
                    const QString abs = normalized(QDir(dir).absoluteFilePath(q.value(0).toString()));
                    if (abs != want) {
                        continue;
                    }
                    result = decode(q.value(1).toByteArray());
                    if (result) {
                        break;
                    }
                }
            } else {
                qWarning() << "MonDJ : requete Engine DJ" << q.lastError().text();
            }
            db.close();
        }
    }
    QSqlDatabase::removeDatabase(name);
    return result;
}

} // namespace mondj
