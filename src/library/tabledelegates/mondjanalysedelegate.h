#pragma once

#include "library/tabledelegates/defaultdelegate.h"

/// Colonne « Analyse » : un petit point par chanson.
/// Plein = analysee (BPM + sections), anneau vide = pas encore, anneau qui se remplit = en cours.
class MondjAnalyseDelegate : public DefaultDelegate {
    Q_OBJECT
  public:
    explicit MondjAnalyseDelegate(QTableView* pTableView);

    void paint(QPainter* painter,
            const QStyleOptionViewItem& option,
            const QModelIndex& index) const override;
    QWidget* createEditor(QWidget*, const QStyleOptionViewItem&, const QModelIndex&) const override {
        return nullptr;
    }
};

/// Colonne Titre : la chanson en cours d'analyse est grisee, avec une fine barre d'avancement.
class MondjTitreDelegate : public DefaultDelegate {
    Q_OBJECT
  public:
    explicit MondjTitreDelegate(QTableView* pTableView);

    void paint(QPainter* painter,
            const QStyleOptionViewItem& option,
            const QModelIndex& index) const override;
};
