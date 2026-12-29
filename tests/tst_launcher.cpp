// SPDX-License-Identifier: MIT
// Testes de interação e ciclo de vida da superfície de lançamento (sem Wayland).
#include "apps/appcatalog.h"
#include "apps/launchermodel.h"
#include "core/settings.h"
#include "ui/glyphprovider.h"
#include "ui/iconprovider.h"
#include "windows/dockmodel.h"
#include <KService>
#include <KSycoca>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QGuiApplication>
#include <QIcon>
#include <QImage>
#include <QPointer>
#include <QPixmapCache>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQmlExtensionPlugin>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QScreen>
#include <QSignalSpy>
#include <QTest>
#include <QTextStream>
#include <QtMath>
#include <algorithm>
#include <memory>
#include <malloc.h>

using namespace Qt::StringLiterals;
Q_IMPORT_QML_PLUGIN(PerspicioShellPlugin)

namespace {
QPoint center(QQuickItem *item)
{
    return item->mapToScene({item->width() / 2, item->height() / 2}).toPoint();
}

qint64 pssKiB()
{
    QFile file(u"/proc/self/smaps_rollup"_s);
    if (!file.open(QIODevice::ReadOnly)) return -1;
    for (const QByteArray &line : file.readAll().split('\n'))
        if (line.startsWith("Pss:"))
            return line.simplified().split(' ').value(1).toLongLong();
    return -1;
}
}

class TestLauncher : public QObject
{
    Q_OBJECT
    std::unique_ptr<QQmlEngine> engine;
    std::unique_ptr<QObject> panel;
    std::unique_ptr<QObject> probe;
    QString marker;

    QQuickWindow *window() const
    {
        return qobject_cast<QQuickWindow *>(panel->property("window").value<QObject *>());
    }
    void toggle()
    {
        QVERIFY(QMetaObject::invokeMethod(probe.get(), "toggleLauncher"));
    }
    QQuickItem *item(const QString &name) const
    {
        return window() ? window()->findChild<QQuickItem *>(name) : nullptr;
    }

    // O GridView adia parte da atualização dos delegates até o polish.
    // Não enviamos eventos a um delegate antigo ou fora da área visível.
    void waitForCell(QQuickItem *grid, const QString &id)
    {
        QVERIFY(QMetaObject::invokeMethod(grid, "forceLayout"));
        const auto currentCell = [grid] {
            return grid->property("currentItem").value<QQuickItem *>();
        };
        QTRY_VERIFY(currentCell() && currentCell()->isVisible()
                    && currentCell()->property("appId").toString() == id
                    && currentCell()->width() > 0 && currentCell()->height() > 0
                    && grid->contains(grid->mapFromScene(center(currentCell()))));
    }

private slots:
    void initTestCase()
    {
        QQuickStyle::setStyle(u"Basic"_s);
        QPixmapCache::setCacheLimit(2048);
        const QString root = qEnvironmentVariable("TEST_SYSTEM_DATA");
        QVERIFY(!root.isEmpty());
        qputenv("XDG_DATA_DIRS", root.toUtf8());
        marker = root + u"/launcher-marker"_s;
        const QString menus = qEnvironmentVariable("XDG_CONFIG_DIRS") + u"/menus"_s;
        QVERIFY(QDir().mkpath(menus));
        QFile menu(menus + u"/applications.menu"_s);
        QVERIFY(menu.open(QIODevice::WriteOnly));
        menu.write("<!DOCTYPE Menu PUBLIC \"-//freedesktop//DTD Menu 1.0//EN\" \"http://www.freedesktop.org/standards/menu-spec/1.0/menu.dtd\">"
                   "<Menu><Name>Applications</Name><DefaultAppDirs/><Include><All/></Include></Menu>");
        menu.close();
        QVERIFY(QDir().mkpath(root + u"/applications"_s));
        for (int i = 0; i < 1000; ++i) {
            const QString number = QString::number(i).rightJustified(4, u'0');
            QFile entry(root + u"/applications/launcher-%1.desktop"_s.arg(number));
            QVERIFY(entry.open(QIODevice::WriteOnly));
            const auto name = i == 999 ? u"Zebra Música"_s : u"Aplicativo %1"_s.arg(number);
            const auto exec = i == 999 ? u"/usr/bin/touch "_s + marker : u"/usr/bin/true"_s;
            entry.write(("[Desktop Entry]\nType=Application\nName=" + name
                         + u"\nExec="_s + exec + u"\nIcon=application-x-executable\n"_s).toUtf8());
        }
        QFile hidden(root + u"/applications/launcher-hidden.desktop"_s);
        QVERIFY(hidden.open(QIODevice::WriteOnly));
        hidden.write("[Desktop Entry]\nType=Application\nName=Oculto\nNoDisplay=true\nExec=/usr/bin/true\n");
        hidden.close();
        KSycoca::self()->ensureCacheValid();
        QCOMPARE(AppCatalog::instance()->all().size(), 1000);

        // Teste usa um tema local se disponível; a shell real segue a preferência da sessão.
        if (QFile::exists(u"/usr/share/icons/Adwaita/index.theme"_s)) {
            QIcon::setThemeSearchPaths({u"/usr/share/icons"_s});
            QIcon::setThemeName(u"Adwaita"_s);
        }
        engine = std::make_unique<QQmlEngine>();
        engine->addImageProvider(u"glyph"_s, new GlyphProvider);
        engine->addImageProvider(u"appicon"_s, new IconProvider);
        QQmlComponent control(engine.get());
        control.setData(R"(
            import QtQuick
            import Perspicio.UI
            import PerspicioShell
            QtObject {
                property string current: Panels.current
                property string scheme: "dark"
                onSchemeChanged: Theme.scheme = scheme
                Component.onCompleted: Theme.scheme = scheme
                function toggleLauncher() { Panels.toggle("launcher", Application.screens[0]) }
                function closePanel() { Panels.close() }
            })", {});
        probe.reset(control.create());
        QVERIFY2(probe, qPrintable(control.errorString()));
        QQmlComponent loader(engine.get(), QUrl(u"qrc:/qt/qml/PerspicioShell/qml/PanelLoader.qml"_s));
        panel.reset(loader.create());
        QVERIFY2(panel, qPrintable(loader.errorString()));
        QVERIFY(!window());
    }

    void cleanup()
    {
        if (window()) {
            QVERIFY(QMetaObject::invokeMethod(probe.get(), "closePanel"));
            QTRY_VERIFY(!window());
        }
    }

    void layoutAndVirtualization_data()
    {
        QTest::addColumn<QSize>("size");
        QTest::addColumn<QString>("scheme");
        QTest::newRow("compact-light") << QSize(640, 480) << u"light"_s;
        QTest::newRow("laptop-dark") << QSize(1366, 768) << u"dark"_s;
        QTest::newRow("fullhd-light") << QSize(1920, 1080) << u"light"_s;
        QTest::newRow("qhd-dark") << QSize(2560, 1440) << u"dark"_s;
    }
    void layoutAndVirtualization()
    {
        QFETCH(QSize, size);
        QFETCH(QString, scheme);
        probe->setProperty("scheme", scheme);
        toggle();
        QTRY_VERIFY(window());
        auto *w = window();
        QVERIFY(QTest::qWaitForWindowExposed(w));
        QCOMPARE(w->size(), QGuiApplication::primaryScreen()->size());
        w->resize(size);
        QTRY_COMPARE(w->size(), size);
        QTRY_COMPARE(w->contentItem()->size(), QSizeF(size));
        auto *grid = item(u"launcherGrid"_s);
        auto *search = item(u"launcherSearch"_s);
        auto *dismiss = item(u"launcherClose"_s);
        QVERIFY(grid && search && dismiss);
        QCOMPARE(grid->property("count").toInt(), 1000);
        const int cols = w->property("columns").toInt();
        QVERIFY(cols >= 4 && cols <= 13);
        QTRY_VERIFY(grid->property("contentHeight").toReal() > grid->height());
        QVERIFY(search->x() + search->width() <= dismiss->x());
        for (auto *child : {grid, search, dismiss}) {
            const QPointF origin = child->mapToScene({0, 0});
            QVERIFY(origin.x() >= 0 && origin.y() >= 0);
            QVERIFY2(origin.x() + child->width() <= w->width() + 0.01, qPrintable(u"%1: x=%2 width=%3 window=%4"_s.arg(child->objectName()).arg(origin.x()).arg(child->width()).arg(w->width())));
            QVERIFY2(origin.y() + child->height() <= w->height() + 0.01, qPrintable(u"%1: y=%2 height=%3 window=%4"_s.arg(child->objectName()).arg(origin.y()).arg(child->height()).arg(w->height())));
        }
        auto *content = grid->property("contentItem").value<QQuickItem *>();
        QVERIFY(content);
        const auto delegates = [&] {
            int result = 0;
            for (auto *child : content->childItems())
                result += child->objectName() == u"launcherCell"_s;
            return result;
        };
        // No máximo as linhas visíveis, uma parcial e o item corrente.
        const int limit = (qCeil(grid->height() / grid->property("cellHeight").toReal()) + 2) * cols + 2;
        QTRY_VERIFY(delegates() > 0 && delegates() <= limit);
        QVERIFY(QMetaObject::invokeMethod(grid, "positionViewAtEnd"));
        QTRY_VERIFY(grid->property("contentY").toReal() > 0);
        QTRY_VERIFY(delegates() > 0 && delegates() <= limit);
        QQuickItem *last = nullptr;
        QVERIFY(QMetaObject::invokeMethod(grid, "itemAtIndex", Q_RETURN_ARG(QQuickItem *, last), Q_ARG(int, 999)));
        QVERIFY(last);
        QCOMPARE(last->property("name").toString(), u"Zebra Música"_s);
        QVERIFY(QMetaObject::invokeMethod(grid, "positionViewAtBeginning"));
        QTRY_COMPARE(grid->property("contentY").toReal(), grid->property("originY").toReal());
        // Opcional para inspeção de layout offscreen, nunca ativo na shell instalada.
        if (const auto preview = qEnvironmentVariable("SHELL_TEST_PREVIEW"); !preview.isEmpty())
            QVERIFY(w->grabWindow().save(preview + u"/"_s + QString::number(size.width()) + u"-"_s + scheme + u".png"_s));
        QTest::mouseClick(w, Qt::LeftButton, {}, center(dismiss));
        QTRY_VERIFY(!window());
    }

    void dragScroll()
    {
        toggle();
        QTRY_VERIFY(window());
        auto *w = window();
        QVERIFY(QTest::qWaitForWindowExposed(w));
        auto *grid = item(u"launcherGrid"_s);
        QVERIFY(grid);
        QTRY_VERIFY(grid->property("currentItem").value<QQuickItem *>());
        const QPoint start = grid->mapToScene({grid->width() / 2, grid->height() - 30}).toPoint();
        const QPoint end = grid->mapToScene({grid->width() / 2, 35}).toPoint();
        QTest::mousePress(w, Qt::LeftButton, {}, start);
        for (int i = 1; i <= 6; ++i) QTest::mouseMove(w, start + (end - start) * i / 6, 15);
        QTest::mouseRelease(w, Qt::LeftButton, {}, end);
        QVERIFY(window());
        QTRY_VERIFY(grid->property("contentY").toReal() > grid->property("originY").toReal());
    }

    void keyboardAndSearch()
    {
        toggle();
        QTRY_VERIFY(window());
        auto *w = window();
        QVERIFY(QTest::qWaitForWindowExposed(w));
        QTRY_VERIFY(w->isActive());
        auto *grid = item(u"launcherGrid"_s);
        auto *search = item(u"launcherSearch"_s);
        QVERIFY(grid && search);
        QTRY_VERIFY(search->hasActiveFocus());
        const int cols = w->property("columns").toInt();
        QCOMPARE(grid->property("currentIndex").toInt(), 0);
        QTest::keyClick(w, Qt::Key_Down);
        QCOMPARE(grid->property("currentIndex").toInt(), cols);
        QTest::keyClick(w, Qt::Key_Right);
        QCOMPARE(grid->property("currentIndex").toInt(), cols + 1);
        QTest::keyClick(w, Qt::Key_Tab);
        QCOMPARE(grid->property("currentIndex").toInt(), cols + 2);
        QTest::keyClick(w, Qt::Key_Backtab, Qt::ShiftModifier);
        QCOMPARE(grid->property("currentIndex").toInt(), cols + 1);
        QTest::keyClick(w, Qt::Key_PageDown);
        QCOMPARE(grid->property("currentIndex").toInt(), cols + 1 + w->property("pageStep").toInt());
        for (const char c : QByteArray("musica")) QTest::keyClick(w, c);
        QTRY_COMPARE(grid->property("count").toInt(), 1);
        QCOMPARE(grid->property("currentIndex").toInt(), 0);
        QCOMPARE(search->property("text").toString(), u"musica"_s);
        QTest::keyClick(w, Qt::Key_Left); // cursor, não a seleção
        QCOMPARE(search->property("cursorPosition").toInt(), 5);
        QTest::keyClick(w, Qt::Key_Escape);
        QCOMPARE(search->property("text").toString(), QString());
        QTRY_COMPARE(grid->property("count").toInt(), 1000);
        search->setProperty("text", u"não existe"_s);
        QTRY_COMPARE(grid->property("count").toInt(), 0);
        QCOMPARE(grid->property("currentIndex").toInt(), -1);
        QVERIFY(item(u"launcherEmpty"_s)->isVisible());
        QTest::keyClick(w, Qt::Key_Return);
        QVERIFY(window()); // Nenhum resultado não lança nem fecha
        QTest::keyClick(w, Qt::Key_Escape);
        QTRY_COMPARE(grid->property("count").toInt(), 1000);
        QTest::keyClick(w, Qt::Key_Escape);
        QTRY_VERIFY(!window());
    }

    void contextMenuAndPin()
    {
        toggle();
        QTRY_VERIFY(window());
        auto *w = window();
        QVERIFY(QTest::qWaitForWindowExposed(w));
        auto *grid = item(u"launcherGrid"_s);
        auto *search = item(u"launcherSearch"_s);
        QVERIFY(grid && search);
        search->setProperty("text", u"musica"_s);
        QTRY_COMPARE(grid->property("count").toInt(), 1);
        waitForCell(grid, u"launcher-0999.desktop"_s);
        auto *cell = grid->property("currentItem").value<QQuickItem *>();
        QVERIFY(cell);
        const QString id = cell->property("appId").toString();
        QCOMPARE(id, u"launcher-0999.desktop"_s);
        auto *menu = w->findChild<QObject *>(u"launcherMenu"_s);
        QVERIFY(menu);
        QTest::mouseClick(w, Qt::RightButton, {}, center(cell));
        QTRY_VERIFY(menu->property("opened").toBool());
        QCOMPARE(menu->property("appId").toString(), id);
        QVERIFY(!menu->property("pinned").toBool());
        // O menu guarda o ID, não o índice que pode mudar com o filtro.
        search->setProperty("text", u"aplicativo 0000"_s);
        QTRY_COMPARE(grid->property("count").toInt(), 1);
        waitForCell(grid, u"launcher-0000.desktop"_s);
        QCOMPARE(menu->property("appId").toString(), id);
        QQuickItem *pin = nullptr;
        QVERIFY(QMetaObject::invokeMethod(menu, "itemAt", Q_RETURN_ARG(QQuickItem *, pin), Q_ARG(int, 1)));
        QVERIFY(pin);
        QQuickItem *openItem = nullptr;
        QVERIFY(QMetaObject::invokeMethod(menu, "itemAt", Q_RETURN_ARG(QQuickItem *, openItem), Q_ARG(int, 0)));
        QVERIFY(openItem);
        QTRY_VERIFY(pin->isVisible() && pin->width() > 0 && pin->height() > 0);
        QTRY_VERIFY(openItem->isVisible() && openItem->height() > 0
                    && center(pin).y() > center(openItem).y());
        QVERIFY(w->contentItem()->contains(w->contentItem()->mapFromScene(center(pin))));
        auto *menuContent = menu->property("contentItem").value<QQuickItem *>();
        QVERIFY(menuContent);
        QTRY_VERIFY(menuContent->contains(menuContent->mapFromScene(center(pin))));
        QTest::mouseMove(w, center(pin));
        QTest::mouseClick(w, Qt::LeftButton, {}, center(pin));
        QTRY_VERIFY(!menu->property("visible").toBool());
        QVERIFY(DockModel::instance()->isPinned(id));
        QVERIFY(!DockModel::instance()->isPinned(u"launcher-0000.desktop"_s));
        QTRY_VERIFY(search->hasActiveFocus());
        search->setProperty("text", u"musica"_s);
        waitForCell(grid, u"launcher-0999.desktop"_s);
        cell = grid->property("currentItem").value<QQuickItem *>();
        QVERIFY(cell);
        QTest::mouseClick(w, Qt::RightButton, {}, center(cell));
        QTRY_VERIFY(menu->property("opened").toBool());
        QVERIFY(menu->property("pinned").toBool());
        QTest::keyClick(w, Qt::Key_Escape);
        QTRY_VERIFY(!menu->property("visible").toBool());
        QVERIFY(window());
        DockModel::instance()->setPinned(id, false);
    }

    void launchAndRelease_data()
    {
        QTest::addColumn<QString>("method");
        QTest::newRow("keyboard") << u"keyboard"_s;
        QTest::newRow("pointer") << u"pointer"_s;
        QTest::newRow("menu") << u"menu"_s;
    }
    void launchAndRelease()
    {
        QFETCH(QString, method);
        QFile::remove(marker);
        toggle();
        QTRY_VERIFY(window());
        auto *w = window();
        QPointer<QQuickWindow> old(w);
        QVERIFY(QTest::qWaitForWindowExposed(w));
        auto *grid = item(u"launcherGrid"_s);
        auto *search = item(u"launcherSearch"_s);
        QVERIFY(grid && search);
        search->setProperty("text", u"musica"_s);
        QTRY_COMPARE(grid->property("count").toInt(), 1);
        waitForCell(grid, u"launcher-0999.desktop"_s);
        auto *cell = grid->property("currentItem").value<QQuickItem *>();
        QVERIFY(cell);
        QCOMPARE(cell->property("appId").toString(), u"launcher-0999.desktop"_s);
        if (method == u"keyboard"_s) {
            QTest::keyClick(w, Qt::Key_Return);
        } else if (method == u"pointer"_s) {
            QTest::mouseMove(w, center(cell));
            QTest::mouseClick(w, Qt::LeftButton, {}, center(cell));
        } else {
            auto *menu = w->findChild<QObject *>(u"launcherMenu"_s);
            QVERIFY(menu);
            QTest::mouseClick(w, Qt::RightButton, {}, center(cell));
            QTRY_VERIFY(menu->property("opened").toBool());
            QQuickItem *open = nullptr;
            QVERIFY(QMetaObject::invokeMethod(menu, "itemAt", Q_RETURN_ARG(QQuickItem *, open), Q_ARG(int, 0)));
            QVERIFY(open);
            QQuickItem *pinItem = nullptr;
            QVERIFY(QMetaObject::invokeMethod(menu, "itemAt", Q_RETURN_ARG(QQuickItem *, pinItem), Q_ARG(int, 1)));
            QVERIFY(pinItem);
            QTRY_VERIFY(open->isVisible() && open->width() > 0 && open->height() > 0);
            QTRY_VERIFY(pinItem->isVisible() && pinItem->height() > 0
                        && center(pinItem).y() > center(open).y());
            QVERIFY(w->contentItem()->contains(w->contentItem()->mapFromScene(center(open))));
            auto *menuContent = menu->property("contentItem").value<QQuickItem *>();
            QVERIFY(menuContent);
            QTRY_VERIFY(menuContent->contains(menuContent->mapFromScene(center(open))));
            QSignalSpy triggered(open, SIGNAL(triggered()));
            QVERIFY(triggered.isValid());
            QTest::mouseMove(w, center(open));
            QTest::mouseClick(w, Qt::LeftButton, {}, center(open));
            QTRY_COMPARE(triggered.size(), 1);
        }
        QTRY_VERIFY(!window());
        QTRY_VERIFY(old.isNull());
        // Só o aplicativo Zebra Música escreve este marcador de teste.
        QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(marker), 3000);
    }

    void repeatedOpenClose()
    {
        QList<double> times;
        const qint64 before = pssKiB();
        qint64 first = -1, tenth = -1;
        for (int i = 0; i < 30; ++i) {
            QElapsedTimer t;
            t.start();
            toggle();
            QTRY_VERIFY(window());
            QPointer<QQuickWindow> old(window());
            QVERIFY(QTest::qWaitForWindowExposed(window()));
            auto *search = item(u"launcherSearch"_s);
            auto *grid = item(u"launcherGrid"_s);
            QVERIFY(search && grid);
            QVERIFY(search->property("text").toString().isEmpty());
            QCOMPARE(grid->property("count").toInt(), 1000);
            search->setProperty("text", u"musica"_s);
            QTRY_COMPARE(grid->property("count").toInt(), 1);
            if (i % 3 == 0) {
                QTest::mouseClick(window(), Qt::LeftButton, {}, {18, 14}); // posição do botão antigo
            } else if (i % 3 == 1) {
                toggle(); // mesma rota do atalho Meta
            } else {
                QTest::keyClick(window(), Qt::Key_Escape);
                QTest::keyClick(window(), Qt::Key_Escape);
            }
            QTRY_VERIFY(!window());
            QTRY_VERIFY(old.isNull());
            times.append(t.nsecsElapsed() / 1e6);
            if (i == 0) first = pssKiB();
            if (i == 9) tenth = pssKiB();
        }
        std::sort(times.begin(), times.end());
        QTextStream(stdout) << "PERF fullscreen cycles=30 apps=1000 median_open_filter_close_ms="
                            << times.at(15) << " pss_before_kib=" << before << " pss_first_kib=" << first << " pss_10_kib=" << tenth
                            << " pss_30_kib=" << pssKiB() << Qt::endl;
    }
};

int main(int argc, char **argv)
{
    // Mesmos limites do alocador e do cache usados na sessão instalada.
    ::mallopt(M_ARENA_MAX, 2);
    ::mallopt(M_TRIM_THRESHOLD, 128 * 1024);
    QGuiApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);
    TestLauncher test;
    return QTest::qExec(&test, argc, argv);
}
#include "tst_launcher.moc"
