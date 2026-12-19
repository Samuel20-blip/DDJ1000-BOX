#include "library/tabledelegates/mondjanalysedelegate.h"

#include <algorithm>

#include <QPainter>
#include <QPalette>
#include <QPointer>

#include "library/trackmodel.h"
#include "moc_mondjanalysedelegate.cpp"
#include "mondj/analyseetat.h"
#include "mondj/sectionstore.h"

namespace {

const TrackModel* trackModel(const QModelIndex& index) {
    return dynamic_cast<const TrackModel*>(index.model());
}

double progresDe(const QModelIndex& index) {
    const TrackModel* pModel = trackModel(index);
    if (!pModel) {
        return -1.0;
    }
    return mondj::AnalyseEtat::instance()->enCours(pModel->getTrackId(index));
}

void rafraichirSurChangement(QTableView* pTableView, QObject* pDelegate) {
    QPointer<QTableView> pView(pTableView);
    QObject::connect(mondj::AnalyseEtat::instance(),
            &mondj::AnalyseEtat::changed,
            pDelegate,
            [pView]() {
                if (pView && pView->viewport()) {
                    pView->viewport()->update();
                }
            });
}

} // namespace

MondjAnalyseDelegate::MondjAnalyseDelegate(QTableView* pTableView)
        : DefaultDelegate(pTableView) {
    rafraichirSurChangement(pTableView, this);
}

void MondjAnalyseDelegate::paint(QPainter* painter,
        const QStyleOptionViewItem& option,
        const QModelIndex& index) const {
    paintItemBackground(painter, option, index);
    const TrackModel* pModel = trackModel(index);
    if (!pModel) {
        return;
    }
    const double progres = mondj::AnalyseEtat::instance()->enCours(pModel->getTrackId(index));
    bool analysee = false;
    if (progres < 0.0) {
        const int bpmCol = pModel->fieldIndex(QStringLiteral("bpm"));
        const double bpm = bpmCol >= 0 ? index.sibling(index.row(), bpmCol).data(Qt::EditRole).toDouble() : 0.0;
        analysee = bpm > 0.0 && mondj::SectionStore::instance()->has(pModel->getTrackLocation(index));
    }
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    const qreal r = 3.5;
    const QPointF c = QRectF(option.rect).center();
    const QRectF cercle(c.x() - r, c.y() - r, 2 * r, 2 * r);
    const QColor accent("#22c3b5");
    if (progres >= 0.0) {
        // anneau gris + arc qui se remplit
        painter->setPen(QPen(QColor("#4a4c55"), 1.4));
        painter->setBrush(Qt::NoBrush);
        painter->drawEllipse(cercle);
        painter->setPen(QPen(accent, 1.6, Qt::SolidLine, Qt::FlatCap));
        painter->drawArc(cercle, 90 * 16, -static_cast<int>(std::max(0.05, progres) * 360.0 * 16));
    } else if (analysee) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(accent);
        painter->drawEllipse(cercle);
    } else {
        painter->setPen(QPen(QColor("#5b5e68"), 1.2));
        painter->setBrush(Qt::NoBrush);
        painter->drawEllipse(cercle);
    }
    painter->restore();
}

MondjTitreDelegate::MondjTitreDelegate(QTableView* pTableView)
        : DefaultDelegate(pTableView) {
    rafraichirSurChangement(pTableView, this);
}

void MondjTitreDelegate::paint(QPainter* painter,
        const QStyleOptionViewItem& option,
        const QModelIndex& index) const {
    const double progres = progresDe(index);
    if (progres < 0.0) {
        DefaultDelegate::paint(painter, option, index);
        return;
    }
    // en cours d'analyse : texte grise + fine barre d'avancement en bas de la case
    QStyleOptionViewItem opt = option;
    const QColor gris("#6b6e78");
    opt.palette.setColor(QPalette::Text, gris);
    opt.palette.setColor(QPalette::HighlightedText, gris);
    painter->save();
    painter->setOpacity(0.75);
    DefaultDelegate::paint(painter, opt, index);
    painter->restore();
    const QRect r = option.rect;
    const QRect fond(r.left() + 2, r.bottom() - 2, r.width() - 4, 2);
    painter->fillRect(fond, QColor("#2a2b30"));
    painter->fillRect(QRect(fond.left(), fond.top(), static_cast<int>(fond.width() * progres), 2),
            QColor("#22c3b5"));
}
