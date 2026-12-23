#include "mondj/sectionstore.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMutexLocker>
#include <QSaveFile>
#include <algorithm>

#include "moc_sectionstore.cpp"
#include "util/cmdlineargs.h"

namespace mondj {

int SectionData::sectionAt(double sec) const {
    for (size_t i = 0; i < sections.size(); ++i) {
        if (sec >= sections[i].startSec && sec < sections[i].endSec) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

int SectionData::barAt(double sec) const {
    const auto it = std::upper_bound(downbeats.begin(), downbeats.end(), sec);
    return static_cast<int>(it - downbeats.begin()) - 1;
}

QString SectionData::colorFor(const std::string& label) {
    // couleurs inspirees de la charte des sections (Structure / Song Form / Energy)
    if (label == "Intro" || label == "Outro") {
        return QStringLiteral("#3b82f6");
    }
    if (label == "Groove") {
        return QStringLiteral("#22c3b5");
    }
    if (label == "Buildup" || label == "Pre-Chorus") {
        return QStringLiteral("#e8a317");
    }
    if (label == "Drop") {
        return QStringLiteral("#8b6cf6");
    }
    if (label == "Verse") {
        return QStringLiteral("#2fa866");
    }
    if (label == "Chorus") {
        return QStringLiteral("#e0457b");
    }
    if (label == "Post-Chorus") {
        return QStringLiteral("#c04fd0");
    }
    if (label == "Bridge") {
        return QStringLiteral("#a98ee8");
    }
    if (label == "Instrumental") {
        return QStringLiteral("#2bb3c8");
    }
    if (label == "Breakdown") {
        return QStringLiteral("#8c9a6a");
    }
    if (label == "Trim") {
        return QStringLiteral("#55585f");
    }
    return QStringLiteral("#8a8f98"); // Break
}

std::string SectionData::familyOf(const std::string& label) {
    // les noms « Song Form » comptent comme leur equivalent pour les pads intelligents
    if (label == "Chorus" || label == "Post-Chorus") {
        return "Drop";
    }
    if (label == "Pre-Chorus") {
        return "Buildup";
    }
    if (label == "Breakdown" || label == "Bridge") {
        return "Break";
    }
    if (label == "Verse" || label == "Instrumental") {
        return "Groove";
    }
    if (label == "Trim") {
        return "Intro";
    }
    return label;
}

std::vector<int> SectionData::smartPads() const {
    // toujours les memes pads d'une chanson a l'autre :
    // 1 intro, 2 1er buildup, 3 1re drop, 4 break, 5 2e buildup, 6 2e drop, 7 derniere drop, 8 outro
    std::vector<int> pads(8, -1);
    const int n = static_cast<int>(sections.size());
    if (n == 0) {
        return pads;
    }
    auto find = [&](const char* label, int from) {
        for (int i = std::max(0, from); i < n; ++i) {
            if (familyOf(sections[static_cast<size_t>(i)].label) == label) {
                return i;
            }
        }
        return -1;
    };
    pads[0] = 0;
    pads[1] = find("Buildup", 0);
    pads[2] = find("Drop", 0);
    pads[3] = find("Break", pads[2] >= 0 ? pads[2] : 0);
    if (pads[3] < 0) {
        pads[3] = find("Break", 0);
    }
    const int after = pads[3] >= 0 ? pads[3] : (pads[2] >= 0 ? pads[2] + 1 : 0);
    pads[4] = find("Buildup", after);
    pads[5] = find("Drop", std::max(after, pads[2] + 1));
    int last = -1;
    for (int i = n - 1; i >= 0; --i) {
        if (familyOf(sections[static_cast<size_t>(i)].label) == "Drop") {
            last = i;
            break;
        }
    }
    pads[6] = (last >= 0 && last != pads[5] && last != pads[2]) ? last : find("Groove", 0);
    pads[7] = sections.back().label == "Outro" ? n - 1 : -1;
    return pads;
}

SectionStore* SectionStore::instance() {
    static SectionStore* s_pInstance = new SectionStore();
    return s_pInstance;
}

QString SectionStore::fileFor(const QString& location) const {
    const QByteArray h = QCryptographicHash::hash(location.toUtf8(), QCryptographicHash::Sha1).toHex();
    QString dir = CmdlineArgs::Instance().getSettingsPath();
    if (!dir.endsWith('/')) {
        dir += '/';
    }
    dir += QStringLiteral("sections/");
    QDir().mkpath(dir);
    return dir + QString::fromLatin1(h) + QStringLiteral(".json");
}

bool SectionStore::has(const QString& location) {
    if (location.isEmpty()) {
        return false;
    }
    {
        QMutexLocker lock(&m_mutex);
        if (m_cache.contains(location)) {
            const SectionData& c = m_cache[location];
            return c.valid && (c.edited || c.version >= kSectionAnalysisVersion);
        }
    }
    // une analyse d'une ancienne version est refaite (sauf si l'utilisateur l'a corrigee)
    const SectionData d = load(location);
    return d.valid && (d.edited || d.version >= kSectionAnalysisVersion);
}

SectionData SectionStore::load(const QString& location) {
    if (location.isEmpty()) {
        return {};
    }
    {
        QMutexLocker lock(&m_mutex);
        const auto it = m_cache.constFind(location);
        if (it != m_cache.constEnd()) {
            return it.value();
        }
    }
    QFile f(fileFor(location));
    SectionData d;
    if (f.open(QIODevice::ReadOnly)) {
        d = parse(f.readAll());
    }
    QMutexLocker lock(&m_mutex);
    m_cache.insert(location, d);
    return d;
}

void SectionStore::save(const QString& location, const SectionData& data) {
    if (location.isEmpty()) {
        return;
    }
    // MonDJ : on ne perd jamais des sections corrigees a la main. Si le fichier actuel contient
    // des corrections et qu'on ecrit par-dessus autre chose (reanalyse, retour a l'analyse...),
    // on en garde une copie « .manuel », que l'editeur peut restaurer.
    if (!data.edited) {
        QFile actuel(fileFor(location));
        if (actuel.open(QIODevice::ReadOnly)) {
            const QByteArray contenu = actuel.readAll();
            actuel.close();
            if (parse(contenu).edited) {
                pushHistory(location, contenu);
            }
        }
    }
    QSaveFile f(fileFor(location));
    if (f.open(QIODevice::WriteOnly)) {
        f.write(serialize(data));
        f.commit();
    }
    {
        QMutexLocker lock(&m_mutex);
        SectionData saved = data;
        saved.version = kSectionAnalysisVersion; // c'est la version ecrite dans le fichier
        m_cache.insert(location, saved);
    }
    // les widgets vivent dans le fil de l'interface : signal mis en file d'attente
    QMetaObject::invokeMethod(
            this, [this, location]() { emit changed(location); }, Qt::QueuedConnection);
}

void SectionStore::saveAnalysis(const QString& location, const SectionAnalysis& a) {
    SectionData d;
    d.valid = !a.sections.empty();
    d.durationSec = a.durationSec;
    d.beats = a.beats;
    d.downbeats = a.downbeats;
    d.sections = a.sections;
    // copie de l'analyse automatique, pour « Reinitialiser » apres des corrections
    QSaveFile f(fileFor(location) + QStringLiteral(".auto"));
    if (f.open(QIODevice::WriteOnly)) {
        f.write(serialize(d));
        f.commit();
    }
    save(location, d);
}

void SectionStore::reset(const QString& location) {
    garderVersion(location);
    QFile f(fileFor(location) + QStringLiteral(".auto"));
    if (f.open(QIODevice::ReadOnly)) {
        SectionData d = parse(f.readAll());
        d.edited = false;
        d.order.clear();
        save(location, d);
        return;
    }
    QFile::remove(fileFor(location));
    {
        QMutexLocker lock(&m_mutex);
        m_cache.remove(location);
    }
    emit changed(location);
}

// DDJ-1000BOX (22 dec.) : avant de tout refaire (Re-analyze, Reset to analysis), garder une copie
// datee des sections corrigees OU seulement restructurees (flip), pour « Restore my sections ».
void SectionStore::garderVersion(const QString& location) {
    if (location.isEmpty()) {
        return;
    }
    QFile actuel(fileFor(location));
    if (!actuel.open(QIODevice::ReadOnly)) {
        return;
    }
    const QByteArray contenu = actuel.readAll();
    actuel.close();
    const SectionData d = parse(contenu);
    if (d.edited || !d.order.empty()) {
        pushHistory(location, contenu);
    }
}

void SectionStore::forget(const QString& location) {
    if (location.isEmpty()) {
        return;
    }
    garderVersion(location);
    QFile::remove(fileFor(location));
    QFile::remove(fileFor(location) + QStringLiteral(".auto"));
    {
        QMutexLocker lock(&m_mutex);
        m_cache.remove(location);
    }
    emit changed(location);
}

// MonDJ : historique des 3 dernieres versions corrigees a la main (.h1 = la plus recente).
// L'ancienne copie unique « .manuel » compte comme la plus ancienne.
QStringList SectionStore::historyFiles(const QString& location) const {
    QStringList out;
    if (location.isEmpty()) {
        return out;
    }
    for (int i = 1; i <= kHistory; ++i) {
        const QString f = fileFor(location) + QStringLiteral(".h%1").arg(i);
        if (QFile::exists(f)) {
            out << f;
        }
    }
    const QString ancien = fileFor(location) + QStringLiteral(".manuel");
    if (out.size() < kHistory && QFile::exists(ancien)) {
        out << ancien;
    }
    return out;
}

void SectionStore::pushHistory(const QString& location, const QByteArray& contenu) {
    const QString base = fileFor(location);
    // meme contenu que la plus recente : rien a faire
    {
        QFile h1(base + QStringLiteral(".h1"));
        if (h1.open(QIODevice::ReadOnly) && h1.readAll() == contenu) {
            return;
        }
    }
    QFile::remove(base + QStringLiteral(".h%1").arg(kHistory));
    for (int i = kHistory - 1; i >= 1; --i) {
        QFile::rename(base + QStringLiteral(".h%1").arg(i), base + QStringLiteral(".h%1").arg(i + 1));
    }
    QSaveFile copie(base + QStringLiteral(".h1"));
    if (copie.open(QIODevice::WriteOnly)) {
        copie.write(contenu);
        copie.commit();
    }
}

QList<QDateTime> SectionStore::history(const QString& location) const {
    QList<QDateTime> out;
    const QStringList files = historyFiles(location);
    for (const QString& f : files) {
        out << QFileInfo(f).lastModified();
    }
    return out;
}

bool SectionStore::hasManualBackup(const QString& location) const {
    return !historyFiles(location).isEmpty();
}

bool SectionStore::restoreManualBackup(const QString& location) {
    return restoreVersion(location, 0);
}

bool SectionStore::restoreVersion(const QString& location, int index) {
    const QStringList files = historyFiles(location);
    if (index < 0 || index >= files.size()) {
        return false;
    }
    QFile f(files.at(index));
    if (location.isEmpty() || !f.open(QIODevice::ReadOnly)) {
        return false;
    }
    SectionData d = parse(f.readAll());
    f.close();
    if (!d.valid) {
        return false;
    }
    d.edited = true;
    save(location, d);
    return true;
}

SectionData SectionStore::loadAnalysis(const QString& location) {
    if (location.isEmpty()) {
        return {};
    }
    QFile f(fileFor(location) + QStringLiteral(".auto"));
    if (f.open(QIODevice::ReadOnly)) {
        return parse(f.readAll());
    }
    return load(location);
}

SectionData SectionStore::parse(const QByteArray& json) const {
    SectionData d;
    const QJsonObject o = QJsonDocument::fromJson(json).object();
    if (o.isEmpty() || o.value(QStringLiteral("version")).toInt() < 1) {
        return d;
    }
    d.edited = o.value(QStringLiteral("edited")).toBool();
    {
        const QJsonValue a = o.value(QStringLiteral("aligneGrille"));
        d.aligned = a.isBool() ? (a.toBool() ? 1 : 0) : a.toInt(0);
    }
    d.version = o.value(QStringLiteral("version")).toInt();
    d.durationSec = o.value(QStringLiteral("duree")).toDouble();
    for (const auto& v : o.value(QStringLiteral("beats")).toArray()) {
        d.beats.push_back(v.toDouble());
    }
    for (const auto& v : o.value(QStringLiteral("downbeats")).toArray()) {
        d.downbeats.push_back(v.toDouble());
    }
    for (const auto& v : o.value(QStringLiteral("order")).toArray()) {
        d.order.push_back(v.toInt());
    }
    for (const auto& v : o.value(QStringLiteral("ancres")).toArray()) {
        d.anchors.push_back(v.toDouble());
    }
    for (const auto& v : o.value(QStringLiteral("ancresTemps")).toArray()) {
        d.anchorBeats.push_back(v.toInt());
    }
    for (const auto& v : o.value(QStringLiteral("loopsActives")).toArray()) {
        d.activeLoops.push_back(v.toInt());
    }
    {
        const QJsonObject g = o.value(QStringLiteral("grilleBase")).toObject();
        d.gridBaseVersion = g.value(QStringLiteral("version")).toString();
        d.gridBaseSubVersion = g.value(QStringLiteral("sousVersion")).toString();
        d.gridBase = QByteArray::fromBase64(g.value(QStringLiteral("donnees")).toString().toLatin1());
    }
    {
        const QJsonObject g = o.value(QStringLiteral("grilleOrigine")).toObject();
        d.gridOrigVersion = g.value(QStringLiteral("version")).toString();
        d.gridOrigSubVersion = g.value(QStringLiteral("sousVersion")).toString();
        d.gridOrig = QByteArray::fromBase64(g.value(QStringLiteral("donnees")).toString().toLatin1());
    }
    for (const auto& v : o.value(QStringLiteral("sections")).toArray()) {
        const QJsonObject s = v.toObject();
        Section x;
        x.startSec = s.value(QStringLiteral("debut")).toDouble();
        x.endSec = s.value(QStringLiteral("fin")).toDouble();
        x.bars = s.value(QStringLiteral("mesures")).toInt();
        x.label = s.value(QStringLiteral("label")).toString().toStdString();
        x.separate = s.value(QStringLiteral("separee")).toBool(false);
        // MonDJ : les phrases ne sont plus utilisees (seulement les sections)
        d.sections.push_back(x);
    }
    d.valid = !d.sections.empty();
    return d;
}

QByteArray SectionStore::serialize(const SectionData& d) const {
    QJsonObject o;
    o.insert(QStringLiteral("version"), kSectionAnalysisVersion);
    o.insert(QStringLiteral("edited"), d.edited);
    if (d.aligned > 0) {
        o.insert(QStringLiteral("aligneGrille"), d.aligned);
    }
    o.insert(QStringLiteral("duree"), d.durationSec);
    QJsonArray beats, downs, order, secs;
    for (double b : d.beats) {
        beats.append(b);
    }
    for (double b : d.downbeats) {
        downs.append(b);
    }
    for (int i : d.order) {
        order.append(i);
    }
    for (const auto& s : d.sections) {
        QJsonObject x;
        x.insert(QStringLiteral("debut"), s.startSec);
        x.insert(QStringLiteral("fin"), s.endSec);
        x.insert(QStringLiteral("mesures"), s.bars);
        x.insert(QStringLiteral("label"), QString::fromStdString(s.label));
        if (s.separate) {
            x.insert(QStringLiteral("separee"), true);
        }
        QJsonArray ph;
        for (double p : s.phrases) {
            ph.append(p);
        }
        x.insert(QStringLiteral("phrases"), ph);
        secs.append(x);
    }
    o.insert(QStringLiteral("beats"), beats);
    o.insert(QStringLiteral("downbeats"), downs);
    o.insert(QStringLiteral("order"), order);
    o.insert(QStringLiteral("sections"), secs);
    if (!d.anchors.empty()) {
        QJsonArray an;
        for (double a : d.anchors) {
            an.append(a);
        }
        o.insert(QStringLiteral("ancres"), an);
        QJsonArray ab;
        for (int k : d.anchorBeats) {
            ab.append(k);
        }
        o.insert(QStringLiteral("ancresTemps"), ab);
    }
    if (!d.activeLoops.empty()) {
        QJsonArray al;
        for (int i : d.activeLoops) {
            al.append(i);
        }
        o.insert(QStringLiteral("loopsActives"), al);
    }
    if (!d.gridBase.isEmpty()) {
        QJsonObject g;
        g.insert(QStringLiteral("version"), d.gridBaseVersion);
        g.insert(QStringLiteral("sousVersion"), d.gridBaseSubVersion);
        g.insert(QStringLiteral("donnees"), QString::fromLatin1(d.gridBase.toBase64()));
        o.insert(QStringLiteral("grilleBase"), g);
    }
    if (!d.gridOrig.isEmpty()) {
        QJsonObject g;
        g.insert(QStringLiteral("version"), d.gridOrigVersion);
        g.insert(QStringLiteral("sousVersion"), d.gridOrigSubVersion);
        g.insert(QStringLiteral("donnees"), QString::fromLatin1(d.gridOrig.toBase64()));
        o.insert(QStringLiteral("grilleOrigine"), g);
    }
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

} // namespace mondj
