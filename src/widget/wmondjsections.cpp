#include "widget/wmondjsections.h"

#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <cmath>

#include "control/controlproxy.h"
#include "mondj/sectioncontrol.h"
#include "moc_wmondjsections.cpp"

namespace {

const char* const kLabels[] = {"Intro", "Groove", "Buildup", "Drop", "Break", "Outro"};

QColor colorFor(const std::string& label) {
    return QColor(mondj::SectionData::colorFor(label));
}

int countBars(const mondj::SectionData& d, double a, double b) {
    int n = 0;
    for (double t : d.downbeats) {
        if (t >= a - 0.02 && t < b - 0.02) {
            ++n;
        }
    }
    return std::max(1, n);
}

// fusionne les sections voisines de meme type (comme djay : changer le type d'une
// section pour celui de sa voisine les reunit)
void normalize(mondj::SectionData* d) {
    std::vector<mondj::Section> out;
    for (const auto& s : d->sections) {
        if (s.endSec - s.startSec < 0.05) {
            continue;
        }
        if (!out.empty() && out.back().label == s.label) {
            out.back().phrases.push_back(s.startSec);
            out.back().phrases.insert(out.back().phrases.end(), s.phrases.begin(), s.phrases.end());
            out.back().endSec = s.endSec;
        } else {
            out.push_back(s);
        }
    }
    for (auto& s : out) {
        std::vector<double> ph;
        for (double p : s.phrases) {
            if (p > s.startSec + 0.05 && p < s.endSec - 0.05) {
                ph.push_back(p);
            }
        }
        std::sort(ph.begin(), ph.end());
        s.phrases = ph;
        s.bars = countBars(*d, s.startSec, s.endSec);
    }
    d->sections = out;
    d->order.clear(); // la structure change : on revient a l'ordre naturel
}

double nearestDownbeat(const mondj::SectionData& d, double sec) {
    if (d.downbeats.empty()) {
        return sec;
    }
    return *std::min_element(d.downbeats.begin(), d.downbeats.end(),
            [sec](double a, double b) { return std::abs(a - sec) < std::abs(b - sec); });
}

int nearestBeatIndex(const mondj::SectionData& d, double sec) {
    int best = -1;
    double bd = 1e9;
    for (size_t i = 0; i < d.beats.size(); ++i) {
        const double e = std::abs(d.beats[i] - sec);
        if (e < bd) {
            bd = e;
            best = static_cast<int>(i);
        }
    }
    return best;
}

} // namespace

// ------------------------------------------------------------------ base
WMondjBase::WMondjBase(QWidget* pParent, const QString& group, int refreshMs)
        : WWidget(pParent),
          m_group(group) {
    connect(&m_refresh, &QTimer::timeout, this, [this]() { update(); });
    m_refresh.start(refreshMs);
}

mondj::SectionControl* WMondjBase::control() const {
    return mondj::SectionControl::forGroup(m_group);
}

// ------------------------------------------------------------------ bande des sections
WSectionStrip::WSectionStrip(QWidget* pParent, const QString& group)
        : WMondjBase(pParent, group, 100) {
    setMouseTracking(false);
    setToolTip(tr("Sections : clic = aller a la section, glisser = changer l'ordre (flip), "
                  "clic droit = editer la structure"));
}

double WSectionStrip::xForSec(double sec) const {
    auto* c = control();
    const double dur = c ? c->data().durationSec : 0.0;
    return dur > 0.0 ? sec / dur * width() : 0.0;
}

double WSectionStrip::secAtX(int x) const {
    auto* c = control();
    const double dur = c ? c->data().durationSec : 0.0;
    return width() > 0 ? static_cast<double>(x) / width() * dur : 0.0;
}

int WSectionStrip::sectionAtX(int x) const {
    auto* c = control();
    return c ? c->data().sectionAt(secAtX(x)) : -1;
}

void WSectionStrip::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), QColor("#0b0b0e"));
    auto* c = control();
    if (!c || !c->data().valid) {
        p.setPen(QColor("#5b5e68"));
        p.drawText(rect(), Qt::AlignCenter, c && c->hasTrack() ? tr("Analyse des phrases...") : QString());
        return;
    }
    const auto& d = c->data();
    const int n = static_cast<int>(d.sections.size());
    QFont f = font();
    f.setPixelSize(std::max(9, height() - 6));
    f.setBold(true);
    p.setFont(f);
    for (int i = 0; i < n; ++i) {
        const auto& s = d.sections[static_cast<size_t>(i)];
        QRectF r(xForSec(s.startSec) + 1, 1, xForSec(s.endSec) - xForSec(s.startSec) - 2, height() - 2);
        QColor col = colorFor(s.label);
        const bool odd = (s.bars % 4 != 0) && i > 0 && i < n - 1;
        p.setPen(odd ? QPen(QColor("#e8a317"), 2) : QPen(Qt::NoPen));
        p.setBrush(QBrush(odd ? QColor("#3a2a08") : col));
        if (i == m_dropTarget && m_dragging) {
            p.setBrush(col.lighter(150));
        }
        p.drawRoundedRect(r, 3, 3);
        // phrases de 32 temps a l'interieur : pointilles
        p.setPen(QPen(QColor(255, 255, 255, 110), 1, Qt::DashLine));
        for (double ph : s.phrases) {
            const double x = xForSec(ph);
            p.drawLine(QPointF(x, 2), QPointF(x, height() - 2));
        }
        p.setPen(odd ? QColor("#ffffff") : QColor("#0d0d10"));
        QString txt = QString::fromStdString(s.label);
        if (!d.order.empty()) {
            const auto it = std::find(d.order.begin(), d.order.end(), i);
            if (it != d.order.end()) {
                txt = QStringLiteral("%1 · %2").arg(static_cast<int>(it - d.order.begin()) + 1).arg(txt);
            }
        }
        p.drawText(r, Qt::AlignCenter, p.fontMetrics().elidedText(txt, Qt::ElideRight, static_cast<int>(r.width()) - 4));
    }
    // position de lecture
    const double x = xForSec(c->positionSec());
    p.setPen(QPen(Qt::white, 2));
    p.drawLine(QPointF(x, 0), QPointF(x, height()));
}

void WSectionStrip::mousePressEvent(QMouseEvent* e) {
    if (e->button() == Qt::RightButton) {
        showEditor(e->position().toPoint());
        return;
    }
    if (e->button() == Qt::LeftButton) {
        m_pressSection = sectionAtX(e->position().toPoint().x());
        m_pressPos = e->position().toPoint();
        m_dragging = false;
        m_dropTarget = -1;
    }
}

void WSectionStrip::mouseMoveEvent(QMouseEvent* e) {
    if (m_pressSection < 0) {
        return;
    }
    if (!m_dragging && (e->position().toPoint() - m_pressPos).manhattanLength() > 8) {
        m_dragging = true;
        setCursor(Qt::ClosedHandCursor);
    }
    if (m_dragging) {
        m_dropTarget = sectionAtX(e->position().toPoint().x());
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
        // flip : la section glissee prend la place de la section visee dans l'ordre de lecture
        const int target = sectionAtX(e->position().toPoint().x());
        if (target >= 0 && target != m_pressSection) {
            const int n = static_cast<int>(c->data().sections.size());
            std::vector<int> order = c->data().order;
            if (order.empty()) {
                for (int i = 0; i < n; ++i) {
                    order.push_back(i);
                }
            }
            const auto a = std::find(order.begin(), order.end(), m_pressSection);
            const auto b = std::find(order.begin(), order.end(), target);
            if (a != order.end() && b != order.end()) {
                std::iter_swap(a, b);
                c->setOrder(order);
            }
        }
    } else {
        c->jumpToSection(m_pressSection);
    }
    m_pressSection = -1;
    m_dragging = false;
    m_dropTarget = -1;
    update();
}

void WSectionStrip::showEditor(const QPoint& pos) {
    auto* c = control();
    if (!c || !c->data().valid) {
        return;
    }
    const int idx = sectionAtX(pos.x());
    const double clickSec = secAtX(pos.x());
    QMenu menu(this);
    menu.setStyleSheet(QStringLiteral(
            "QMenu{background:#1d1e23;color:#e9eaee;border:1px solid #3a3b42;}"
            "QMenu::item:selected{background:#2f6bff;}"));
    if (idx >= 0) {
        const auto& s = c->data().sections[static_cast<size_t>(idx)];
        menu.addSection(tr("%1 – %2 temps").arg(QString::fromStdString(s.label)).arg(s.bars * 4));
        QMenu* type = menu.addMenu(tr("Type"));
        for (const char* lbl : kLabels) {
            QAction* a = type->addAction(QString::fromLatin1(lbl));
            connect(a, &QAction::triggered, this, [c, idx, lbl]() {
                mondj::SectionData d = c->data();
                d.sections[static_cast<size_t>(idx)].label = lbl;
                normalize(&d);
                c->applyEdit(d);
            });
        }
        auto moveEnd = [c, idx](int deltaBars) {
            mondj::SectionData d = c->data();
            if (idx + 1 >= static_cast<int>(d.sections.size())) {
                return;
            }
            auto& s = d.sections[static_cast<size_t>(idx)];
            const int bar = d.barAt(s.endSec + 0.02);
            const int nb = bar + deltaBars;
            if (nb < 0 || nb >= static_cast<int>(d.downbeats.size())) {
                return;
            }
            const double t = d.downbeats[static_cast<size_t>(nb)];
            auto& next = d.sections[static_cast<size_t>(idx + 1)];
            if (t <= s.startSec + 0.05 || t >= next.endSec - 0.05) {
                return;
            }
            s.endSec = t;
            next.startSec = t;
            normalize(&d);
            c->applyEdit(d);
        };
        connect(menu.addAction(tr("Allonger d'une mesure (+4 temps)")), &QAction::triggered, this, [moveEnd]() { moveEnd(1); });
        connect(menu.addAction(tr("Raccourcir d'une mesure (-4 temps)")), &QAction::triggered, this, [moveEnd]() { moveEnd(-1); });
        connect(menu.addAction(tr("Couper la section ici")), &QAction::triggered, this, [c, idx, clickSec]() {
            mondj::SectionData d = c->data();
            const double t = nearestDownbeat(d, clickSec);
            auto s = d.sections[static_cast<size_t>(idx)];
            if (t <= s.startSec + 0.05 || t >= s.endSec - 0.05) {
                return;
            }
            mondj::Section second = s;
            s.endSec = t;
            second.startSec = t;
            second.label = s.label == "Break" ? "Buildup" : (s.label == "Drop" ? "Groove" : "Break");
            d.sections[static_cast<size_t>(idx)] = s;
            d.sections.insert(d.sections.begin() + idx + 1, second);
            for (auto& x : d.sections) {
                x.phrases.clear();
            }
            normalize(&d);
            c->applyEdit(d);
        });
        connect(menu.addAction(tr("Supprimer la section")), &QAction::triggered, this, [c, idx]() {
            mondj::SectionData d = c->data();
            if (d.sections.size() < 2) {
                return;
            }
            if (idx > 0) {
                d.sections[static_cast<size_t>(idx - 1)].endSec = d.sections[static_cast<size_t>(idx)].endSec;
            } else {
                d.sections[1].startSec = d.sections[0].startSec;
            }
            d.sections.erase(d.sections.begin() + idx);
            normalize(&d);
            c->applyEdit(d);
        });
    }
    menu.addSeparator();
    connect(menu.addAction(tr("Ici c'est un « 1 » (temps fort)")), &QAction::triggered, this, [c, clickSec]() {
        // le temps clique devient le debut d'une mesure ; tout ce qui suit est recale
        mondj::SectionData d = c->data();
        const int bi = nearestBeatIndex(d, clickSec);
        if (bi < 0) {
            return;
        }
        const double t = d.beats[static_cast<size_t>(bi)];
        if (d.downbeats.empty()) {
            return;
        }
        double prevDown = d.downbeats.front();
        for (double x : d.downbeats) {
            if (x <= t + 0.01) {
                prevDown = x;
            }
        }
        const int pd = nearestBeatIndex(d, prevDown);
        const int shift = ((bi - pd) % 4 + 4) % 4;
        if (shift == 0) {
            return;
        }
        auto moved = [&](double x) {
            if (x < t - 0.02) {
                return x;
            }
            const int k = nearestBeatIndex(d, x) + shift;
            return k < static_cast<int>(d.beats.size()) ? d.beats[static_cast<size_t>(k)] : x;
        };
        std::vector<double> downs;
        for (double x : d.downbeats) {
            if (x < t - 0.02) {
                downs.push_back(x);
            }
        }
        for (size_t k = static_cast<size_t>(bi); k < d.beats.size(); k += 4) {
            downs.push_back(d.beats[k]);
        }
        for (auto& s : d.sections) {
            s.startSec = moved(s.startSec);
            if (&s != &d.sections.back()) {
                s.endSec = moved(s.endSec);
            }
            for (double& ph : s.phrases) {
                ph = moved(ph);
            }
        }
        for (size_t i = 1; i < d.sections.size(); ++i) {
            d.sections[i].startSec = d.sections[i - 1].endSec;
        }
        d.downbeats = downs;
        normalize(&d);
        c->applyEdit(d);
    });
    if (!c->data().order.empty()) {
        connect(menu.addAction(tr("Revenir a l'ordre d'origine (annuler le flip)")), &QAction::triggered, this, [c]() {
            c->setOrder({});
        });
    }
    connect(menu.addAction(tr("Reinitialiser (analyse automatique)")), &QAction::triggered, this, [c]() {
        c->resetToAnalysis();
    });
    menu.exec(mapToGlobal(pos));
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
    QFont f = font();
    f.setPixelSize(std::max(12, height() / 2 - 4));
    p.setFont(f);
    const QRect top(0, 0, width(), height() / 2);
    const QRect bottom(0, height() / 2, width(), height() / 2);
    p.setPen(QColor("#e9eaee"));
    p.drawText(top, Qt::AlignCenter, QStringLiteral("%1/%2").arg(std::max(1, bar)).arg(s.bars));
    p.setPen(colorFor(s.label));
    f.setBold(true);
    p.setFont(f);
    p.drawText(bottom, Qt::AlignCenter, QString::fromStdString(s.label));
}

// ------------------------------------------------------------------ platine
WMondjPlatter::WMondjPlatter(QWidget* pParent, const QString& group)
        : WMondjBase(pParent, group, 33),
          m_pBpm(new ControlProxy(group, QStringLiteral("bpm"), this)),
          m_pRatio(new ControlProxy(group, QStringLiteral("rate_ratio"), this)) {
}

void WMondjPlatter::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const bool deckB = m_group.contains(QLatin1Char('2')) || m_group.contains(QLatin1Char('4'));
    const QColor ring = deckB ? QColor("#22c3b5") : QColor("#8b6cf6");
    const int side = std::min(width(), height()) - 8;
    const QRectF outer((width() - side) / 2.0, (height() - side) / 2.0, side, side);
    QColor glow = ring;
    glow.setAlpha(60);
    p.setPen(QPen(glow, 6));
    p.setBrush(QColor("#0b0b0e"));
    p.drawEllipse(outer);
    p.setPen(QPen(ring, 3));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(outer.adjusted(2, 2, -2, -2));
    auto* c = control();
    const double pos = c ? c->positionSec() : 0.0;
    // repere qui tourne a 33 tours/min
    p.save();
    p.translate(outer.center());
    p.rotate(std::fmod(pos * 200.0, 360.0));
    p.setPen(Qt::NoPen);
    p.setBrush(ring);
    p.drawRoundedRect(QRectF(-4, -side / 2.0 + 2, 8, side * 0.15), 3, 3);
    p.restore();
    const QRectF inner = outer.adjusted(side * 0.17, side * 0.17, -side * 0.17, -side * 0.17);
    p.setBrush(QColor("#26272c"));
    p.drawEllipse(inner);
    const double bpm = m_pBpm->get();
    const double pitch = (m_pRatio->get() - 1.0) * 100.0;
    QString phrase, reste;
    QColor phraseCol("#a4a7b0");
    if (c && c->data().valid) {
        const auto& d = c->data();
        const int si = d.sectionAt(pos);
        if (si >= 0) {
            const auto& s = d.sections[static_cast<size_t>(si)];
            phrase = QString::fromStdString(s.label);
            phraseCol = colorFor(s.label);
            const int left = d.barAt(s.endSec - 0.01) - d.barAt(pos);
            reste = QStringLiteral("-%1").arg(std::max(0, left + 1));
        }
    }
    const double h = inner.height();
    QFont f = font();
    auto line = [&](const QString& t, double y, int px, bool bold, const QColor& col) {
        f.setPixelSize(px);
        f.setBold(bold);
        p.setFont(f);
        p.setPen(col);
        p.drawText(QRectF(inner.left(), inner.top() + y * h, inner.width(), h * 0.25), Qt::AlignCenter, t);
    };
    line((pitch >= 0 ? QStringLiteral("+") : QString()) + QString::number(pitch, 'f', 1) + QStringLiteral(" %"), 0.08, static_cast<int>(h * 0.11), false, QColor("#a4a7b0"));
    line(bpm > 0 ? QString::number(bpm, 'f', 1) : QStringLiteral("—"), 0.28, static_cast<int>(h * 0.19), true, QColor("#e9eaee"));
    line(phrase, 0.50, static_cast<int>(h * 0.13), true, phraseCol);
    line(reste, 0.68, static_cast<int>(h * 0.16), false, QColor("#e9eaee"));
}

// ------------------------------------------------------------------ pads de sections
WSectionPad::WSectionPad(QWidget* pParent, const QString& group, int index)
        : WMondjBase(pParent, group, 250),
          m_index(index) {
}

void WSectionPad::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), QColor("#1a1b1f"));
    auto* c = control();
    QString name = QStringLiteral("—");
    QColor col("#3a3b42");
    bool current = false;
    if (c && c->data().valid) {
        const auto pads = c->data().smartPads();
        const int si = pads[static_cast<size_t>(m_index)];
        if (si >= 0) {
            const auto& s = c->data().sections[static_cast<size_t>(si)];
            name = QString::fromStdString(s.label);
            col = colorFor(s.label);
            current = c->data().sectionAt(c->positionSec()) == si;
        }
    }
    if (current) {
        p.fillRect(rect(), QColor("#26272c"));
    }
    QFont f = font();
    f.setPixelSize(14);
    p.setFont(f);
    p.setPen(QColor("#c9ccd3"));
    p.drawText(rect().adjusted(10, 6, -6, -6), Qt::AlignLeft | Qt::AlignTop, name);
    QPainterPath tri;
    const QPointF o(10, height() - 22);
    tri.moveTo(o);
    tri.lineTo(o + QPointF(12, 6.5));
    tri.lineTo(o + QPointF(0, 13));
    tri.closeSubpath();
    p.setPen(QPen(col, 1.6));
    p.setBrush(current ? QBrush(col) : QBrush(Qt::NoBrush));
    p.drawPath(tri);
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
