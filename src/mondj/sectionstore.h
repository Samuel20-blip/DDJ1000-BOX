#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QStringList>
#include <QHash>
#include <QMutex>
#include <QObject>
#include <QString>
#include <vector>

#include "mondj/sectionanalysis.h"

namespace mondj {

// Sections d'une piste telles qu'utilisees par le logiciel (analyse + corrections).
struct SectionData {
    bool valid = false;
    bool edited = false;
    // version du recalage sur la grille de Mixxx deja applique (0 = jamais ;
    // 2-3 = « 1 » choisi sur toute la chanson, fausses mesures irregulieres retirees)
    int aligned = 0;
    int version = 0; // version de l'analyse qui a produit ces sections
    double durationSec = 0.0;
    std::vector<double> beats;
    std::vector<double> downbeats;
    std::vector<Section> sections;
    std::vector<int> order; // ordre de lecture (flip) ; vide = ordre naturel
    // editeur : downbeats poses a la main (s). Chacun est un « 1 » ; entre deux, la grille
    // compte un nombre entier de temps (tempo ajuste par bout)
    std::vector<double> anchors;
    std::vector<int> anchorBeats; // numero du temps de la grille de base epingle par chaque downbeat
    // grille de base (sans les downbeats poses a la main), d'ou la grille est recalculee
    QString gridBaseVersion;
    QString gridBaseSubVersion;
    QByteArray gridBase;
    // hot cues de type loop qui s'enclenchent seules quand la lecture y arrive (Active Loop)
    std::vector<int> activeLoops;
    // grille de Mixxx d'avant la premiere correction (pour « Reset to analysis »)
    QString gridOrigVersion;
    QString gridOrigSubVersion;
    QByteArray gridOrig;

    int sectionAt(double sec) const;
    // couleur de chaque type de section
    static QString colorFor(const std::string& label);
    static std::string familyOf(const std::string& label);
    // 8 pads « intelligents » : index de section par pad (-1 = vide)
    std::vector<int> smartPads() const;
    // index de la mesure (downbeat) au temps donne
    int barAt(double sec) const;
};

// Stockage des sections : un petit fichier JSON par piste dans le dossier des reglages
// (sections/<empreinte>.json). Corrections de l'utilisateur gardees (edited = true).
class SectionStore : public QObject {
    Q_OBJECT
  public:
    static SectionStore* instance();

    bool has(const QString& location);
    SectionData load(const QString& location);
    void save(const QString& location, const SectionData& data);
    void saveAnalysis(const QString& location, const SectionAnalysis& analysis);
    // efface les corrections : l'analyse sera refaite au prochain chargement
    void reset(const QString& location);
    // oublie tout (analyse et corrections) : la structure sera analysee de nouveau
    void forget(const QString& location);
    // resultat brut de l'analyse automatique (temps detectes), sans les corrections
    SectionData loadAnalysis(const QString& location);
    // MonDJ : copie des sections corrigees a la main, gardee avant qu'on ecrive par-dessus
    bool hasManualBackup(const QString& location) const;
    bool restoreManualBackup(const QString& location);
    // les 3 dernieres versions corrigees (date de chaque copie, la plus recente d'abord)
    QList<QDateTime> history(const QString& location) const;
    bool restoreVersion(const QString& location, int index);

  signals:
    void changed(const QString& location);

  private:
    SectionStore() = default;
    QString fileFor(const QString& location) const;
    QStringList historyFiles(const QString& location) const;
    void pushHistory(const QString& location, const QByteArray& contenu);
    void garderVersion(const QString& location);
    static constexpr int kHistory = 3;
    SectionData parse(const QByteArray& json) const;
    QByteArray serialize(const SectionData& data) const;

    QMutex m_mutex;
    QHash<QString, SectionData> m_cache;
};

} // namespace mondj
