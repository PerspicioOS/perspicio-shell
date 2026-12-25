// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "services/network.h"

#include <QAbstractItemModelTester>
#include <QSignalSpy>
#include <QTest>

using namespace NetworkManager;
using namespace Qt::StringLiterals;

class TestNetwork : public QObject
{
    Q_OBJECT
private slots:
    void picksKeyManagement()
    {
        using Flags = AccessPoint::WpaFlags;
        QCOMPARE(Network::keyManagement({}, AccessPoint::KeyMgmtPsk), u"wpa-psk"_s);
        QCOMPARE(Network::keyManagement(AccessPoint::KeyMgmtPsk, {}), u"wpa-psk"_s);
        QCOMPARE(Network::keyManagement({}, AccessPoint::KeyMgmtSAE), u"sae"_s);
        QCOMPARE(Network::keyManagement({}, Flags(AccessPoint::KeyMgmtSAE) | AccessPoint::KeyMgmtPsk), u"wpa-psk"_s);
        QCOMPARE(Network::keyManagement({}, AccessPoint::KeyMgmt8021x), QString());    // corporativa
        QCOMPARE(Network::keyManagement({}, {}), QString());                           // WEP
    }

    void validatesPasswords()
    {
        QVERIFY(!Network::passwordIsValid({}));
        QVERIFY(!Network::passwordIsValid(u"curta"_s));
        QVERIFY(Network::passwordIsValid(u"senha-boa"_s));
    }

    void strengthIcons()
    {
        QCOMPARE(Network::strengthIcon(5), u"wifi-1"_s);
        QCOMPARE(Network::strengthIcon(50), u"wifi-2"_s);
        QCOMPARE(Network::strengthIcon(95), u"wifi-3"_s);
    }

    void listKeepsRows()
    {
        WifiModel model;
        new QAbstractItemModelTester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest, &model);
        const auto net = [](const QString &ssid, int strength = 50) { WifiNetwork n; n.ssid = ssid; n.strength = strength; return n; };
        model.setNetworks({net(u"a"_s), net(u"b"_s), net(u"c"_s)});
        QSignalSpy reset(&model, &QAbstractItemModel::modelReset), removed(&model, &QAbstractItemModel::rowsRemoved);
        model.setNetworks({net(u"c"_s), net(u"a"_s, 90), net(u"d"_s), net(u"b"_s)});
        QCOMPARE(reset.count() + removed.count(), 0);    // ninguém é recriado: a senha digitada não se perde
        QStringList names;
        for (int i = 0; i < model.rowCount(); ++i)
            names.append(model.index(i).data().toString());
        QCOMPARE(names, (QStringList{u"c"_s, u"a"_s, u"d"_s, u"b"_s}));
        model.setNetworks({});
        QCOMPARE(model.count(), 0);
    }

    void worksWithoutNetworkManager()
    {
        Network network;    // o barramento do teste não tem o NetworkManager
        QVERIFY(!network.available());
        QVERIFY(!network.hasWireless());
        network.scan();
        network.connectTo(u"x"_s, u"y"_s);
        network.disconnectWifi();
        QVERIFY(!network.summary().isEmpty());
    }
};

QTEST_MAIN(TestNetwork)
#include "tst_network.moc"
