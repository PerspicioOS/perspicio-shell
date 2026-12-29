// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "ui/glyphprovider.h"
#include "ui/iconprovider.h"
#include "apps/appcatalog.h"
#include <QTemporaryDir>
#include <QImage>
#include <QSignalSpy>

#include <QDirIterator>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQmlExtensionPlugin>
#include <QQuickItem>
#include <QQuickView>
#include <QQuickStyle>
#include <QRegularExpression>
#include <QTest>

#include <memory>

using namespace Qt::StringLiterals;

Q_IMPORT_QML_PLUGIN(PerspicioShellPlugin)

// Todos os arquivos da interface compilam com a Perspicio.UI e o layer-shell instalados
class TestQml : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase() { QQuickStyle::setStyle(u"Basic"_s); }

    void everyFileCompiles_data()
    {
        QTest::addColumn<QString>("path");
        QDirIterator files(u":/qt/qml/PerspicioShell"_s, {u"*.qml"_s}, QDir::Files, QDirIterator::Subdirectories);
        while (files.hasNext()) {
            const QString path = files.next();
            QTest::newRow(qPrintable(path.section(u'/', -1))) << path;
        }
    }
    void everyFileCompiles()
    {
        QFETCH(QString, path);
        QQmlEngine engine;
        const QQmlComponent component(&engine, QUrl(u"qrc"_s + path));
        if (path.endsWith("Panels.qml"_L1))
            QSKIP("singleton: só pode ser usado pelo módulo");
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    }

    void everyGlyphExists()
    {
        // Nomes citados no QML: icon: "x", name: "x" num Glyph, e as escolhas "a" : "b"
        static const QRegularExpression use(u"\\bicon: \"([a-z0-9-]+)\""_s);
        QDirIterator files(u":/qt/qml/PerspicioShell"_s, {u"*.qml"_s}, QDir::Files, QDirIterator::Subdirectories);
        int found = 0;
        while (files.hasNext()) {
            QFile file(files.next());
            QVERIFY(file.open(QIODevice::ReadOnly));
            const QString text = QString::fromUtf8(file.readAll());
            for (const QRegularExpressionMatch &match : use.globalMatch(text)) {
                ++found;
                QVERIFY2(GlyphProvider::has(match.captured(1)), qPrintable(match.captured(1)));
            }
        }
        QVERIFY(found > 8);
        for (const char *name : {"wifi-1", "wifi-2", "wifi-3", "wifi-none", "wifi-off", "wired", "wired-off", "volume-0",
                                 "volume-1", "volume-2", "volume-muted", "bell-off", "lock", "check"})
            QVERIFY2(GlyphProvider::has(QString::fromLatin1(name)), name);
    }

    void glyphsAreDrawn()
    {
        GlyphProvider provider;
        const auto pixels = [&provider](const QString &id) {
            const QImage image = provider.requestImage(id, nullptr, {24, 24}).convertToFormat(QImage::Format_ARGB32);
            int count = 0;
            for (int y = 0; y < image.height(); ++y) {
                for (int x = 0; x < image.width(); ++x)
                    count += qAlpha(image.pixel(x, y)) > 128;
            }
            return count;
        };
        QVERIFY(pixels(u"apps/ffffff"_s) > 50);
        QVERIFY(pixels(u"battery-90/ffffff"_s) > pixels(u"battery-20/ffffff"_s));
        QCOMPARE(pixels(u"nao-existe/ffffff"_s), 0);
    }

    void osdReusesWindowAndExpires()
    {
        QQmlEngine engine;
        engine.addImageProvider(u"glyph"_s, new GlyphProvider);
        QQmlComponent component(&engine, QUrl(u"qrc:/qt/qml/PerspicioShell/qml/OnScreenDisplay.qml"_s));
        const std::unique_ptr<QObject> osd(component.create());
        QVERIFY2(osd, qPrintable(component.errorString()));
        const auto show = [&osd](const QString &kind, int percent, bool muted) {
            return QMetaObject::invokeMethod(osd.get(), "show",
                Q_ARG(QVariant, kind), Q_ARG(QVariant, percent), Q_ARG(QVariant, muted));
        };
        QVERIFY(show(u"volume"_s, 45, false));
        QObject *first = osd->property("window").value<QObject *>();
        QVERIFY(first);
        QVERIFY(first->property("visible").toBool());
        QVERIFY(show(u"brightness"_s, 60, false));
        QCOMPARE(osd->property("window").value<QObject *>(), first);
        QCOMPARE(first->property("percent").toInt(), 60);
        QTRY_VERIFY_WITH_TIMEOUT(!osd->property("window").value<QObject *>(), 3000);
    }

    void desktopMenuRespondsToMouse()
    {
        QQmlEngine engine;
        QQmlComponent component(&engine, QUrl(u"qrc:/qt/qml/PerspicioShell/qml/Backdrop.qml"_s));
        const std::unique_ptr<QObject> window(component.create());
        QVERIFY2(window, qPrintable(component.errorString()));
        auto *backdrop = qobject_cast<QQuickWindow *>(window.get());
        QVERIFY(backdrop);
        backdrop->setGeometry(0, 0, 800, 600);
        backdrop->show();
        QVERIFY(QTest::qWaitForWindowExposed(backdrop));
        auto *menu = backdrop->findChild<QObject *>(u"desktopMenu"_s);
        QVERIFY(menu);
        QTest::mouseClick(backdrop, Qt::RightButton, {}, {300, 250});
        QTRY_VERIFY(menu->property("visible").toBool());
        QTest::mouseClick(backdrop, Qt::LeftButton, {}, {30, 30});
        QTRY_VERIFY(!menu->property("visible").toBool());
    }

    // A barra de verdade, com cliques de mouse: cada botão abre o próprio painel e só ele
    void topBarButtonsAnswerTheMouse()
    {
        QQmlEngine engine;
        engine.addImageProvider(u"glyph"_s, new GlyphProvider);
        QQmlComponent probe(&engine);
        probe.setData("import QtQml\nimport PerspicioShell\nQtObject { property string current: Panels.current }", {});
        const std::unique_ptr<QObject> panels(probe.create());
        QVERIFY2(panels, qPrintable(probe.errorString()));
        QQmlComponent component(&engine, QUrl(u"qrc:/qt/qml/PerspicioShell/qml/TopBar.qml"_s));
        const std::unique_ptr<QObject> created(component.create());
        auto *bar = qobject_cast<QQuickWindow *>(created.get());
        QVERIFY2(bar, qPrintable(component.errorString()));
        bar->setGeometry(0, 0, 800, 28);
        bar->show();
        QVERIFY(QTest::qWaitForWindowExposed(bar));

        QStringList found;
        const auto current = [&panels] { return panels->property("current").toString(); };
        const auto center = [](QQuickItem *item) { return item->mapToScene({item->width() / 2, item->height() / 2}).toPoint(); };
        QList<QQuickItem *> buttons;
        const auto collect = [&buttons](auto &&self, QQuickItem *parent) -> void {
            for (QQuickItem *child : parent->childItems()) {
                if (child->property("badge").isValid() && child->property("iconSize").isValid())
                    buttons.append(child);
                self(self, child);
            }
        };
        collect(collect, bar->contentItem());
        for (QQuickItem *button : std::as_const(buttons))
            button->setVisible(true);    // rede, som e brilho ficam ocultos sem os serviços deles
        QCoreApplication::processEvents();
        QTest::qWait(50);
        for (QQuickItem *button : std::as_const(buttons)) {
            const QString name = button->property("name").toString();
            found.append(name);
            QTest::mouseClick(bar, Qt::LeftButton, {}, center(button));
            QCOMPARE(current(), name);
            QVERIFY(button->property("open").toBool());
            QTest::mouseClick(bar, Qt::LeftButton, {}, center(button));
            QCOMPARE(current(), QString());    // o segundo clique fecha
            QTest::mouseClick(bar, Qt::LeftButton, {}, center(button));    // fica aberto: o próximo botão troca o painel
        }
        QCOMPARE(found, (QStringList{u"launcher"_s, u"network"_s, u"sound"_s, u"brightness"_s, u"power"_s, u"notifications"_s, u"calendar"_s}));
        QCOMPARE(current(), u"calendar"_s);
        QTest::mouseClick(bar, Qt::LeftButton, {}, {300, 14});
        QCOMPARE(current(), QString());    // a parte vazia da barra continua fechando
    }

    // Só o ícone; aberto, uma bolinha branca centralizada embaixo; nenhum quadrado atrás do aplicativo em uso
    void dockShowsOnlyIconAndDot()
    {
        QQmlEngine engine;
        QQmlComponent theme(&engine);
        theme.setData("import QtQml\nimport Perspicio.UI\nQtObject { property bool isDark: Theme.dark; Component.onCompleted: Theme.scheme = 'dark' }", {});
        const std::unique_ptr<QObject> scheme(theme.create());
        QVERIFY2(scheme && scheme->property("isDark").toBool(), qPrintable(theme.errorString()));
        QQuickView view(&engine, nullptr);
        view.setColor(Qt::gray);
        view.setInitialProperties({{u"index"_s, 0}, {u"appId"_s, u"x"_s}, {u"name"_s, u"Nome do aplicativo"_s}, {u"iconName"_s, QString()},
                                   {u"pinned"_s, true}, {u"canPin"_s, true}, {u"windows"_s, 0}, {u"active"_s, false}, {u"attention"_s, false}});
        view.setSource(QUrl(u"qrc:/qt/qml/PerspicioShell/qml/controls/DockItem.qml"_s));
        QVERIFY(view.rootObject());
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QQuickItem *item = view.rootObject();
        QCOMPARE(item->width(), 44.0);
        const QImage closed = view.grabWindow().convertToFormat(QImage::Format_RGB32);
        const auto changed = [&] {
            const QImage now = view.grabWindow().convertToFormat(QImage::Format_RGB32);
            QRect area;
            for (int y = 0; y < now.height(); ++y) {
                for (int x = 0; x < now.width(); ++x) {
                    if (now.pixel(x, y) != closed.pixel(x, y))
                        area |= QRect(x, y, 1, 1);
                }
            }
            return area;
        };
        QVERIFY(changed().isNull());
        item->setProperty("windows", 1);
        const QRect dot = changed();
        QVERIFY2(dot.width() >= 3 && dot.width() <= 6 && dot.height() <= 6, qPrintable(u"%1x%2"_s.arg(dot.width()).arg(dot.height())));
        QVERIFY(qAbs(dot.x() + dot.width() / 2.0 - 22) <= 0.5 && dot.y() > 33);
        const QColor middle(view.grabWindow().pixel(dot.center()));
        QVERIFY2(middle.red() > 245 && middle.green() > 245 && middle.blue() > 245, qPrintable(middle.name()));
        item->setProperty("active", true);
        QCOMPARE(changed(), dot);    // em uso não muda nada além da bolinha
        item->setProperty("windows", 0);
        item->setProperty("active", false);
        QVERIFY(changed().isNull());
    }
    void iconLoadsAndRefreshesInQml()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(u"test icon.png"_s);
        QImage image(26, 26, QImage::Format_RGB32);
        image.fill(Qt::red);
        QVERIFY(image.save(path));
        QQmlEngine engine;
        engine.addImageProvider(u"appicon"_s, new IconProvider);
        QQmlComponent component(&engine, QUrl(u"qrc:/qt/qml/PerspicioShell/qml/controls/AppIcon.qml"_s));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        std::unique_ptr<QObject> item(component.createWithInitialProperties({{u"name"_s, path}}));
        QVERIFY2(item, qPrintable(component.errorString()));
        QTRY_COMPARE(item->property("status").toInt(), 1); // Image.Ready
        QVERIFY(!item->property("cache").toBool());
        const QUrl before = item->property("source").toUrl();
        QVERIFY(before.toString().contains(u"?generation="_s));
        emit AppCatalog::instance()->changed();
        QTRY_VERIFY(item->property("source").toUrl() != before);
        QTRY_COMPARE(item->property("status").toInt(), 1);
    }

};

QTEST_MAIN(TestQml)
#include "tst_qml.moc"
