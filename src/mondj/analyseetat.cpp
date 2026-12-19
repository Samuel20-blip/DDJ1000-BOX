#include "mondj/analyseetat.h"

#include <QMetaObject>

#include "moc_analyseetat.cpp"

namespace mondj {

namespace {
// une chanson sans nouvelle depuis 30 s n'est plus consideree « en cours » (analyse annulee)
constexpr qint64 kOubliMs = 30000;
// au plus ~10 rafraichissements de la bibliotheque par seconde
constexpr qint64 kSignalMs = 100;
} // namespace

AnalyseEtat* AnalyseEtat::instance() {
    static AnalyseEtat* s_pInstance = new AnalyseEtat();
    return s_pInstance;
}

AnalyseEtat::AnalyseEtat() {
    m_horloge.start();
}

void AnalyseEtat::progres(TrackId trackId, double progres) {
    if (!trackId.isValid()) {
        return;
    }
    bool signaler = false;
    {
        QMutexLocker lock(&m_mutex);
        const qint64 now = m_horloge.elapsed();
        if (progres < 0.0 || progres >= 1.0) {
            m_etats.remove(trackId);
            signaler = true; // fin : toujours rafraichir
        } else {
            m_etats.insert(trackId, Etat{progres, now});
        }
        if (now - m_dernierSignal >= kSignalMs) {
            signaler = true;
        }
        if (signaler) {
            m_dernierSignal = now;
        }
    }
    if (signaler) {
        // le signal part toujours du fil principal (l'analyse tourne dans ses propres fils)
        QMetaObject::invokeMethod(this, [this]() { emit changed(); }, Qt::QueuedConnection);
    }
}

double AnalyseEtat::enCours(TrackId trackId) const {
    QMutexLocker lock(&m_mutex);
    const auto it = m_etats.constFind(trackId);
    if (it == m_etats.constEnd() || m_horloge.elapsed() - it->maj > kOubliMs) {
        return -1.0;
    }
    return it->progres;
}

} // namespace mondj
