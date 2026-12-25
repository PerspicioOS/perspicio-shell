// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "services/dbusmenu.h"
#include "services/tray.h"

#include <QDBusConnection>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusVariant>
#include <QSignalSpy>
#include <QTest>

using namespace Qt::StringLiterals;

class FakeWatcher : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.StatusNotifierWatcher")
    Q_PROPERTY(QStringList RegisteredStatusNotifierItems MEMBER items)
public:
    QStringList items;
    QString host;
public slots:
    void RegisterStatusNotifierHost(const QString &service) { host = service; }
signals:
    void StatusNotifierItemRegistered(const QString &id);
    void StatusNotifierItemUnregistered(const QString &id);
};

class FakeItem : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.StatusNotifierItem")
    Q_PROPERTY(QString Id READ id CONSTANT)
    Q_PROPERTY(QString Title MEMBER title)
    Q_PROPERTY(QString Status MEMBER status)
    Q_PROPERTY(QString IconName READ iconName CONSTANT)
    Q_PROPERTY(QDBusObjectPath Menu READ menu CONSTANT)
public:
    QString title = u"<b>Meu</b> programa"_s;
    QString status = u"Active"_s;
    int activations = 0;
    QString id() const { return u"meu"_s; }
    QString iconName() const { return u"application-x-executable"_s; }
    QDBusObjectPath menu() const { return QDBusObjectPath(u"/Menu"_s); }
public slots:
    void Activate(int, int) { ++activations; }
signals:
    void NewStatus(const QString &status);
};

class TestTray : public QObject
{
    Q_OBJECT
private slots:
    void menuItems()
    {
        QCOMPARE(DBusMenu::label(u"_Sair"_s), u"Sair"_s);
        QCOMPARE(DBusMenu::label(u"a__b _c"_s), u"a_b c"_s);

        const DBusMenuNode hidden{1, {{u"label"_s, u"x"_s}, {u"visible"_s, false}}, {}};
        const DBusMenuNode line{2, {{u"type"_s, u"separator"_s}}, {}};
        const DBusMenuNode checked{3, {{u"label"_s, u"_Som"_s}, {u"toggle-type"_s, u"checkmark"_s}, {u"toggle-state"_s, 1}}, {}};
        const DBusMenuNode parent{4, {{u"label"_s, u"Mais"_s}, {u"enabled"_s, false}}, {checked}};
        const QVariantList items = DBusMenu::items({0, {}, {hidden, line, checked, parent}});
        QCOMPARE(items.size(), 3);
        QVERIFY(items.at(0).toMap().value(u"separator"_s).toBool());
        QCOMPARE(items.at(1).toMap().value(u"text"_s).toString(), u"✓ Som"_s);
        QCOMPARE(items.at(2).toMap().value(u"children"_s).toList().size(), 1);
        QVERIFY(!items.at(2).toMap().value(u"enabled"_s).toBool());
    }

    void menuDepthIsLimited()
    {
        DBusMenuNode node{1, {{u"label"_s, u"fim"_s}}, {}};
        for (int i = 0; i < 50; ++i)
            node = {1, {{u"label"_s, u"nível"_s}}, {node}};
        QVERIFY(!DBusMenu::items({0, {}, {node}}).isEmpty());    // não trava nem estoura a pilha
    }

    void followsTheWatcher()
    {
        QDBusConnection bus = QDBusConnection::sessionBus();
        QDBusConnection app = QDBusConnection::connectToBus(QDBusConnection::SessionBus, u"programa"_s);
        FakeItem item;
        QVERIFY(app.registerObject(u"/StatusNotifierItem"_s, &item, QDBusConnection::ExportAllContents));
        FakeWatcher watcher;
        watcher.items = {app.baseService() + "/StatusNotifierItem"_L1};
        QVERIFY(bus.registerObject(u"/StatusNotifierWatcher"_s, &watcher, QDBusConnection::ExportAllContents));
        QVERIFY(bus.registerService(u"org.kde.StatusNotifierWatcher"_s));

        Tray tray(nullptr);
        QTRY_COMPARE(tray.rowCount(), 1);
        QTRY_VERIFY(!watcher.host.isEmpty());
        const auto role = [&tray](const char *name) { return tray.index(0).data(tray.roleNames().key(name)); };
        QTRY_COMPARE(role("title").toString(), u"Meu programa"_s);
        QCOMPARE(role("menuPath").toString(), u"/Menu"_s);
        tray.activate(0, 10, 10);
        QTRY_COMPARE(item.activations, 1);

        item.status = u"Passive"_s;
        emit item.NewStatus(item.status);
        QTRY_VERIFY(!role("shown").toBool());

        emit watcher.StatusNotifierItemRegistered(watcher.items.constFirst());    // repetido
        QTest::qWait(50);
        QCOMPARE(tray.rowCount(), 1);
        emit watcher.StatusNotifierItemUnregistered(watcher.items.constFirst());
        QTRY_COMPARE(tray.rowCount(), 0);
        bus.unregisterService(u"org.kde.StatusNotifierWatcher"_s);
    }
};

QTEST_MAIN(TestTray)
#include "tst_tray.moc"
