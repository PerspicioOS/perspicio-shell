// SPDX-License-Identifier: MIT
#include "core/safeicon.h"
#include "services/dbusmenu.h"
#include "services/notifications.h"
#include "services/session.h"

#include <QImage>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>
#include <QSignalSpy>
#include <sys/stat.h>

using namespace Qt::StringLiterals;

class SecurityTest : public QObject
{
    Q_OBJECT
private slots:
    void notificationOwners()
    {
        Notifications model(nullptr);
        const uint id = model.notify(u"App A"_s, 0, {}, u"Primeiro"_s, {}, {}, {}, 0, u":1.1"_s);
        QVERIFY(!model.closeFromApp(id, u":1.2"_s));
        QVERIFY(!model.closeFromApp(id, {}));
        const uint other = model.notify(u"App B"_s, id, {}, u"Segundo"_s, {}, {}, {}, 0, u":1.2"_s);
        QVERIFY(id != other);
        QCOMPARE(model.count(), 2);
        QCOMPARE(model.notify(u"App A"_s, id, {}, u"Alterado"_s, {}, {}, {}, 0, u":1.1"_s), id);
        QCOMPARE(model.count(), 2);
        QVERIFY(model.closeFromApp(id, u":1.1"_s));
        QCOMPARE(model.count(), 1);
    }

    void notificationLimits()
    {
        Notifications model(nullptr);
        model.notify(u"App"_s, 0, u"@bandeja/1/falso"_s, QString(5000, u'a'), QString(10000, u'b'),
                     {QString(1024, u'c'), u"Inválida"_s, u"ok"_s, QString(1024, u'd')});
        const auto value = [&model](const char *role) { return model.index(0).data(model.roleNames().key(role)); };
        QVERIFY(value("summary").toString().size() <= 160);
        QVERIFY(value("body").toString().size() <= 600);
        QVERIFY(!value("iconName").toString().startsWith(u'@'));
        const auto actions = value("actions").toList();
        QCOMPARE(actions.size(), 1);
        QCOMPARE(actions[0].toMap().value(u"key"_s).toString(), u"ok"_s);
        QVERIFY(actions[0].toMap().value(u"text"_s).toString().size() <= 40);
    }

    void replacesTimerWithPersistentNotice()
    {
        Notifications model(nullptr);
        model.setDoNotDisturb(false);
        const uint id = model.notify(u"A"_s, 0, {}, u"Temporário"_s, {}, {}, {}, 100);
        model.notify(u"A"_s, id, {}, u"Permanente"_s, {}, {}, {}, 0);
        QTest::qWait(1200);
        QVERIFY(model.index(0).data(model.roleNames().key("popup")).toBool());
    }

    void menuBudget()
    {
        DBusMenuNode root;
        for (int i = 0; i < 1000; ++i)
            root.children.append({i, {{u"label"_s, QString(5000, u'x')}}, {}});
        const auto items = DBusMenu::items(root);
        QCOMPARE(items.size(), 256);
        QVERIFY(items[0].toMap().value(u"text"_s).toString().size() <= 512);
    }

    void safeLocalImages()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString image = directory.filePath(u"icon.png"_s);
        QImage original(48, 48, QImage::Format_RGB32);
        original.fill(Qt::blue);
        QVERIFY(original.save(image));
        QVERIFY(!SafeIcon::fromFile(image).isNull());
        const QString fifo = directory.filePath(u"fifo"_s);
        QCOMPARE(::mkfifo(QFile::encodeName(fifo).constData(), 0600), 0);
        QVERIFY(SafeIcon::fromFile(fifo).isNull());
        const QString link = directory.filePath(u"link"_s);
        QVERIFY(QFile::link(fifo, link));
        QVERIFY(SafeIcon::fromFile(link).isNull());
        QVERIFY(SafeIcon::fromFile(directory.path()).isNull());
        QVERIFY(SafeIcon::fromFile(u"https://example.invalid/icon.png"_s).isNull());
        QFile over(directory.filePath(u"over.png"_s));
        QVERIFY(over.open(QIODevice::WriteOnly));
        QVERIFY(over.resize(4 * 1024 * 1024 + 1));
        over.close();
        QVERIFY(SafeIcon::fromFile(over.fileName()).isNull());
    }

    void capabilitiesAreFailClosed()
    {
        Session session;
        QSignalSpy failed(&session, &Session::operationFailed);
        session.reboot();
        session.powerOff();
        session.suspend();
        QCOMPARE(failed.count(), 3);
        QVERIFY(!session.pending());
    }
};

QTEST_MAIN(SecurityTest)
#include "tst_security.moc"
