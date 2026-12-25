// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "core/settings.h"
#include "windows/dockmodel.h"
#include "windows/overlap.h"

#include <QAbstractItemModelTester>
#include <QSignalSpy>
#include <QTest>

using namespace Qt::StringLiterals;

class FakeCatalog : public AppCatalog
{
public:
    QStringList installed{u"a.desktop"_s, u"b.desktop"_s, u"c.desktop"_s};
    QStringList launched;
    AppInfo find(const QString &id) const override
    {
        return installed.contains(id) ? AppInfo{id, id.left(1).toUpper(), {}, id.left(1), {}, {}} : AppInfo();
    }
    QString resolve(const QString &appId, const QString & = {}) const override
    {
        return installed.contains(appId + ".desktop"_L1) ? appId + ".desktop"_L1 : QString();
    }
    void launch(const QString &id) override { launched.append(id); }
};

class FakeWindows : public WindowSource
{
public:
    QList<WindowInfo> list;
    QStringList calls;
    QList<WindowInfo> windows() const override { return list; }
    void activate(quint64 id) override
    {
        calls.append(u"ativar %1"_s.arg(id));
        for (WindowInfo &w : list) {
            w.active = w.id == id;
            if (w.active)
                w.minimized = false;
        }
        emit changed();
    }
    void minimize(quint64 id) override
    {
        calls.append(u"minimizar %1"_s.arg(id));
        for (WindowInfo &w : list) {
            if (w.id == id) {
                w.minimized = true;
                w.active = false;
            }
        }
        emit changed();
    }
    void close(quint64 id) override
    {
        list.removeIf([id](const WindowInfo &w) { return w.id == id; });
        emit changed();
    }
    void open(quint64 id, const QString &app, bool active = true)
    {
        if (active) {
            for (WindowInfo &w : list)
                w.active = false;
        }
        WindowInfo w;
        w.id = id;
        w.appId = app;
        w.title = u"Janela %1"_s.arg(id);
        w.active = active;
        w.geometry = QRect(100, 100, 400, 300);
        list.append(w);
        emit changed();
    }
};

class TestDock : public QObject
{
    Q_OBJECT

    FakeCatalog *catalog = nullptr;
    FakeWindows *windows = nullptr;
    DockModel *dock = nullptr;

    QStringList keys() const
    {
        QStringList list;
        for (int i = 0; i < dock->count(); ++i)
            list.append(dock->index(i).data(DockModel::AppIdRole).toString());
        return list;
    }
    QVariant role(int row, int role) const { return dock->index(row).data(role); }

private slots:
    void init()
    {
        Settings::instance().setPinned({u"a.desktop"_s, u"b.desktop"_s});
        catalog = new FakeCatalog;
        windows = new FakeWindows;
        dock = new DockModel(catalog, windows);
        new QAbstractItemModelTester(dock, QAbstractItemModelTester::FailureReportingMode::QtTest, dock);
    }
    void cleanup()
    {
        delete dock;
        delete windows;
        delete catalog;
    }

    void showsPinnedAndRunning()
    {
        QCOMPARE(keys(), (QStringList{u"a.desktop"_s, u"b.desktop"_s}));
        windows->open(1, u"c"_s);
        windows->open(2, u"b"_s);
        QCOMPARE(keys(), (QStringList{u"a.desktop"_s, u"b.desktop"_s, u"c.desktop"_s}));
        QCOMPARE(role(0, DockModel::WindowsRole).toInt(), 0);
        QCOMPARE(role(1, DockModel::WindowsRole).toInt(), 1);
        QVERIFY(role(1, DockModel::ActiveRole).toBool());
        QVERIFY(!role(2, DockModel::ActiveRole).toBool());
        windows->close(1);
        windows->close(2);
        QCOMPARE(keys(), (QStringList{u"a.desktop"_s, u"b.desktop"_s}));    // só o fixado continua
    }

    void clickLaunchesActivatesAndMinimizes()
    {
        dock->activate(0);
        QCOMPARE(catalog->launched, QStringList{u"a.desktop"_s});
        windows->open(1, u"a"_s);
        dock->activate(0);
        QCOMPARE(windows->calls.last(), u"minimizar 1"_s);
        QCOMPARE(role(0, DockModel::WindowsRole).toInt(), 1);    // minimizado continua com a bolinha
        dock->activate(0);
        QCOMPARE(windows->calls.last(), u"ativar 1"_s);
        QCOMPARE(catalog->launched.size(), 1);
        dock->activate(99);    // fora da lista: não faz nada
        dock->activate(-1);
    }

    void clickCyclesThroughWindows()
    {
        for (quint64 id : {1, 2, 3})
            windows->open(id, u"a"_s);
        QStringList order;
        for (int i = 0; i < 4; ++i) {
            dock->activate(0);
            order.append(windows->calls.last());
        }
        QCOMPARE(order, (QStringList{u"ativar 1"_s, u"ativar 2"_s, u"ativar 3"_s, u"ativar 1"_s}));
        QCOMPARE(dock->windowList(0).size(), 3);
        dock->closeAll(0);
        QVERIFY(windows->list.isEmpty());
    }

    void pinsAndPersists()
    {
        windows->open(1, u"c"_s);
        dock->setPinned(u"c.desktop"_s, true);
        QVERIFY(role(2, DockModel::PinnedRole).toBool());
        QCOMPARE(Settings::instance().pinned(), (QStringList{u"a.desktop"_s, u"b.desktop"_s, u"c.desktop"_s}));
        windows->close(1);
        QCOMPARE(dock->count(), 3);
        dock->setPinned(u"a.desktop"_s, false);
        QCOMPARE(keys(), (QStringList{u"b.desktop"_s, u"c.desktop"_s}));
        dock->setPinned(u"inexistente.desktop"_s, true);
        QCOMPARE(dock->count(), 2);
    }

    void reorders()
    {
        windows->open(1, u"c"_s);
        dock->move(2, 0);
        QCOMPARE(keys(), (QStringList{u"c.desktop"_s, u"a.desktop"_s, u"b.desktop"_s}));
        dock->move(1, 2);
        QCOMPARE(keys(), (QStringList{u"c.desktop"_s, u"b.desktop"_s, u"a.desktop"_s}));
        QCOMPARE(Settings::instance().pinned(), (QStringList{u"b.desktop"_s, u"a.desktop"_s}));
        windows->open(2, u"a"_s);    // uma mudança nas janelas não desfaz a ordem
        QCOMPARE(keys(), (QStringList{u"c.desktop"_s, u"b.desktop"_s, u"a.desktop"_s}));
        dock->move(0, 7);
    }

    void uninstalledPinnedAppComesBack()
    {
        catalog->installed.removeAll(u"a.desktop"_s);
        emit catalog->changed();
        QCOMPARE(keys(), QStringList{u"b.desktop"_s});
        dock->setPinned(u"b.desktop"_s, false);
        dock->setPinned(u"b.desktop"_s, true);
        catalog->installed.append(u"a.desktop"_s);
        emit catalog->changed();
        QCOMPARE(dock->count(), 2);
    }

    void unknownWindowUsesItsOwnIcon()
    {
        windows->open(7, u"sem-desktop"_s);
        QCOMPARE(role(2, DockModel::NameRole).toString(), u"Janela 7"_s);
        QCOMPARE(role(2, DockModel::IconRole).toString(), u"@janela/7"_s);
        QVERIFY(!role(2, DockModel::CanPinRole).toBool());
    }

    void movingWindowsDoesNotRedrawItems()
    {
        windows->open(1, u"a"_s);
        QSignalSpy spy(dock, &QAbstractItemModel::dataChanged);
        windows->list[0].geometry.translate(50, 50);
        emit windows->changed();
        QCOMPARE(spy.count(), 0);
    }

    void overlapHidesOnlyWhenNeeded()
    {
        Overlap overlap(windows, nullptr);
        overlap.setArea(QRect(400, 700, 500, 60));
        QVERIFY(!overlap.covered());
        windows->open(1, u"a"_s);
        QVERIFY(!overlap.covered());                         // janela longe da dock
        windows->list[0].geometry = QRect(0, 28, 1366, 740);    // maximizada
        emit windows->changed();
        QVERIFY(overlap.covered());
        windows->list[0].minimized = true;
        emit windows->changed();
        QVERIFY(!overlap.covered());
        windows->list[0].minimized = false;
        windows->list[0].onCurrentDesktop = false;           // em outra área de trabalho
        emit windows->changed();
        QVERIFY(!overlap.covered());
        windows->list[0].onCurrentDesktop = true;
        windows->list[0].geometry.translate(1366, 0);        // no outro monitor
        emit windows->changed();
        QVERIFY(!overlap.covered());
    }
};

QTEST_MAIN(TestDock)
#include "tst_dock.moc"
