#pragma once

#include <QString>
#include <QStringList>
#include <cstdint>
#include <memory>

#include "mondj/stemmixer.h"

namespace mondj {

/// Reserve de stems sur le disque : un FLAC de 6 canaux (drums, bass, vocals) par chanson.
/// Les chansons elles-memes ne sont jamais modifiees. Peut servir depuis n'importe quel fil.
class StemCache {
  public:
    /// Nom du fichier : change si la chanson change de place ou de duree (pas quand on corrige ses tags).
    static QString fileFor(const QString& folder, const QString& songLocation, double durationSec, int sampleRate);

    /// nullptr si le fichier n'existe pas ou est abime (il est alors efface).
    static std::shared_ptr<StemData> load(const QString& path, std::uint64_t key);
    /// Ecrit a cote puis renomme : jamais de fichier a moitie ecrit.
    static bool save(const QString& path, const StemData& data, int sampleRate);

    /// Note que la chanson vient de servir (les plus anciennes partent les premieres).
    static void touch(const QString& path);
    /// Place utilisee, en octets.
    static qint64 used(const QString& folder);
    static int count(const QString& folder);
    static void move(const QString& from, const QString& to);
    /// Efface les plus anciennes jusqu'a passer sous la limite. keep : jamais effaces.
    static int prune(const QString& folder, qint64 maxBytes, const QStringList& keep = {});
};

} // namespace mondj
