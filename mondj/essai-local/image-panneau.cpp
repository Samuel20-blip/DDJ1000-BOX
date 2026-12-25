#include <gtest/gtest.h>
#include <QFile>
#include <QApplication>
#include <QTranslator>
#include <QStyleFactory>
#include <QTest>
#include "preferences/dialog/dlgprefstems.h"
#include "mondj/stemmanager.h"
#include "test/mixxxtest.h"
#include <QPalette>
#include <QStyle>
#include <QDialog>
#include <QVBoxLayout>
namespace {
QPalette mondjPalette() {
    QPalette palette = QApplication::palette();
    const QColor text(0xe9, 0xea, 0xee);
    const QColor dim(0x6b, 0x6e, 0x77);
    palette.setColor(QPalette::Window, QColor(0x14, 0x14, 0x17));
    palette.setColor(QPalette::WindowText, text);
    palette.setColor(QPalette::Base, QColor(0x17, 0x18, 0x1b));
    palette.setColor(QPalette::AlternateBase, QColor(0x1b, 0x1c, 0x20));
    palette.setColor(QPalette::Text, text);
    palette.setColor(QPalette::Button, QColor(0x26, 0x27, 0x2c));
    palette.setColor(QPalette::ButtonText, text);
    palette.setColor(QPalette::PlaceholderText, QColor(0x8b, 0x8e, 0x97));
    palette.setColor(QPalette::ToolTipBase, QColor(0x1d, 0x1e, 0x23));
    palette.setColor(QPalette::ToolTipText, text);
    palette.setColor(QPalette::Highlight, QColor(0x2f, 0x6b, 0xff));
    palette.setColor(QPalette::HighlightedText, Qt::white);
    palette.setColor(QPalette::Link, QColor(0x7e, 0xa6, 0xff));
    palette.setColor(QPalette::LinkVisited, QColor(0x7e, 0xa6, 0xff));
    palette.setColor(QPalette::Disabled, QPalette::WindowText, dim);
    palette.setColor(QPalette::Disabled, QPalette::Text, dim);
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, dim);
    return palette;
}
}
class PrefT : public MixxxTest {};
TEST_F(PrefT, Image) {
    QTranslator t; ASSERT_TRUE(t.load("/home/claude/ddj1000-box/res/translations/mixxx_fr.qm")); qApp->installTranslator(&t);
    QApplication::setStyle(QStyleFactory::create("Fusion"));
    if (qEnvironmentVariableIsSet("QSSF")) { QFile f(qEnvironmentVariable("QSSF")); f.open(QIODevice::ReadOnly); qApp->setStyleSheet(QString::fromUtf8(f.readAll())); }
    config()->setValue(ConfigKey("[MonDJStems]", "python"), QString("/tmp/vt/bin/python")); qputenv("MONDJ_STEMS_ESSAI","1");
    config()->setValue(ConfigKey("[MonDJStems]", "folder"), QString("/tmp/ps")); config()->setValue(ConfigKey("[MonDJStems]", "speed"), 3.5);
    auto m = [] { return QList<EngineDeck*>{}; };
    mondj::StemManager::create(config(), m);
    QDialog w; w.setPalette(mondjPalette()); QFile q("/home/claude/ddj1000-box/res/mondj/preferences.qss"); ASSERT_TRUE(q.open(QIODevice::ReadOnly)); w.setStyleSheet(QString::fromUtf8(q.readAll())); QVBoxLayout l(&w); DlgPrefStems d(&w, config()); l.addWidget(&d); w.resize(760,640); w.show(); 
    for (int i=0;i<400 && mondj::StemManager::instance()->engineState()!=mondj::StemManager::Engine::Ready;++i) QTest::qWait(50);
    QTest::qWait(200); w.grab().save("/tmp/b/pref.png");
    d.slotResetToDefaults(); d.slotApply();
    EXPECT_TRUE(mondj::StemManager::settings(config()).folder.endsWith("DDJ-1000BOX/Stems"));
    mondj::StemManager::destroy();
}
