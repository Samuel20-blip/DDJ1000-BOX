#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QMutex>
#include <QObject>

#include "track/trackid.h"

namespace mondj {

/// Chansons en cours d'analyse (batch ou chargement sur un deck) et leur avancement,
/// pour les afficher dans la bibliotheque (ligne grisee + fine barre, colonne Analyse).
class AnalyseEtat : public QObject {
    Q_OBJECT
  public:
    static AnalyseEtat* instance();

    /// progres de 0 a 1 ; >= 1 ou < 0 = termine (ou echec)
    void progres(TrackId trackId, double progres);
    /// avancement (0..1) si la chanson est en cours d'analyse, sinon -1
    double enCours(TrackId trackId) const;

  signals:
    void changed();

  private:
    AnalyseEtat();
    mutable QMutex m_mutex;
    struct Etat {
        double progres;
        qint64 maj;
    };
    QHash<TrackId, Etat> m_etats;
    QElapsedTimer m_horloge;
    qint64 m_dernierSignal = -1000;
};

} // namespace mondj
