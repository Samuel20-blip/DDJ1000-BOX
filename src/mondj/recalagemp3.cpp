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
#include <QUrl>
#include <QVariant>
#include <algorithm>
#include <cmath>
#include <vector>

#include "library/dao/analysisdao.h"
#include "mondj/sectionstore.h"
#include "sources/audiosource.h"
#ifdef __MAD__
#include "sources/soundsourcemp3.h"
#endif
#ifdef __FFMPEG__
#include "sources/soundsourceffmpeg.h"
#endif
#include "track/beats.h"
#include "track/trackid.h"
#include "util/cmdlineargs.h"
#include "util/samplebuffer.h"

namespace mondj {

namespace {

constexpr int kDecalageMax = 3000;   // images (~68 ms a 44,1 kHz)
constexpr int kFenetre = 4096;       // images comparees autour du son le plus fort
constexpr double kSecondesLues = 4.0;

// Lit le debut du fichier en mono. base = indice de la premiere image lue.
bool lireDebut(const mixxx::SoundSourcePointer& pSource,
        std::vector<float>* pMono,
        SINT* pBase,
        double* pSampleRate) {
    if (!pSource) {
        return false;
    }
    if (pSource->open(mixxx::AudioSource::OpenMode::Strict, mixxx::AudioSource::OpenParams()) !=
            mixxx::AudioSource::OpenResult::Succeeded) {
        return false;
    }
    const auto& info = pSource->getSignalInfo();
    const int canaux = info.getChannelCount();
    const double sr = info.getSampleRate();
    const auto tout = pSource->frameIndexRange();
    const SINT voulu = std::min<SINT>(tout.length(), static_cast<SINT>(sr * kSecondesLues));
    if (canaux < 1 || sr <= 0.0 || voulu < kFenetre * 2) {
        pSource->close();
        return false;
    }
    const auto plage = mixxx::IndexRange::forward(tout.start(), voulu);
    mixxx::SampleBuffer tampon(voulu * canaux);
    const auto lu = pSource->readSampleFrames(
            mixxx::WritableSampleFrames(plage, mixxx::SampleBuffer::WritableSlice(tampon)));
    const SINT n = lu.frameLength();
    pMono->assign(static_cast<size_t>(n), 0.0f);
    const CSAMPLE* p = lu.readableData();
    for (SINT i = 0; i < n; ++i) {
        float s = 0.0f;
        for (int c = 0; c < canaux; ++c) {
            s += p[i * canaux + c];
        }
        (*pMono)[static_cast<size_t>(i)] = s / static_cast<float>(canaux);
    }
    *pBase = lu.frameIndexRange().start();
    *pSampleRate = sr;
    pSource->close();
    return n >= kFenetre * 2;
}

} // namespace

std::optional<int> mesurerDecalageMp3(const QString& location) {
#if defined(__MAD__) && defined(__FFMPEG__)
    const QUrl url = QUrl::fromLocalFile(location);
    std::vector<float> mad, ff;
    SINT baseMad = 0, baseFf = 0;
    double srMad = 0.0, srFf = 0.0;
    mixxx::SoundSourceProviderMp3 provMad;
    mixxx::SoundSourceProviderFFmpeg provFf;
    if (!lireDebut(provMad.newSoundSource(url), &mad, &baseMad, &srMad) ||
            !lireDebut(provFf.newSoundSource(url), &ff, &baseFf, &srFf) || srMad != srFf) {
        return std::nullopt;
    }
    // le passage le plus fort (un kick en general) dans l'ancien lecteur
    SINT centre = kDecalageMax + kFenetre / 2;
    float maxi = 0.0f;
    for (SINT i = kDecalageMax + kFenetre / 2;
            i < static_cast<SINT>(mad.size()) - kDecalageMax - kFenetre / 2;
            ++i) {
        const float a = std::fabs(mad[static_cast<size_t>(i)]);
        if (a > maxi) {
            maxi = a;
            centre = i;
        }
    }
    if (maxi < 0.01f) {
        return std::nullopt; // silence
    }
    const SINT debut = centre - kFenetre / 2; // indice dans mad
    double energieA = 0.0;
    for (SINT i = 0; i < kFenetre; ++i) {
        const double a = mad[static_cast<size_t>(debut + i)];
        energieA += a * a;
    }
    double meilleur = -1.0;
    int meilleurDecalage = 0;
    for (int d = -kDecalageMax; d <= kDecalageMax; ++d) {
        // image absolue (baseMad + debut + i) chez MAD = image absolue - d chez FFmpeg
        const SINT j0 = baseMad + debut - d - baseFf;
        if (j0 < 0 || j0 + kFenetre > static_cast<SINT>(ff.size())) {
            continue;
        }
        double s = 0.0, energieB = 0.0;
        for (SINT i = 0; i < kFenetre; ++i) {
            const double a = mad[static_cast<size_t>(debut + i)];
            const double b = ff[static_cast<size_t>(j0 + i)];
            s += a * b;
            energieB += b * b;
        }
        const double r = s / std::sqrt(std::max(1e-12, energieA * energieB));
        if (r > meilleur) {
            meilleur = r;
            meilleurDecalage = d;
        }
    }
    if (meilleur < 0.8) {
        return std::nullopt;
    }
    return meilleurDecalage;
#else
    Q_UNUSED(location);
    return std::nullopt;
#endif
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
#if defined(__MAD__) && defined(__FFMPEG__)
    QString dossier = CmdlineArgs::Instance().getSettingsPath();
    if (!dossier.endsWith('/')) {
        dossier += '/';
    }
    const QString temoin = dossier + QStringLiteral("mondj-recalage-mp3.txt");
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
                    q.value(5).toString()});
        }
    }
    qInfo() << "MonDJ : recalage des MP3 (une seule fois) :" << pistes.size() << "pistes";
    // pistes deja recalees si un demarrage precedent a ete interrompu (jamais deux fois)
    const QString enCours = dossier + QStringLiteral("mondj-recalage-mp3.encours");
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
        const bool decalerLaGrille = !p.beats.isEmpty() && (!grilleDeReference(p.subVersion) || grilleMain);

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
        out << "Recalage des MP3 (lecteur MAD -> FFmpeg) fait le "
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
#else
    Q_UNUSED(pConfig);
    Q_UNUSED(db);
    Q_UNUSED(progres);
#endif
}

} // namespace mondj
