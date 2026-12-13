#include "mondj/recalagemp3.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QSet>
#include <QSqlError>
#include <QSqlQuery>
#include <QTextStream>
#include <QVariant>
#include <algorithm>
#include <cmath>
#include <vector>

#include "library/dao/analysisdao.h"
#include "mondj/sectionstore.h"
#include "track/beats.h"
#include "track/trackid.h"
#include "util/cmdlineargs.h"

namespace mondj {

std::optional<int> mesurerDecalageMp3(const QString& location) {
    // Meme lecture de la 1re trame que SoundSourceMp3 (ancien et nouveau comportement).
    QFile f(location);
    if (!f.open(QIODevice::ReadOnly)) {
        return std::nullopt;
    }
    // en-tete ID3v2 (pochette parfois tres lourde) : on saute directement apres
    qint64 debutAudio = 0;
    {
        const QByteArray h = f.read(10);
        if (h.size() == 10 && h.startsWith("ID3")) {
            const auto v = [&h](int k) { return static_cast<unsigned char>(h[k]); };
            debutAudio = 10 + ((qint64(v(6) & 0x7F) << 21) | (qint64(v(7) & 0x7F) << 14) |
                                      (qint64(v(8) & 0x7F) << 7) | qint64(v(9) & 0x7F)) +
                    ((v(5) & 0x10) ? 10 : 0);
        }
    }
    f.seek(debutAudio);
    const QByteArray b = f.read(256 * 1024);
    const auto u = [&b](qsizetype i) { return static_cast<unsigned char>(b[i]); };
    qsizetype i = 0;
    for (; i + 4 < b.size(); ++i) {
        if (u(i) != 0xFF || (u(i + 1) & 0xE0) != 0xE0) {
            continue;
        }
        const int version = (u(i + 1) >> 3) & 3; // 3 = MPEG1, 2 = MPEG2, 0 = MPEG2.5
        const int couche = (u(i + 1) >> 1) & 3;  // 1 = Layer III
        const int debit = (u(i + 2) >> 4) & 0xF;
        const int frequence = (u(i + 2) >> 2) & 3;
        if (version == 1 || couche != 1 || debit == 0 || debit == 15 || frequence == 3) {
            continue;
        }
        const bool lsf = version != 3;
        const int mode = (u(i + 3) >> 6) & 3;
        const int imagesParTrame = lsf ? 576 : 1152;
        const qsizetype offset = lsf ? (mode == 3 ? 9 : 17) : (mode == 3 ? 17 : 32);
        if (i + 4 + offset + 4 > b.size()) {
            return std::nullopt;
        }
        const QByteArray tag = b.mid(i + 4 + offset, 4);
        if (tag == "Info" || tag == "Xing") {
            qsizetype pos = i + 4 + offset + 4;
            if (pos + 4 > b.size()) {
                return 0;
            }
            const quint32 drapeaux = (quint32(u(pos)) << 24) | (quint32(u(pos + 1)) << 16) |
                    (quint32(u(pos + 2)) << 8) | quint32(u(pos + 3));
            pos += 4;
            pos += (drapeaux & 0x1) ? 4 : 0;
            pos += (drapeaux & 0x2) ? 4 : 0;
            pos += (drapeaux & 0x4) ? 100 : 0;
            pos += (drapeaux & 0x8) ? 4 : 0;
            if (pos + 24 <= b.size()) {
                const QByteArray v = b.mid(pos, 4);
                if (v == "LAME" || v == "Lavf" || v == "Lavc" || v == "GOGO") {
                    const int retard = (int(u(pos + 21)) << 4) | (int(u(pos + 22)) >> 4);
                    // avant : silence de l'encodeur garde ; maintenant saute -> tout avance
                    return retard + 529;
                }
            }
            return 0;
        }
        if (b.mid(i + 36, 4) == "VBRI") {
            return 0;
        }
        // 1re trame = de la musique : avant elle etait jetee (tout etait lu trop tot)
        return -imagesParTrame;
    }
    return std::nullopt;
}

namespace {

bool grilleDeReference(const QString& subVersion) {
    // importee (Virtual DJ) ou Engine DJ : deja dans le temps des autres logiciels
    return subVersion.isEmpty() || subVersion.contains(QStringLiteral("enginedj"));
}

QByteArray decalerGrille(double sr,
        const QString& version,
        const QString& subVersion,
        const QByteArray& blob,
        int decalage,
        QString* pVersion = nullptr,
        QString* pSubVersion = nullptr) {
    if (blob.isEmpty()) {
        return blob;
    }
    const auto pBeats = mixxx::Beats::fromByteArray(
            mixxx::audio::SampleRate(static_cast<mixxx::audio::SampleRate::value_t>(sr)),
            version,
            subVersion,
            blob);
    if (!pBeats) {
        return blob;
    }
    const auto r = pBeats->tryTranslate(-decalage);
    if (!r || !*r) {
        return blob;
    }
    if (pVersion) {
        *pVersion = (*r)->getVersion();
    }
    if (pSubVersion) {
        *pSubVersion = (*r)->getSubVersion();
    }
    return (*r)->toByteArray();
}

void decalerTemps(std::vector<double>* pListe, double dt) {
    for (double& t : *pListe) {
        t = std::max(0.0, t - dt);
    }
}

} // namespace

void recalerMp3UneFois(UserSettingsPointer pConfig,
        QSqlDatabase db,
        const std::function<void(int, int)>& progres) {
    QString dossier = CmdlineArgs::Instance().getSettingsPath();
    if (!dossier.endsWith('/')) {
        dossier += '/';
    }
    const QString temoin = dossier + QStringLiteral("mondj-recalage-mp3-v2.txt");
    if (QFile::exists(temoin)) {
        return;
    }
    struct Piste {
        int id;
        QString location;
        double sr;
        QByteArray beats;
        QString version;
        QString subVersion;
        bool subVersionNulle; // NULL = grille modifiee dans DDJ-1000BOX (jamais une importation)
    };
    std::vector<Piste> pistes;
    {
        QSqlQuery q(db);
        q.prepare(QStringLiteral(
                "SELECT l.id, tl.location, l.samplerate, l.beats, l.beats_version, "
                "l.beats_sub_version FROM library l JOIN track_locations tl ON tl.id = l.location "
                "WHERE lower(tl.location) LIKE '%.mp3' AND (l.beats IS NOT NULL OR l.cuepoint > 0 "
                "OR EXISTS (SELECT 1 FROM cues c WHERE c.track_id = l.id) "
                "OR EXISTS (SELECT 1 FROM track_analysis a WHERE a.track_id = l.id))"));
        if (!q.exec()) {
            qWarning() << "MonDJ : recalage MP3 impossible" << q.lastError().text();
            return;
        }
        while (q.next()) {
            pistes.push_back({q.value(0).toInt(),
                    q.value(1).toString(),
                    q.value(2).toDouble(),
                    q.value(3).toByteArray(),
                    q.value(4).toString(),
                    q.value(5).toString(),
                    q.value(5).isNull()});
        }
    }
    qInfo() << "MonDJ : recalage des MP3 (une seule fois) :" << pistes.size() << "pistes";
    // pistes deja recalees si un demarrage precedent a ete interrompu (jamais deux fois)
    const QString enCours = dossier + QStringLiteral("mondj-recalage-mp3-v2.encours");
    QSet<int> dejaFaites;
    {
        QFile f(enCours);
        if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            while (!f.atEnd()) {
                bool ok = false;
                const int id = QString::fromLatin1(f.readLine()).trimmed().toInt(&ok);
                if (ok) {
                    dejaFaites.insert(id);
                }
            }
        }
    }
    QFile fichierEnCours(enCours);
    fichierEnCours.open(QIODevice::Append | QIODevice::Text);
    AnalysisDao analyses(pConfig);
    analyses.initialize(db);
    QMap<int, int> histogramme;
    int recalees = 0, grilles = 0, illisibles = 0;
    QStringList journal;
    for (size_t k = 0; k < pistes.size(); ++k) {
        const Piste& p = pistes[k];
        if (progres && k % 10 == 0) {
            progres(static_cast<int>(k), static_cast<int>(pistes.size()));
        }
        if (dejaFaites.contains(p.id)) {
            continue;
        }
        if (!QFileInfo::exists(p.location) || p.sr <= 0.0) {
            ++illisibles;
            continue;
        }
        const auto mesure = mesurerDecalageMp3(p.location);
        if (!mesure) {
            ++illisibles;
            journal << QStringLiteral("? %1").arg(p.location);
            continue;
        }
        const int L = *mesure;
        histogramme[L] += 1;
        if (L == 0) {
            continue;
        }
        const double dt = L / p.sr;
        SectionStore* pStore = SectionStore::instance();
        SectionData d = pStore->has(p.location) ? pStore->load(p.location) : SectionData();
        const bool grilleMain = d.valid && !d.gridOrig.isEmpty();
        const bool decalerLaGrille = !p.beats.isEmpty() && (p.subVersionNulle || !grilleDeReference(p.subVersion) || grilleMain);

        db.transaction();
        if (decalerLaGrille) {
            QString v = p.version, sv = p.subVersion;
            const QByteArray nouv = decalerGrille(p.sr, p.version, p.subVersion, p.beats, L, &v, &sv);
            QSqlQuery q(db);
            q.prepare(QStringLiteral(
                    "UPDATE library SET beats = ?, beats_version = ?, beats_sub_version = ? WHERE id = ?"));
            q.addBindValue(nouv);
            q.addBindValue(v);
            q.addBindValue(sv);
            q.addBindValue(p.id);
            q.exec();
            ++grilles;
        }
        {
            // positions en echantillons stereo (image x 2)
            QSqlQuery q(db);
            q.prepare(QStringLiteral(
                    "UPDATE library SET cuepoint = max(0, cuepoint - ?) WHERE id = ? AND cuepoint > 0"));
            q.addBindValue(2 * L);
            q.addBindValue(p.id);
            q.exec();
            QSqlQuery c(db);
            c.prepare(QStringLiteral(
                    "UPDATE cues SET position = max(0, position - ?) WHERE track_id = ? AND position >= 0"));
            c.addBindValue(2 * L);
            c.addBindValue(p.id);
            c.exec();
        }
        db.commit();
        // waveform refaite au prochain chargement, dans le nouveau temps
        analyses.deleteAnalysesForTrack(TrackId(QVariant(p.id)));
        if (d.valid) {
            decalerTemps(&d.beats, dt);
            decalerTemps(&d.downbeats, dt);
            decalerTemps(&d.anchors, dt);
            for (auto& s : d.sections) {
                s.startSec = std::max(0.0, s.startSec - dt);
                s.endSec = std::max(0.0, s.endSec - dt);
                decalerTemps(&s.phrases, dt);
            }
            if (!d.sections.empty()) {
                d.sections.front().startSec = 0.0;
            }
            if (decalerLaGrille && !d.gridBase.isEmpty()) {
                d.gridBase = decalerGrille(p.sr, d.gridBaseVersion, d.gridBaseSubVersion, d.gridBase, L);
            }
            if (!d.gridOrig.isEmpty() && !grilleDeReference(d.gridOrigSubVersion)) {
                d.gridOrig = decalerGrille(p.sr, d.gridOrigVersion, d.gridOrigSubVersion, d.gridOrig, L);
            }
            d.aligned = 0; // mesures recalees sur la grille au prochain chargement
            pStore->save(p.location, d);
            // l'analyse brute (ancien temps) : refaite au besoin
            QString h = QString::fromLatin1(QCryptographicHash::hash(
                    p.location.toUtf8(), QCryptographicHash::Sha1)
                                                    .toHex());
            QFile::remove(dossier + QStringLiteral("sections/") + h + QStringLiteral(".json.auto"));
        }
        fichierEnCours.write(QByteArray::number(p.id) + '\n');
        fichierEnCours.flush();
        ++recalees;
        journal << QStringLiteral("%1 %2%3").arg(L).arg(decalerLaGrille ? "G " : "  ").arg(p.location);
        QCoreApplication::processEvents();
    }
    if (progres) {
        progres(static_cast<int>(pistes.size()), static_cast<int>(pistes.size()));
    }
    fichierEnCours.close();
    QFile f(temoin);
    if (f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream out(&f);
        out << "Recalage des MP3 (lecture comme Virtual DJ / Engine) fait le "
            << QDateTime::currentDateTime().toString(Qt::ISODate) << "\n";
        out << "pistes : " << pistes.size() << " ; recalees : " << recalees
            << " ; grilles deplacees : " << grilles << " ; non mesurees : " << illisibles << "\n";
        out << "decalages mesures (images : nombre de pistes) :\n";
        for (auto it = histogramme.cbegin(); it != histogramme.cend(); ++it) {
            out << "  " << it.key() << " : " << it.value() << "\n";
        }
        out << "\n(decalage, G = grille deplacee, fichier)\n" << journal.join('\n') << "\n";
    }
    QFile::remove(enCours);
    qInfo() << "MonDJ : recalage des MP3 termine :" << recalees << "pistes," << grilles << "grilles";
}

} // namespace mondj
