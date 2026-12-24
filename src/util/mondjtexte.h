#pragma once

#include <QCoreApplication>
#include <QString>

namespace mondj {

/// DDJ-1000BOX : textes propres au logiciel. Ecrits en anglais dans le code ; le francais est dans
/// res/translations/mixxx_fr.ts, contexte « MonDJ » (liste : mondj/outils-skin/textes.py).
inline QString texte(const char* english) {
    return QCoreApplication::translate("MonDJ", english);
}

/// Mots de la skin : seuls ceux de la liste sont traduits, les autres restent tels quels.
inline QString texteSkin(const QString& english) {
    if (english.isEmpty()) {
        return english;
    }
    return QCoreApplication::translate("MonDJSkin", english.toUtf8().constData());
}

} // namespace mondj
