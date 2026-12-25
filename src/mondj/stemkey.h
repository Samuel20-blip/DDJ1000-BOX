#pragma once

#include <QByteArray>
#include <QString>
#include <cstdint>

namespace mondj {

/// Numero d'une chanson pour les stems (FNV-1a 64 bits de son emplacement) ; jamais 0.
inline std::uint64_t stemKey(const QString& location) {
    std::uint64_t h = 14695981039346656037ULL;
    const QByteArray bytes = location.toUtf8();
    for (const char c : bytes) {
        h = (h ^ static_cast<unsigned char>(c)) * 1099511628211ULL;
    }
    return h ? h : 1;
}

} // namespace mondj
