#include "widget/wmondjsections.h"

#include "widget/wmondjeditor.h"

#include <QCheckBox>
#include <QLabel>
#include <QSlider>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidgetAction>
#include <QFontMetricsF>
#include <QIcon>
#include <QLinearGradient>
#include <QMenu>
#include <QtMath>
#include <QPixmap>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <cmath>

#include "control/controlobject.h"
#include "control/controlproxy.h"
#include "mixer/playerinfo.h"
#include "track/track.h"
#include "waveform/waveformwidgetfactory.h"
#include "mondj/sectioncontrol.h"
#include "util/mondjtexte.h"
#include "moc_wmondjsections.cpp"

namespace {

const char* const kLabels[] = {"Intro", "Groove", "Buildup", "Drop", "Break", "Outro"};

QColor colorFor(const std::string& label) {
    return QColor(mondj::SectionData::colorFor(label));
}

const char* const kMenuStyle =
        "QMenu{background:#1d1e23;color:#e9eaee;border:1px solid #3a3b42;padding:4px;}"
        "QMenu::item{padding:5px 22px 5px 14px;border-radius:4px;}"
        "QMenu::item:selected{background:#2f6bff;}"
        "QMenu::item:disabled{color:#5b5e68;}"
        "QMenu::separator{height:1px;background:#33353c;margin:4px 8px;}"
        "QMenu::section{color:#8b8e97;font-weight:600;padding:4px 14px;}";

void pulse(const QString& group, const char* key) {
    ControlObject::set(ConfigKey(group, QString::fromLatin1(key)), 1.0);
    ControlObject::set(ConfigKey(group, QString::fromLatin1(key)), 0.0);
}

} // namespace

// ------------------------------------------------------------------ menu d'edition
void mondjShowEditMenu(QWidget* pOwner, const QString& group, const QPoint& globalPos, double atSec) {
    mondj::SectionControl* c = mondj::SectionControl::forGroup(group);
    QMenu menu(pOwner);
    menu.setStyleSheet(QString::fromLatin1(kMenuStyle));
    const bool ok = c && c->data().valid;
    const int idx = ok ? c->editTarget() : -1;
    if (atSec < 0.0 && c) {
        atSec = c->positionSec();
    }

    // --- structure
    if (idx >= 0) {
        const auto& s = c->data().sections[static_cast<size_t>(idx)];
        menu.addSection(mondj::texte("Section: %1  (%2 beats)")
                                .arg(QString::fromStdString(s.label))
                                .arg(s.bars * 4));
        QMenu* type = menu.addMenu(mondj::texte("Change type"));
        type->setStyleSheet(QString::fromLatin1(kMenuStyle));
        for (const char* lbl : kLabels) {
            QPixmap px(10, 10);
            px.fill(colorFor(lbl));
            QAction* a = type->addAction(QIcon(px), QString::fromLatin1(lbl));
            a->setEnabled(s.label != lbl);
            QObject::connect(a, &QAction::triggered, pOwner, [c, idx, lbl]() { c->editSetType(idx, lbl); });
        }
        QObject::connect(menu.addAction(mondj::texte("Lengthen by one bar  (+4 beats)")),
                &QAction::triggered, pOwner, [c, idx]() { c->editMoveEnd(idx, 1); });
        QObject::connect(menu.addAction(mondj::texte("Shorten by one bar  (-4 beats)")),
                &QAction::triggered, pOwner, [c, idx]() { c->editMoveEnd(idx, -1); });
        QObject::connect(menu.addAction(mondj::texte("Split the section here")),
                &QAction::triggered, pOwner, [c, idx, atSec]() { c->editSplit(idx, atSec); });
        QObject::connect(menu.addAction(mondj::texte("Delete the section")),
                &QAction::triggered, pOwner, [c, idx]() { c->editRemove(idx); });
        QObject::connect(menu.addAction(mondj::texte("This is a “1” (downbeat)")),
                &QAction::triggered, pOwner, [c, atSec]() { c->editDownbeatHere(atSec); });
        if (c->isFlipped()) {
            QObject::connect(menu.addAction(mondj::texte("Undo the flip (original order)")),
                    &QAction::triggered, pOwner, [c]() { c->setOrder({}); });
        }
        QObject::connect(menu.addAction(mondj::texte("Return to the automatic analysis")),
                &QAction::triggered, pOwner, [c]() { c->resetToAnalysis(); });
    } else {
        menu.addSection(mondj::texte("Structure"));
        QAction* a = menu.addAction(c && c->hasTrack() ? mondj::texte("Analyzing sections…")
                                                       : mondj::texte("No song loaded"));
        a->setEnabled(false);
    }

    // --- grille
    menu.addSection(mondj::texte("Beat grid"));
    const QString g = group;
    struct Item {
        const char* text;
        const char* key;
    };
    const Item items[] = {
            {"Move the grid earlier", "beats_translate_earlier"},
            {"Move the grid later", "beats_translate_later"},
            {"Slower BPM", "beats_adjust_slower"},
            {"Faster BPM", "beats_adjust_faster"},
            {"Put a beat at the playhead", "beats_translate_curpos"},
    };
    for (const auto& it : items) {
        const char* key = it.key;
        QAction* a = menu.addAction(mondj::texte(it.text));
        QObject::connect(a, &QAction::triggered, pOwner, [g, key]() { pulse(g, key); });
    }
    QAction* lock = menu.addAction(mondj::texte("Lock the grid"));
    lock->setCheckable(true);
    lock->setChecked(ControlObject::get(ConfigKey(g, QStringLiteral("bpm_lock"))) > 0.0);
    QObject::connect(lock, &QAction::toggled, pOwner, [g](bool on) {
        ControlObject::set(ConfigKey(g, QStringLiteral("bpm_lock")), on ? 1.0 : 0.0);
    });
    QAction* panneau = menu.addAction(mondj::texte("Show the grid buttons under the deck"));
    panneau->setCheckable(true);
    panneau->setChecked(ControlObject::get(ConfigKey(QStringLiteral("[Skin]"), QStringLiteral("mondj_grille"))) > 0.0);
    QObject::connect(panneau, &QAction::toggled, pOwner, [](bool on) {
        ControlObject::set(ConfigKey(QStringLiteral("[Skin]"), QStringLiteral("mondj_grille")), on ? 1.0 : 0.0);
    });
    menu.exec(globalPos);
}

// ------------------------------------------------------------------ base
WMondjBase::WMondjBase(QWidget* pParent, const QString& group, int refreshMs)
        : WWidget(pParent),
          m_group(group) {
    connect(&m_refresh, &QTimer::timeout, this, [this]() {
        if (isVisible() && changed()) {
            update();
        }
    });
    m_refresh.start(refreshMs);
}

void WMondjBase::followWaveforms() {
    connect(WaveformWidgetFactory::instance(),
            &WaveformWidgetFactory::waveformUpdateTick,
            this,
            [this]() {
                if (isVisible() && moving()) {
                    update();
                }
            });
}

mondj::SectionControl* WMondjBase::control() const {
    return mondj::SectionControl::forGroup(m_group);
}

// ------------------------------------------------------------------ bande des sections
// Dessinee dans l'ordre de lecture (flip compris), comme la vue d'ensemble au-dessus.
WSectionStrip::WSectionStrip(QWidget* pParent, const QString& group)
        : WMondjBase(pParent, group, 100) {
}

double WSectionStrip::xForSec(double sec) const {
    auto* c = control();
    const double dur = c ? c->data().durationSec : 0.0;
    return dur > 0.0 ? c->toDisplay(sec / dur) * width() : 0.0;
}

double WSectionStrip::secAtX(int x) const {
    auto* c = control();
    const double dur = c ? c->data().durationSec : 0.0;
    return width() > 0 && c ? c->fromDisplay(static_cast<double>(x) / width()) * dur : 0.0;
}

int WSectionStrip::sectionAtX(int x) const {
    auto* c = control();
    return c ? c->data().sectionAt(secAtX(x)) : -1;
}

void WSectionStrip::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), QColor("#0d0d10"));
    auto* c = control();
    if (!c || !c->data().valid) {
        if (c && c->hasTrack()) {
            p.setPen(QColor("#5b5e68"));
            QFont f = font();
            f.setPixelSize(std::max(9, height() - 6));
            p.setFont(f);
            p.drawText(rect(), Qt::AlignCenter, mondj::texte("Analyzing…"));
        }
        return;
    }
    const auto& d = c->data();
    const double dur = d.durationSec;
    if (dur <= 0.0) {
        return;
    }
    const int cur = d.sectionAt(c->positionSec());
    const int sel = c->selected();
    QFont f = font();
    f.setPixelSize(std::max(9, height() - 6));
    f.setWeight(QFont::DemiBold);
    p.setFont(f);
    const double W = width();
    for (const auto& piece : c->displayPieces()) {
        const auto& s = d.sections[static_cast<size_t>(piece.section)];
        const double x0 = piece.dstStart / dur * W;
        const double x1 = (piece.dstStart + piece.srcEnd - piece.srcStart) / dur * W;
        QRectF r(x0 + 1, 1, std::max(1.0, x1 - x0 - 2), height() - 2);
        QColor col = colorFor(s.label);
        const bool on = piece.section == cur;
        QColor fill = col;
        if (!on) {
            fill.setAlpha(70); // comme la maquette : section en cours pleine, les autres teintees
        }
        if (m_dragging && piece.section == m_dropTarget) {
            fill = col.lighter(140);
        }
        p.setPen(piece.section == sel ? QPen(Qt::white, 1.5) : QPen(Qt::NoPen));
        p.setBrush(fill);
        p.drawRoundedRect(r, 2.5, 2.5);
        // phrases internes (32 temps) en pointilles
        p.setPen(QPen(on ? QColor(13, 13, 16, 140) : QColor(255, 255, 255, 70), 1, Qt::DotLine));
        for (double ph : s.phrases) {
            const double x = (piece.dstStart + ph - piece.srcStart) / dur * W;
            p.drawLine(QPointF(x, 3), QPointF(x, height() - 3));
        }
        p.setPen(on ? QColor("#0d0d10") : col.lighter(130));
        p.drawText(r, Qt::AlignCenter,
                p.fontMetrics().elidedText(QString::fromStdString(s.label), Qt::ElideRight,
                        static_cast<int>(r.width()) - 4));
    }
    // tete de lecture (position affichee, flip compris)
    const double x = c->toDisplay(c->positionSec() / dur) * W;
    p.setPen(QPen(Qt::white, 2));
    p.drawLine(QPointF(x, 0), QPointF(x, height()));
}

void WSectionStrip::mousePressEvent(QMouseEvent* e) {
    const QPoint pos = e->position().toPoint();
    if (e->button() == Qt::RightButton) {
        showEditor(pos);
        return;
    }
    if (e->button() == Qt::LeftButton) {
        m_pressSection = sectionAtX(pos.x());
        m_pressPos = pos;
        m_dragging = false;
        m_dropTarget = -1;
    }
}

void WSectionStrip::mouseMoveEvent(QMouseEvent* e) {
    if (m_pressSection < 0) {
        return;
    }
    const QPoint pos = e->position().toPoint();
    if (!m_dragging && (pos - m_pressPos).manhattanLength() > 8) {
        m_dragging = true;
        setCursor(Qt::ClosedHandCursor);
    }
    if (m_dragging) {
        m_dropTarget = sectionAtX(pos.x());
        update();
    }
}

void WSectionStrip::mouseReleaseEvent(QMouseEvent* e) {
    auto* c = control();
    if (e->button() != Qt::LeftButton || !c || m_pressSection < 0) {
        m_pressSection = -1;
        return;
    }
    if (m_dragging) {
        unsetCursor();
        // flip : la section glissee echange sa place avec la section visee
        const int target = sectionAtX(e->position().toPoint().x());
        if (target >= 0 && target != m_pressSection) {
            std::vector<int> order;
            for (const auto& piece : c->displayPieces()) {
                order.push_back(piece.section);
            }
            const auto a = std::find(order.begin(), order.end(), m_pressSection);
            const auto b = std::find(order.begin(), order.end(), target);
            if (a != order.end() && b != order.end()) {
                std::iter_swap(a, b);
                c->setOrder(order);
            }
        }
    } else {
        c->setSelected(m_pressSection);
        c->jumpToSection(m_pressSection);
    }
    m_pressSection = -1;
    m_dragging = false;
    m_dropTarget = -1;
    update();
}

void WSectionStrip::showEditor(const QPoint& pos) {
    // l'editeur s'ouvre seulement avec le bouton ✎ ÉDITER. Le clic droit sert seulement a
    // annuler une restructuration (sections deplacees).
    mondj::SectionControl* c = mondj::SectionControl::forGroup(m_group);
    if (!c || !c->isFlipped()) {
        return;
    }
    QMenu menu(this);
    menu.setStyleSheet(QString::fromLatin1(kMenuStyle));
    QObject::connect(menu.addAction(tr("Restore original order")),
            &QAction::triggered,
            this,
            [c]() { c->setOrder({}); });
    menu.exec(mapToGlobal(pos));
}

// ------------------------------------------------------------------ bouton ✎
WMondjEditButton::WMondjEditButton(QWidget* pParent, const QString& group)
        : WMondjBase(pParent, group, 500) {
    setCursor(Qt::PointingHandCursor);
}

void WMondjEditButton::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
    p.setPen(Qt::NoPen);
    p.setBrush(m_hover ? QColor("#33353c") : QColor("#25262b"));
    p.drawRoundedRect(r, 5, 5);
    QFont f = font();
    f.setPixelSize(std::max(10, height() - 10));
    f.setWeight(QFont::DemiBold);
    p.setFont(f);
    p.setPen(QColor("#c9ccd3"));
    p.drawText(r, Qt::AlignCenter, mondj::texte("✎  EDIT"));
}

void WMondjEditButton::mousePressEvent(QMouseEvent* e) {
    if (e->button() == Qt::LeftButton || e->button() == Qt::RightButton) {
        WMondjEditor::openFor(m_group, this);
    }
}

void WMondjEditButton::enterEvent(QEnterEvent*) {
    m_hover = true;
    update();
}

void WMondjEditButton::leaveEvent(QEvent*) {
    m_hover = false;
    update();
}

// ------------------------------------------------------------------ page des pads
namespace {
// valeurs de [Skin],ddj_pads_<deck> : modes du DDJ ; 8 = SECTIONS (touche KEYBOARD du DDJ)
struct PadPage {
    int value;
    const char* name;
};
constexpr PadPage kPadPages[] = {{0, "HOT CUE"}, {2, "BEAT JUMP"}, {6, "BEAT LOOP"}, {3, "STEMS"}, {8, "SECTIONS"},
        {1, "PAD FX1"}, {5, "PAD FX2"}, {7, "KEY SHIFT"}};
} // namespace

WMondjPadMenu::WMondjPadMenu(QWidget* pParent, const QString& group)
        : WMondjBase(pParent, group, 500),
          m_pPage(new ControlProxy(QStringLiteral("[Skin]"), QStringLiteral("ddj_pads_") + group.mid(8, 1), this)) {
    m_pPage->connectValueChanged(this, [this](double) { update(); });
    setCursor(Qt::PointingHandCursor);
}

int WMondjPadMenu::page() const {
    const int value = static_cast<int>(m_pPage->get());
    return value == 4 ? 8 : value;
}

void WMondjPadMenu::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
    p.setPen(Qt::NoPen);
    p.setBrush(m_hover ? QColor("#33353c") : QColor("#25262b"));
    p.drawRoundedRect(r, 5, 5);
    QFont f = font();
    f.setPixelSize(std::max(10, height() - 9));
    f.setWeight(QFont::Bold);
    p.setFont(f);
    p.setPen(QColor("#e9eaee"));
    const int current = page();
    for (const PadPage& pad : kPadPages) {
        if (pad.value == current) {
            p.drawText(r.adjusted(9, 0, -18, 0), Qt::AlignVCenter | Qt::AlignLeft, QString::fromLatin1(pad.name));
        }
    }
    const QPointF c(r.right() - 11, r.center().y() + 0.5);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#c9ccd3"));
    p.drawPolygon(QPolygonF({c + QPointF(-4, -2.2), c + QPointF(4, -2.2), c + QPointF(0, 2.8)}));
}

void WMondjPadMenu::mousePressEvent(QMouseEvent* e) {
    if (e->button() != Qt::LeftButton && e->button() != Qt::RightButton) {
        return;
    }
    QMenu menu(this);
    const int current = page();
    for (const PadPage& pad : kPadPages) {
        QAction* const pAction = menu.addAction(QString::fromLatin1(pad.name));
        pAction->setCheckable(true);
        pAction->setChecked(pad.value == current);
        pAction->setData(pad.value);
    }
    menu.setStyleSheet(QString::fromLatin1(kMenuStyle));
    const QAction* const pChosen = menu.exec(mapToGlobal(QPoint(0, height() + 2)));
    if (pChosen && pChosen->data().toInt() != current) {
        m_pPage->set(pChosen->data().toInt());
    }
}

void WMondjPadMenu::enterEvent(QEnterEvent*) {
    m_hover = true;
    update();
}

void WMondjPadMenu::leaveEvent(QEvent*) {
    m_hover = false;
    update();
}

// ------------------------------------------------------------------ bouton REC
namespace {
constexpr int kRecButtonWidth = 66;
} // namespace

WMondjRecButton::WMondjRecButton(QWidget* pParent, const QString& group)
        : WMondjBase(pParent, group, 40),
          m_pStatus(new ControlProxy(QStringLiteral("[Recording]"), QStringLiteral("status"), this)),
          m_pToggle(new ControlProxy(QStringLiteral("[Recording]"), QStringLiteral("toggle_recording"), this)),
          m_pSeconds(new ControlProxy(QStringLiteral("[Recording]"), QStringLiteral("mondj_seconds"), this)),
          m_pVu(new ControlProxy(QStringLiteral("[Recording]"), QStringLiteral("vu_meter"), this)) {
    m_clock.start();
}

void WMondjRecButton::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const int status = static_cast<int>(m_pStatus->get());
    const bool waiting = status == 1;
    const bool recording = status >= 2;
    const bool lit = recording || (waiting && (m_clock.elapsed() / 450) % 2 == 0);

    // le bouton : meme contour et meme hauteur que ZOOM
    const QRectF b(0.5, 0.5, kRecButtonWidth - 1.0, height() - 1.0);
    p.setPen(QPen(recording || waiting ? QColor("#ff4d4d") : (m_hover ? QColor("#5b5e68") : QColor("#2f3036")), 1));
    p.setBrush(recording ? QColor("#d92f2f") : (lit ? QColor("#5a2226") : QColor("#26272c")));
    p.drawRoundedRect(b, 5, 5);
    QFont f = font();
    f.setPixelSize(10);
    f.setBold(true);
    p.setFont(f);
    const QString text = QStringLiteral("REC");
    const double textWidth = p.fontMetrics().horizontalAdvance(text);
    const double left = b.center().x() - (textWidth + 14.0) / 2.0;
    const QColor ink = recording ? QColor("#ffffff")
                                 : (waiting ? QColor(lit ? "#ff6b6b" : "#a4555a") : QColor("#e9eaee"));
    p.setPen(Qt::NoPen);
    p.setBrush(recording ? QColor("#ffffff") : (waiting ? ink : QColor("#8b8e97")));
    p.drawEllipse(QPointF(left + 4.0, b.center().y()), 4.0, 4.0);
    p.setPen(ink);
    p.drawText(QRectF(left + 14.0, b.top(), textWidth + 4.0, b.height()), Qt::AlignLeft | Qt::AlignVCenter, text);

    // le temps
    const int s = recording ? std::max(0, static_cast<int>(m_pSeconds->get())) : 0;
    const QString time = s >= 3600
            ? QStringLiteral("%1:%2:%3").arg(s / 3600).arg(s / 60 % 60, 2, 10, QChar('0')).arg(s % 60, 2, 10, QChar('0'))
            : QStringLiteral("%1:%2").arg(s / 60, 2, 10, QChar('0')).arg(s % 60, 2, 10, QChar('0'));
    f.setPixelSize(12);
    f.setBold(false);
    p.setFont(f);
    p.setPen(recording ? QColor("#e9eaee") : QColor("#8b8e97"));
    p.drawText(QRectF(kRecButtonWidth, 0, 62, height()), Qt::AlignCenter, time);

    // le vumetre de ce qui entre dans l'enregistrement
    const QRectF v(kRecButtonWidth + 64, height() / 2.0 - 4.0, width() - kRecButtonWidth - 64, 8);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#2a2b30"));
    p.drawRoundedRect(v, 2, 2);
    const double level = std::clamp(m_pVu->get(), 0.0, 1.0);
    if (level > 0.01) {
        QLinearGradient g(v.topLeft(), v.topRight());
        g.setColorAt(0.0, QColor("#33d14a"));
        g.setColorAt(0.65, QColor("#33d14a"));
        g.setColorAt(0.82, QColor("#e8d317"));
        g.setColorAt(1.0, QColor("#ff4d4d"));
        p.setBrush(g);
        p.drawRoundedRect(QRectF(v.left(), v.top(), v.width() * level, v.height()), 2, 2);
    }
}

void WMondjRecButton::mousePressEvent(QMouseEvent* e) {
    if (e->button() != Qt::LeftButton || e->pos().x() > kRecButtonWidth) {
        return;
    }
    m_pToggle->set(1.0);
    m_pToggle->set(0.0);
    update();
}

void WMondjRecButton::enterEvent(QEnterEvent*) {
    m_hover = true;
    update();
}

void WMondjRecButton::leaveEvent(QEvent*) {
    m_hover = false;
    update();
}

// ------------------------------------------------------------------ bouton LIMIT
WMondjLimitButton::WMondjLimitButton(QWidget* pParent, const QString& group)
        : WMondjBase(pParent, group, 100),
          m_pEnabled(new ControlProxy(QStringLiteral("[Main]"), QStringLiteral("mondj_limit_enabled"), this)),
          m_pCeiling(new ControlProxy(QStringLiteral("[Main]"), QStringLiteral("mondj_limit_ceiling"), this)),
          m_pAmount(new ControlProxy(QStringLiteral("[Main]"), QStringLiteral("mondj_limit_amount"), this)),
          m_pActive(new ControlProxy(QStringLiteral("[Main]"), QStringLiteral("mondj_limit_active"), this)),
          m_pReduction(new ControlProxy(QStringLiteral("[Main]"), QStringLiteral("mondj_limit_reduction"), this)) {
    setCursor(Qt::PointingHandCursor);
}

void WMondjLimitButton::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    // meme hauteur et meme contour que les boutons ZOOM (24 dec.)
    const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    const bool on = m_pEnabled->get() > 0.5;
    const bool active = on && m_pActive->get() > 0.5;
    p.setPen(QPen(active ? QColor("#ff8a1f") : QColor("#2f3036"), 1));
    p.setBrush(active ? QColor(255, 138, 31, 70) : QColor("#26272c"));
    p.drawRoundedRect(r, 5, 5);
    QFont f = font();
    f.setPixelSize(10);
    f.setBold(true);
    p.setFont(f);
    p.setPen(active ? QColor("#ffb36b") : (on ? QColor("#c9ccd3") : QColor("#6b6e77")));
    const double c = m_pCeiling->get();
    const QString val = !on ? QStringLiteral("OFF")
                            : (c > 0.01 ? QStringLiteral("+%1").arg(c, 0, 'f', c == std::floor(c) ? 0 : 1)
                                        : QStringLiteral("0"));
    p.drawText(r, Qt::AlignCenter, QStringLiteral("LIMIT %1").arg(val));
}

void WMondjLimitButton::mousePressEvent(QMouseEvent* e) {
    if (e->button() != Qt::LeftButton && e->button() != Qt::RightButton) {
        return;
    }
    QMenu menu(this);
    auto* pBox = new QWidget(&menu);
    pBox->setMinimumWidth(260);
    auto* v = new QVBoxLayout(pBox);
    v->setContentsMargins(12, 10, 12, 10);
    v->setSpacing(6);
    auto* pTitle = new QLabel(mondj::texte("Master compressor-limiter"), pBox);
    pTitle->setStyleSheet(QStringLiteral("font-weight: bold; color: #e9eaee;"));
    v->addWidget(pTitle);
    auto* pOn = new QCheckBox(mondj::texte("On (nothing can clip)"), pBox);
    pOn->setChecked(m_pEnabled->get() > 0.5);
    v->addWidget(pOn);
    auto* pCeilLbl = new QLabel(pBox);
    v->addWidget(pCeilLbl);
    auto* pCeil = new QSlider(Qt::Horizontal, pBox);
    pCeil->setRange(0, 12); // pas de 0,5
    pCeil->setValue(static_cast<int>(std::lround(m_pCeiling->get() * 2.0)));
    v->addWidget(pCeil);
    auto* pAmtLbl = new QLabel(pBox);
    v->addWidget(pAmtLbl);
    auto* pAmt = new QSlider(Qt::Horizontal, pBox);
    pAmt->setRange(0, 100);
    pAmt->setValue(static_cast<int>(std::lround(m_pAmount->get() * 100.0)));
    v->addWidget(pAmt);
    auto* pRed = new QLabel(pBox);
    pRed->setStyleSheet(QStringLiteral("color: #8b8e97;"));
    v->addWidget(pRed);
    auto refreshLabels = [this, pCeil, pCeilLbl, pAmt, pAmtLbl, pRed]() {
        const double c = pCeil->value() / 2.0;
        pCeilLbl->setText(mondj::texte("Ceiling: %1 on the VU meter").arg(
                c > 0.01 ? QStringLiteral("+%1").arg(c, 0, 'f', 1) : QStringLiteral("0")));
        const int a = pAmt->value();
        pAmtLbl->setText(mondj::texte("Compression: %1").arg(a == 0 ? mondj::texte("none (limiter only)")
                                                       : (a < 40 ? mondj::texte("soft (%1 %)").arg(a)
                                                                 : (a < 75 ? mondj::texte("medium (%1 %)").arg(a)
                                                                           : mondj::texte("strong (%1 %)").arg(a)))));
        pRed->setText(mondj::texte("Current reduction: %1 dB").arg(m_pReduction->get(), 0, 'f', 1));
    };
    refreshLabels();
    connect(pOn, &QCheckBox::toggled, this, [this](bool on) {
        m_pEnabled->set(on ? 1.0 : 0.0);
        update();
    });
    connect(pCeil, &QSlider::valueChanged, this, [this, refreshLabels](int v) {
        m_pCeiling->set(v / 2.0);
        refreshLabels();
        update();
    });
    connect(pAmt, &QSlider::valueChanged, this, [this, refreshLabels](int v) {
        m_pAmount->set(v / 100.0);
        refreshLabels();
    });
    QTimer live;
    connect(&live, &QTimer::timeout, pBox, refreshLabels);
    live.start(200);
    auto* pAction = new QWidgetAction(&menu);
    pAction->setDefaultWidget(pBox);
    menu.addAction(pAction);
    menu.exec(mapToGlobal(QPoint(width() - 260, height() + 2)));
}

// ------------------------------------------------------------------ compteur central
WPhraseCounter::WPhraseCounter(QWidget* pParent, const QString& group)
        : WMondjBase(pParent, group, 80) {
}

void WPhraseCounter::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    auto* c = control();
    if (!c || !c->data().valid) {
        return;
    }
    const auto& d = c->data();
    const double pos = c->positionSec();
    const int si = d.sectionAt(pos);
    if (si < 0) {
        return;
    }
    const auto& s = d.sections[static_cast<size_t>(si)];
    const int bar = d.barAt(pos) - d.barAt(s.startSec + 0.01) + 1;
    // petit et discret, centre verticalement (maquette : 17 px et 16 px)
    QFont f = font();
    f.setPixelSize(14);
    p.setFont(f);
    const int h2 = 18;
    const int y0 = std::max(0, (height() - 2 * h2) / 2);
    const QRect top(0, y0, width(), h2);
    const QRect bottom(0, y0 + h2, width(), h2);
    p.setPen(QColor("#e9eaee"));
    p.drawText(top, Qt::AlignCenter, QStringLiteral("%1/%2").arg(std::max(1, bar)).arg(s.bars));
    p.setPen(colorFor(s.label));
    f.setBold(true);
    p.setFont(f);
    p.drawText(bottom, Qt::AlignCenter, QString::fromStdString(s.label));
}

// ------------------------------------------------------------------ platine
WMondjPlatter::WMondjPlatter(QWidget* pParent, const QString& group)
        : WMondjBase(pParent, group, 250),
          m_pBpm(new ControlProxy(group, QStringLiteral("bpm"), this)),
          m_pRatio(new ControlProxy(group, QStringLiteral("rate_ratio"), this)),
          m_pPlay(new ControlProxy(group, QStringLiteral("play"), this)),
          m_pScratch(new ControlProxy(group, QStringLiteral("scratch2_enable"), this)) {
    m_clock.start();
    followWaveforms();
}

bool WMondjPlatter::moving() {
    // arretee : la minuterie (4 fois par seconde) suffit pour les textes
    const auto* c = control();
    return m_pPlay->get() > 0.0 || m_pScratch->get() > 0.0 || (c && c->positionSec() != m_affiche);
}

void WMondjPlatter::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    // une couleur par deck : 1 violet, 2 turquoise, 3 corail, 4 vert lime
    const QColor ring = m_group.contains(QLatin1Char('4')) ? QColor("#9bdc4a")
            : m_group.contains(QLatin1Char('3'))           ? QColor("#ff7a5c")
            : m_group.contains(QLatin1Char('2'))           ? QColor("#22c3b5")
                                                           : QColor("#8b6cf6");
    const int side = std::min(width(), height()) - 8;
    const QRectF outer((width() - side) / 2.0, (height() - side) / 2.0, side, side);
    auto* c = control();

    // position : le moteur ne la publie que toutes les ~20-40 ms ; entre deux mises a jour,
    // on avance au rythme de la lecture pour que l'aiguille tourne sans saccade
    const double raw = c ? c->positionSec() : 0.0;
    const qint64 now = m_clock.elapsed();
    if (raw != m_lastPos) {
        // vitesse reelle mesuree entre deux mises a jour du moteur (sert pendant un scratch)
        const qint64 dt = now - m_lastPosMs;
        if (dt > 0 && dt < 120) {
            m_vitesse = (raw - m_lastPos) / (dt / 1000.0);
        } else {
            m_vitesse = 0.0;
        }
        m_lastPos = raw;
        m_lastPosMs = now;
    }
    double pos = raw;
    const bool scratch = m_pScratch->get() > 0.0;
    if (scratch) {
        // pendant un scratch : on prolonge le mouvement reel (vitesse mesuree, meme vers
        // l'arriere) sur un court instant, puis on lisse l'affichage -> aiguille douce
        pos += std::min<qint64>(now - m_lastPosMs, 30) / 1000.0 * m_vitesse;
        if (m_affiche > -1e8) {
            pos = m_affiche + (pos - m_affiche) * 0.6;
        }
    } else if (m_pPlay->get() > 0.0) {
        pos += std::min<qint64>(now - m_lastPosMs, 80) / 1000.0 * m_pRatio->get();
    }

    m_affiche = pos;
    // (25 dec.) le plateau et le centre (textes) changent rarement : dessines une fois, puis recopies.
    // Seuls l'anneau d'avancement et l'aiguille sont redessines a chaque image.
    const QRectF arcRect = outer.adjusted(3, 3, -3, -3);
    const qreal dpr = devicePixelRatioF();
    const auto blank = [&] {
        QPixmap pixmap(QSize(qCeil(width() * dpr), qCeil(height() * dpr)));
        pixmap.setDevicePixelRatio(dpr);
        pixmap.fill(Qt::transparent);
        return pixmap;
    };
    const bool resized = m_plate.isNull() || m_plate.devicePixelRatio() != dpr || m_plateSize != size();
    if (resized) {
        m_plateSize = size();
        m_plate = blank();
        QPainter plate(&m_plate);
        plate.setRenderHint(QPainter::Antialiasing);
        plate.setPen(Qt::NoPen);
        plate.setBrush(QColor("#0b0b0e"));
        plate.drawEllipse(outer);
        QColor track = ring;
        track.setAlpha(50);
        plate.setBrush(Qt::NoBrush);
        plate.setPen(QPen(track, 5));
        plate.drawEllipse(arcRect);
    }
    p.drawPixmap(QPointF(0, 0), m_plate);
    // anneau exterieur = barre d'avancement de la chanson
    p.setBrush(Qt::NoBrush);
    const double dur = c ? c->data().durationSec : 0.0;
    double frac = 0.0;
    if (c && dur > 0.0) {
        frac = std::clamp(pos / dur, 0.0, 1.0);
    }
    if (frac > 0.0) {
        p.setPen(QPen(ring, 5, Qt::SolidLine, Qt::FlatCap));
        p.drawArc(arcRect, 90 * 16, -static_cast<int>(frac * 360.0 * 16));
    }
    // aiguille qui tourne a 33 tours/min
    p.save();
    p.translate(outer.center());
    p.rotate(std::fmod(pos * 200.0, 360.0));
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#e9eaee"));
    p.drawRoundedRect(QRectF(-2.5, -side / 2.0 + 10, 5, side * 0.13), 2, 2);
    p.restore();

    const double bpm = m_pBpm->get();
    const double pitch = (m_pRatio->get() - 1.0) * 100.0;
    CenterText text;
    text.started = frac > 0.0;
    text.pitch = (pitch >= 0 ? QStringLiteral("+") : QString()) + QString::number(pitch, 'f', 1) + QStringLiteral(" %");
    text.bpm = bpm > 0 ? QString::number(bpm, 'f', 1) : QStringLiteral("—");
    text.phraseColor = QColor("#a4a7b0").rgb();
    if (c && c->data().valid) {
        const auto& d = c->data();
        const int si = d.sectionAt(pos);
        if (si >= 0) {
            const auto& s = d.sections[static_cast<size_t>(si)];
            text.phrase = QString::fromStdString(s.label);
            text.phraseColor = colorFor(s.label).rgb();
            const int left = d.barAt(s.endSec - 0.01) - d.barAt(pos);
            text.bars = QStringLiteral("-%1").arg(std::max(0, left + 1));
        }
    }
    if (resized || m_center.isNull() || !(text == m_centerText)) {
        m_centerText = text;
        m_center = blank();
        QPainter center(&m_center);
        center.setRenderHint(QPainter::Antialiasing);
        const QRectF inner = outer.adjusted(side * 0.17, side * 0.17, -side * 0.17, -side * 0.17);
        QColor border = ring; // contour du centre : couleur du deck des que la chanson est partie
        if (!text.started) {
            border.setAlpha(50);
        }
        center.setPen(QPen(border, 5));
        center.setBrush(QColor("#26272c"));
        center.drawEllipse(inner);
        const double h = inner.height();
        QFont f = font();
        const auto line = [&](const QString& t, double y, int px, bool bold, const QColor& col) {
            f.setPixelSize(px);
            f.setBold(bold);
            center.setFont(f);
            center.setPen(col);
            center.drawText(QRectF(inner.left(), inner.top() + y * h, inner.width(), h * 0.25), Qt::AlignCenter, t);
        };
        line(text.pitch, 0.08, static_cast<int>(h * 0.11), false, QColor("#a4a7b0"));
        line(text.bpm, 0.28, static_cast<int>(h * 0.19), true, QColor("#e9eaee"));
        line(text.phrase, 0.50, static_cast<int>(h * 0.13), true, QColor::fromRgb(text.phraseColor));
        line(text.bars, 0.68, static_cast<int>(h * 0.16), false, QColor("#e9eaee"));
    }
    p.drawPixmap(QPointF(0, 0), m_center);
}

// ------------------------------------------------------------------ pads de sections
WSectionPad::WSectionPad(QWidget* pParent, const QString& group, int index)
        : WMondjBase(pParent, group, 250),
          m_index(index) {
}

// pad compact : fond arrondi, nom puis petit triangle juste dessous, centres verticalement
static void mondjDrawPad(QPainter& p, const QRect& r, const QString& name, const QColor& textCol,
        const QColor& triCol, bool fillTri, bool highlighted) {
    p.setPen(Qt::NoPen);
    p.setBrush(highlighted ? QColor("#2c2d33") : QColor("#1d1e23"));
    p.drawRoundedRect(QRectF(r).adjusted(0.5, 0.5, -0.5, -0.5), 5, 5);
    QFont f = p.font();
    f.setPixelSize(9);   // comme les autres pads (texte fin)
    f.setWeight(QFont::DemiBold);
    p.setFont(f);
    const int textH = 12;
    const int triH = 8;
    const int gap = 3;
    const int y0 = std::max(2, (r.height() - (textH + gap + triH)) / 2);
    const QRect tr(r.left() + 9, r.top() + y0, r.width() - 14, textH);
    p.setPen(textCol);
    p.drawText(tr, Qt::AlignLeft | Qt::AlignVCenter, p.fontMetrics().elidedText(name, Qt::ElideRight, tr.width()));
    QPainterPath tri;
    const QPointF o(r.left() + 10, r.top() + y0 + textH + gap);
    tri.moveTo(o);
    tri.lineTo(o + QPointF(7, triH / 2.0));
    tri.lineTo(o + QPointF(0, triH));
    tri.closeSubpath();
    p.setPen(QPen(triCol, 1.5));
    p.setBrush(fillTri ? QBrush(triCol) : QBrush(Qt::NoBrush));
    p.drawPath(tri);
}

WSectionPad::Look WSectionPad::look() const {
    Look look{QStringLiteral("—"), QColor("#3a3b42").rgb(), false};
    const auto* c = control();
    if (c && c->data().valid) {
        const auto pads = c->data().smartPads();
        const int si = pads[static_cast<size_t>(m_index)];
        if (si >= 0) {
            const auto& s = c->data().sections[static_cast<size_t>(si)];
            look.name = QString::fromStdString(s.label);
            look.color = colorFor(s.label).rgb();
            look.current = c->data().sectionAt(c->positionSec()) == si;
        }
    }
    return look;
}

bool WSectionPad::changed() {
    return !(look() == m_drawn);
}

void WSectionPad::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    m_drawn = look();
    mondjDrawPad(p, rect(), m_drawn.name, QColor("#c9ccd3"), QColor::fromRgb(m_drawn.color), m_drawn.current, m_drawn.current);
}

void WSectionPad::mousePressEvent(QMouseEvent* e) {
    auto* c = control();
    if (e->button() != Qt::LeftButton || !c || !c->data().valid) {
        return;
    }
    const auto pads = c->data().smartPads();
    if (pads[static_cast<size_t>(m_index)] >= 0) {
        c->jumpToSection(pads[static_cast<size_t>(m_index)]);
    }
}

// ------------------------------------------------------------------ pads de hot cue
WMondjCuePad::WMondjCuePad(QWidget* pParent, const QString& group, int number)
        : WMondjBase(pParent, group, 120),
          m_number(number),
          m_pStatus(new ControlProxy(group, QStringLiteral("hotcue_%1_status").arg(number), this)),
          m_pColor(new ControlProxy(group, QStringLiteral("hotcue_%1_color").arg(number), this)),
          m_pActivate(new ControlProxy(group, QStringLiteral("hotcue_%1_activate").arg(number), this)),
          m_pClear(new ControlProxy(group, QStringLiteral("hotcue_%1_clear").arg(number), this)) {
}

WMondjCuePad::Look WMondjCuePad::look() const {
    Look look;
    look.status = static_cast<int>(m_pStatus->get());
    const bool set = look.status > 0;
    look.color = set ? static_cast<QRgb>(m_pColor->get()) : QColor("#3a3b42").rgb();
    // lettre A..H comme sur les jogs du DDJ-1000, puis le nom de la cue s'il y en a un
    look.name = QString(QChar(static_cast<char16_t>(u'A' + (m_number - 1))));
    if (set) {
        const TrackPointer pTrack = PlayerInfo::instance().getTrackInfo(m_group);
        if (pTrack) {
            const auto cues = pTrack->getCuePoints();
            for (const auto& pCue : cues) {
                if (pCue && pCue->getHotCue() == m_number - 1 && !pCue->getLabel().isEmpty()) {
                    look.name += QStringLiteral("  ") + pCue->getLabel();
                    break;
                }
            }
        }
    }
    return look;
}

bool WMondjCuePad::changed() {
    return !(look() == m_drawn);
}

void WMondjCuePad::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    m_drawn = look();
    const bool set = m_drawn.status > 0;
    const bool active = m_drawn.status == 2;
    QColor col = QColor::fromRgb(m_drawn.color);
    col.setAlpha(255);
    mondjDrawPad(p, rect(), m_drawn.name, set ? QColor("#e9eaee") : QColor("#6b6e77"), col, active, active);
}

void WMondjCuePad::mousePressEvent(QMouseEvent* e) {
    if (e->button() == Qt::RightButton) {
        m_pClear->set(1.0);
        m_pClear->set(0.0);
    } else if (e->button() == Qt::LeftButton) {
        m_pActivate->set(1.0);
    }
    update();
}

void WMondjCuePad::mouseReleaseEvent(QMouseEvent* e) {
    if (e->button() == Qt::LeftButton) {
        m_pActivate->set(0.0);
    }
    update();
}

// ------------------------------------------------------------------ tempo / plage
WMondjTempoInfo::WMondjTempoInfo(QWidget* pParent, const QString& group)
        : WMondjBase(pParent, group, 150),
          m_pRatio(new ControlProxy(group, QStringLiteral("rate_ratio"), this)),
          m_pRange(new ControlProxy(group, QStringLiteral("rateRange"), this)) {
}

void WMondjTempoInfo::paintEvent(QPaintEvent*) {
    QPainter p(this);
    const double ratio = m_pRatio->get();
    const double pct = ratio > 0.0 ? (ratio - 1.0) * 100.0 : 0.0;
    const double range = m_pRange->get() * 100.0;
    QString rangeText = range >= 99.5 ? QStringLiteral("WIDE")
                                      : QStringLiteral("\u00b1%1 %").arg(range, 0, 'f', 0);
    QFont f = font();
    f.setPixelSize(11);
    p.setFont(f);
    p.setPen(QColor("#a4a7b0"));
    const QString var = (pct >= 0 ? QStringLiteral("+") : QString()) + QString::number(pct, 'f', 1) + QStringLiteral(" %");
    p.drawText(QRect(0, 0, width(), height() / 2), Qt::AlignCenter, var);
    p.setPen(QColor("#e8a317"));
    p.drawText(QRect(0, height() / 2, width(), height() - height() / 2), Qt::AlignCenter, rangeText);
}

// ------------------------------------------------------------------ bande sous la waveform
WSectionScroll::WSectionScroll(QWidget* pParent, const QString& group)
        : WMondjBase(pParent, group, 250) {
    // redessinee a chaque image de la waveform (meme cadence, meme position) : plus de saccades
    followWaveforms();
}

void WSectionScroll::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), QColor("#0b0b0e"));
    auto* c = control();
    double first = 0.0;
    double last = 0.0;
    if (!c || !c->data().valid || c->data().durationSec <= 0.0 ||
            !WaveformWidgetFactory::instance()->mondjDisplayedRange(m_group, &first, &last)) {
        return;
    }
    const auto& d = c->data();
    const double dur = d.durationSec;
    const double W = width();
    const double span = last - first;
    const int cur = d.sectionAt(c->positionSec());
    QFont f = font();
    f.setPixelSize(std::max(9, height() - 5));
    f.setWeight(QFont::DemiBold);
    // positions au sous-pixel : le texte glisse au lieu de sauter de pixel en pixel
    f.setHintingPreference(QFont::PreferNoHinting);
    p.setFont(f);
    const QFontMetricsF fm(f);
    const double baseline = (height() + fm.ascent() - fm.descent()) / 2.0;
    // DDJ-1000BOX : chanson restructuree -> les cases suivent l'ordre de la version
    // restructuree, comme la waveform du dessous
    struct Case {
        size_t i;
        double debut;
        double fin;
    };
    std::vector<Case> cases;
    if (c->isFlipped()) {
        for (const auto& pc : c->displayPieces()) {
            if (pc.section >= 0 && static_cast<size_t>(pc.section) < d.sections.size()) {
                cases.push_back({static_cast<size_t>(pc.section),
                        pc.dstStart,
                        pc.dstStart + pc.srcEnd - pc.srcStart});
            }
        }
    } else {
        for (size_t i = 0; i < d.sections.size(); ++i) {
            cases.push_back({i, d.sections[i].startSec, d.sections[i].endSec});
        }
    }
    for (const auto& ca : cases) {
        const size_t i = ca.i;
        const auto& s = d.sections[i];
        const double x0 = (ca.debut / dur - first) / span * W;
        const double x1 = (ca.fin / dur - first) / span * W;
        if (x1 < 0 || x0 > W) {
            continue;
        }
        QColor col = colorFor(s.label);
        col.setAlpha(static_cast<int>(i) == cur ? 150 : 70); // translucide
        const QRectF r(x0 + 1, 1, x1 - x0 - 2, height() - 2);
        p.setPen(Qt::NoPen);
        p.setBrush(col);
        p.drawRoundedRect(r, 2, 2);
        // le nom reste visible meme quand le debut de la section est deja passe
        const QRectF visible = r.intersected(QRectF(0, 0, W, height()));
        p.setPen(QColor(233, 234, 238, 220));
        const QString nom = fm.elidedText(QString::fromStdString(s.label), Qt::ElideRight,
                visible.width() - 10);
        p.save();
        p.setClipRect(visible);
        p.drawText(QPointF(visible.left() + 6.0, baseline), nom);
        p.restore();
    }
}
