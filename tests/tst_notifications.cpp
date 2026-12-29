// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "services/notifications.h"

#include <QAbstractItemModelTester>
#include <QDBusConnection>
#include <QDBusPendingCall>
#include <QDBusReply>
#include <QSignalSpy>
#include <QTest>

using namespace Qt::StringLiterals;

// Fala com o servidor pelo barramento, a partir de outra conexão, como um aplicativo faria
class TestNotifications : public QObject
{
    Q_OBJECT

    Notifications *server = nullptr;
    QDBusConnection client = QDBusConnection::connectToBus(QDBusConnection::SessionBus, u"cliente"_s);

    uint notify(const QString &summary, const QString &body = {}, const QStringList &actions = {},
                const QVariantMap &hints = {}, int timeout = -1, uint replaces = 0)
    {
        QDBusMessage message = QDBusMessage::createMethodCall(u"org.freedesktop.Notifications"_s, u"/org/freedesktop/Notifications"_s,
                                                              u"org.freedesktop.Notifications"_s, u"Notify"_s);
        message << u"Teste"_s << replaces << u"dialog-information"_s << summary << body << actions << hints << timeout;
        const QDBusPendingCall pending = client.asyncCall(message);
        if (!QTest::qWaitFor([&pending] { return pending.isFinished(); }))
            return 0;
        const QDBusReply<uint> reply = pending;
        return reply.isValid() ? reply.value() : 0;
    }
    QVariant value(int row, const char *role) const { return server->index(row).data(server->roleNames().key(role)); }

private slots:
    void initTestCase()
    {
        server = Notifications::instance();
        QVERIFY(server->registerService());
        new QAbstractItemModelTester(server, QAbstractItemModelTester::FailureReportingMode::QtTest, server);
    }
    void init()
    {
        server->clear();
        server->setDoNotDisturb(false);
    }

    void describesItself()
    {
        QDBusMessage call = QDBusMessage::createMethodCall(u"org.freedesktop.Notifications"_s, u"/org/freedesktop/Notifications"_s,
                                                           u"org.freedesktop.Notifications"_s, u"GetServerInformation"_s);
        const QDBusPendingCall pending = client.asyncCall(call);
        QTRY_VERIFY(pending.isFinished());
        const QDBusMessage reply = pending.reply();
        QCOMPARE(reply.signature(), u"ssss"_s);
        QCOMPARE(reply.arguments().at(0).toString(), u"Perspicio Shell"_s);
    }

    void receivesAndStripsMarkup()
    {
        const uint id = notify(u"Olá"_s, u"<b>Texto</b> &amp; mais"_s);
        QVERIFY(id > 0);
        QCOMPARE(server->count(), 1);
        QCOMPARE(value(0, "summary").toString(), u"Olá"_s);
        QCOMPARE(value(0, "body").toString(), u"Texto & mais"_s);
        QVERIFY(value(0, "popup").toBool());
    }

    void replaces()
    {
        const uint id = notify(u"10%"_s);
        QCOMPARE(notify(u"20%"_s, {}, {}, {}, -1, id), id);
        QCOMPARE(server->count(), 1);
        QCOMPARE(value(0, "summary").toString(), u"20%"_s);
    }

    void isolatesDbusSenders()
    {
        const uint id = notify(u"Original"_s);
        QVERIFY(id > 0);
        const auto other = QDBusConnection::connectToBus(QDBusConnection::SessionBus, u"segundo-cliente"_s);
        QDBusMessage call = QDBusMessage::createMethodCall(u"org.freedesktop.Notifications"_s, u"/org/freedesktop/Notifications"_s,
                                                           u"org.freedesktop.Notifications"_s, u"CloseNotification"_s);
        call << id;
        auto reply = other.asyncCall(call);
        QTRY_VERIFY(reply.isFinished());
        QCOMPARE(reply.reply().type(), QDBusMessage::ErrorMessage);
        QCOMPARE(server->count(), 1);
        QDBusMessage replace = QDBusMessage::createMethodCall(u"org.freedesktop.Notifications"_s, u"/org/freedesktop/Notifications"_s,
                                                              u"org.freedesktop.Notifications"_s, u"Notify"_s);
        replace << u"Outro"_s << id << QString() << u"Outro aviso"_s << QString() << QStringList() << QVariantMap() << -1;
        auto result = other.asyncCall(replace);
        QTRY_VERIFY(result.isFinished());
        QDBusReply<uint> replacement = result;
        QVERIFY(replacement.isValid());
        QVERIFY(replacement.value() != id);
        QCOMPARE(server->count(), 2);
        QCOMPARE(value(1, "summary").toString(), u"Original"_s);
        auto own = client.asyncCall(call);
        QTRY_VERIFY(own.isFinished());
        QCOMPARE(own.reply().type(), QDBusMessage::ReplyMessage);
        QCOMPARE(server->count(), 1);
        QDBusConnection::disconnectFromBus(u"segundo-cliente"_s);
    }

    void expiresButStaysInTheList()
    {
        notify(u"Rápida"_s, {}, {}, {}, 100);
        QTRY_VERIFY_WITH_TIMEOUT(!value(0, "popup").toBool(), 3000);
        QCOMPARE(server->count(), 1);
    }

    void doNotDisturbStillShowsCritical()
    {
        server->setDoNotDisturb(true);
        notify(u"Comum"_s);
        QVERIFY(!value(0, "popup").toBool());
        notify(u"Bateria no fim"_s, {}, {}, {{u"urgency"_s, QVariant::fromValue(uchar(2))}});
        QVERIFY(value(0, "popup").toBool());
    }

    void actionsAndClosing()
    {
        QSignalSpy invoked(server, &Notifications::actionInvoked);
        QSignalSpy closed(server, &Notifications::closed);
        const uint id = notify(u"Com ação"_s, {}, {u"default"_s, u"Abrir"_s, u"ver"_s, u"Ver <b>agora</b>"_s});
        const QVariantList actions = value(0, "actions").toList();
        QCOMPARE(actions.size(), 1);    // a ação padrão é o clique no aviso, não um botão
        QCOMPARE(actions.at(0).toMap().value(u"text"_s).toString(), u"Ver agora"_s);
        server->invoke(id, u"inventada"_s);
        QCOMPARE(invoked.count(), 0);
        const uint other = notify(u"Outra"_s, {}, {u"ver"_s, u"Ver"_s});
        server->invoke(other, u"ver"_s);
        QCOMPARE(invoked.count(), 1);
        QCOMPARE(closed.count(), 2);
        QCOMPARE(server->count(), 0);
    }

    void historyIsLimited()
    {
        for (int i = 0; i < Notifications::historyLimit + 10; ++i)
            notify(QString::number(i));
        QCOMPARE(server->count(), Notifications::historyLimit);
    }

    void rejectsMalformedImages()
    {
        // Diz ter 1000 × 1000 pixels, mas manda 4 bytes
        QDBusArgument argument;
        argument.beginStructure();
        argument << 1000 << 1000 << 4000 << true << 8 << 4 << QByteArray("abcd");
        argument.endStructure();
        const uint id = notify(u"Imagem ruim"_s, {}, {}, {{u"image-data"_s, QVariant::fromValue(argument)}});
        QVERIFY(id > 0);
        QVERIFY(server->image(id).isNull());

        QDBusArgument good;
        good.beginStructure();
        good << 2 << 2 << 8 << true << 8 << 4 << QByteArray(16, '\xff');
        good.endStructure();
        QVERIFY(!server->image(notify(u"Imagem boa"_s, {}, {}, {{u"image-data"_s, QVariant::fromValue(good)}})).isNull());
    }
};

QTEST_MAIN(TestNotifications)
#include "tst_notifications.moc"
