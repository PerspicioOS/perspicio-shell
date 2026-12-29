// SPDX-License-Identifier: MIT
// Exercita o painel e o indicador sem desligar, suspender, reiniciar ou bloquear a máquina.
#include "services/battery.h"
#include "ui/glyphprovider.h"
#include "ui/iconprovider.h"
#include <QElapsedTimer>
#include <QFile>
#include <QGuiApplication>
#include <QPointer>
#include <QPixmapCache>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQmlExtensionPlugin>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QScreen>
#include <QTest>
#include <QTextStream>
#include <algorithm>
#include <memory>
#include <malloc.h>

using namespace Qt::StringLiterals;
Q_IMPORT_QML_PLUGIN(PerspicioShellPlugin)

class FakeSession : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool canPowerOff MEMBER powerAvailable NOTIFY changed)
    Q_PROPERTY(bool canReboot MEMBER rebootAvailable NOTIFY changed)
    Q_PROPERTY(bool canSuspend MEMBER suspendAvailable NOTIFY changed)
public:
    bool powerAvailable = true, rebootAvailable = true, suspendAvailable = true;
    QStringList calls;
    Q_INVOKABLE void powerOff() { calls.append(u"powerOff"_s); }
    Q_INVOKABLE void reboot() { calls.append(u"reboot"_s); }
    Q_INVOKABLE void suspend() { calls.append(u"suspend"_s); }
    Q_INVOKABLE void logout() { calls.append(u"logout"_s); }
    Q_INVOKABLE void lock() { calls.append(u"lock"_s); }
signals:
    void changed();
};

namespace {
QPoint center(QQuickItem *item)
{
    return item->mapToScene({item->width() / 2, item->height() / 2}).toPoint();
}
void prepare(QQmlEngine &engine)
{
    engine.addImageProvider(u"glyph"_s, new GlyphProvider);
    engine.addImageProvider(u"appicon"_s, new IconProvider);
}
std::unique_ptr<QObject> createPanel(QQmlEngine &engine, FakeSession &mock, QString *error)
{
    // Falha segura se não conseguir injetar o mock; jamais chama Session real.
    QQmlEngine::setObjectOwnership(&mock, QQmlEngine::CppOwnership);
    QQmlComponent component(&engine, QUrl(u"qrc:/qt/qml/PerspicioShell/qml/panels/PowerPanel.qml"_s));
    std::unique_ptr<QObject> result(component.createWithInitialProperties(
        {{u"sessionActions"_s, QVariant::fromValue(static_cast<QObject *>(&mock))}}));
    if (error) *error = component.errorString();
    if (!result || result->property("sessionActions").value<QObject *>() != &mock) return {};
    return result;
}
qint64 pssKiB()
{
    QFile file(u"/proc/self/smaps_rollup"_s);
    if (!file.open(QIODevice::ReadOnly)) return -1;
    for (const QByteArray &line : file.readAll().split('\n'))
        if (line.startsWith("Pss:")) return line.simplified().split(' ').value(1).toLongLong();
    return -1;
}
}

class TestPower : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase() { QQuickStyle::setStyle(u"Basic"_s); QPixmapCache::setCacheLimit(2048); }

    void directAction_data()
    {
        QTest::addColumn<QString>("button");
        QTest::addColumn<QString>("action");
        QTest::newRow("shutdown") << u"powerOff"_s << u"powerOff"_s;
        QTest::newRow("restart") << u"powerReboot"_s << u"reboot"_s;
        QTest::newRow("suspend") << u"powerSuspend"_s << u"suspend"_s;
        QTest::newRow("logout") << u"powerLogout"_s << u"logout"_s;
        QTest::newRow("lock") << u"powerLock"_s << u"lock"_s;
    }
    void directAction()
    {
        QFETCH(QString, button);
        QFETCH(QString, action);
        FakeSession mock;
        QQmlEngine engine;
        prepare(engine);
        QString error;
        const auto panel = createPanel(engine, mock, &error);
        QVERIFY2(panel, qPrintable(error));
        auto *w = qobject_cast<QQuickWindow *>(panel.get());
        QVERIFY(w);
        w->show();
        QVERIFY(QTest::qWaitForWindowExposed(w));
        QVERIFY(mock.calls.isEmpty());
        auto *tile = w->findChild<QQuickItem *>(button);
        QVERIFY(tile && tile->isVisible());
        QTest::mouseClick(w, Qt::LeftButton, {}, center(tile));
        QTRY_COMPARE(mock.calls, QStringList{action});
        QTRY_VERIFY(!w->isVisible());  // sem página de confirmação
        // Duplo acionamento ou pedido atrasado após fechar não repete a operação.
        QVERIFY(QMetaObject::invokeMethod(w, "run", Q_ARG(QVariant, action)));
        QCOMPARE(mock.calls, QStringList{action});
    }

    void cancellationAndKeyboard()
    {
        FakeSession mock;
        QQmlEngine engine;
        prepare(engine);
        QString error;
        const auto panel = createPanel(engine, mock, &error);
        QVERIFY2(panel, qPrintable(error));
        auto *w = qobject_cast<QQuickWindow *>(panel.get());
        QVERIFY(w);
        w->show();
        QVERIFY(QTest::qWaitForWindowExposed(w));
        QTRY_VERIFY(w->isActive());
        auto *off = w->findChild<QQuickItem *>(u"powerOff"_s);
        auto *restart = w->findChild<QQuickItem *>(u"powerReboot"_s);
        auto *card = w->findChild<QQuickItem *>(u"powerCard"_s);
        QVERIFY(off && restart && card);
        QVERIFY(!off->hasActiveFocus());
        QVERIFY(!restart->hasActiveFocus());
        QTest::keyClick(w, Qt::Key_Return);
        QTest::keyClick(w, Qt::Key_Space);
        QVERIFY(mock.calls.isEmpty());
        QVERIFY(w->isVisible());
        // O espaço entre as ações não fecha nem aciona nenhuma delas.
        const QPoint gap = (off->mapToScene({off->width(), off->height()/2}).toPoint()
                            + restart->mapToScene({0, restart->height()/2}).toPoint()) / 2;
        QTest::mouseClick(w, Qt::LeftButton, {}, gap);
        QVERIFY(w->isVisible());
        QVERIFY(mock.calls.isEmpty());
        QTest::keyClick(w, Qt::Key_Tab);
        QTRY_VERIFY(off->hasActiveFocus());
        QTest::keyClick(w, Qt::Key_Right);
        QTRY_VERIFY(restart->hasActiveFocus());
        // Se a capacidade desaparecer durante a escolha, não dispara outro botão.
        mock.rebootAvailable = false;
        emit mock.changed();
        QTRY_VERIFY(!restart->isVisible());
        QTest::keyClick(w, Qt::Key_Return);
        QVERIFY(mock.calls.isEmpty());
        QVERIFY(w->isVisible());
        QTest::keyClick(w, Qt::Key_Escape);
        QTRY_VERIFY(!w->isVisible());
        QVERIFY(mock.calls.isEmpty());

        mock.rebootAvailable = true;
        emit mock.changed();
        w->show();
        QVERIFY(QTest::qWaitForWindowExposed(w));
        QTest::keyClick(w, Qt::Key_Tab);
        QTRY_VERIFY(off->hasActiveFocus());
        QTest::keyClick(w, Qt::Key_Tab);
        QTRY_VERIFY(restart->hasActiveFocus());
        QTest::keyClick(w, Qt::Key_Return);
        QTRY_COMPARE(mock.calls, QStringList{u"reboot"_s});
        QTRY_VERIFY(!w->isVisible());
    }

    void outsideAndUnsupported()
    {
        FakeSession mock;
        mock.powerAvailable = mock.rebootAvailable = mock.suspendAvailable = false;
        QQmlEngine engine;
        prepare(engine);
        QString error;
        const auto panel = createPanel(engine, mock, &error);
        QVERIFY2(panel, qPrintable(error));
        auto *w = qobject_cast<QQuickWindow *>(panel.get());
        w->show();
        QVERIFY(QTest::qWaitForWindowExposed(w));
        for (const auto &name : {u"powerOff"_s,u"powerReboot"_s,u"powerSuspend"_s}) {
            auto *tile = w->findChild<QQuickItem *>(name);
            QVERIFY(tile && !tile->isVisible());
        }
        QCOMPARE(w->property("actionCount").toInt(), 2);
        for (const auto &action : {u"powerOff"_s,u"reboot"_s,u"suspend"_s,u"unknown"_s})
            QVERIFY(QMetaObject::invokeMethod(w, "run", Q_ARG(QVariant, action)));
        QVERIFY(mock.calls.isEmpty());
        QVERIFY(w->isVisible());
        QTest::mouseClick(w, Qt::LeftButton, {}, {15, 14});
        QTRY_VERIFY(!w->isVisible());
        QVERIFY(mock.calls.isEmpty());
    }

    void dragDoesNotExecute()
    {
        FakeSession mock;
        QQmlEngine engine;
        prepare(engine);
        QString error;
        const auto panel = createPanel(engine, mock, &error);
        QVERIFY2(panel, qPrintable(error));
        auto *w = qobject_cast<QQuickWindow *>(panel.get());
        w->show();
        QVERIFY(QTest::qWaitForWindowExposed(w));
        auto *off = w->findChild<QQuickItem *>(u"powerOff"_s);
        auto *restart = w->findChild<QQuickItem *>(u"powerReboot"_s);
        QVERIFY(off && restart);
        QTest::mousePress(w, Qt::LeftButton, {}, center(off));
        QTest::mouseMove(w, center(restart), 50);
        QTest::mouseRelease(w, Qt::LeftButton, {}, center(restart));
        QVERIFY(mock.calls.isEmpty()); // Pressionar Desligar e soltar em Reiniciar não executa nada.
    }

    void layout_data()
    {
        QTest::addColumn<QSize>("size");
        QTest::addColumn<QString>("scheme");
        QTest::newRow("narrow") << QSize(320,480) << u"dark"_s;
        QTest::newRow("compact") << QSize(640,480) << u"light"_s;
        QTest::newRow("laptop") << QSize(1366,768) << u"dark"_s;
        QTest::newRow("fullhd") << QSize(1920,1080) << u"light"_s;
        QTest::newRow("qhd") << QSize(2560,1440) << u"dark"_s;
    }
    void layout()
    {
        QFETCH(QSize, size);
        QFETCH(QString, scheme);
        FakeSession mock;
        QQmlEngine engine;
        prepare(engine);
        QQmlComponent theme(&engine);
        theme.setData("import QtQml\nimport Perspicio.UI\nQtObject { property string scheme; onSchemeChanged: Theme.scheme = scheme; Component.onCompleted: Theme.scheme = scheme }", {});
        const std::unique_ptr<QObject> themeSetting(theme.createWithInitialProperties({{u"scheme"_s,scheme}}));
        QVERIFY2(themeSetting, qPrintable(theme.errorString()));
        QString error;
        const auto panel = createPanel(engine, mock, &error);
        QVERIFY2(panel, qPrintable(error));
        auto *w = qobject_cast<QQuickWindow *>(panel.get());
        QVERIFY(w);
        w->show();
        QVERIFY(QTest::qWaitForWindowExposed(w));
        QCOMPARE(w->size(), QGuiApplication::primaryScreen()->size());
        w->resize(size);
        QTRY_COMPARE(w->contentItem()->size(), QSizeF(size));
        auto *card = w->findChild<QQuickItem *>(u"powerCard"_s);
        QVERIFY(card);
        QTRY_VERIFY(card->width() > 0 && card->height() > 0);
        QTRY_VERIFY(qAbs(center(card).x() - size.width()/2) <= 1 &&
                    qAbs(center(card).y() - size.height()/2) <= 1);
        QVERIFY(card->width() <= size.width() - 20);
        QVERIFY(card->height() <= size.height() - 20);
        for (const auto &name : {u"powerOff"_s,u"powerReboot"_s,u"powerSuspend"_s,u"powerLogout"_s,u"powerLock"_s}) {
            auto *tile = w->findChild<QQuickItem *>(name);
            QVERIFY(tile && tile->isVisible());
            const auto pos = tile->mapToItem(card,{0,0});
            QVERIFY2(pos.x() >= 0 && pos.y() >= 0 && pos.x()+tile->width() <= card->width()+0.01 &&
                     pos.y()+tile->height() <= card->height()+0.01, qPrintable(name));
        }
        if (const auto preview = qEnvironmentVariable("SHELL_POWER_PREVIEW"); !preview.isEmpty())
            QVERIFY(w->grabWindow().save(preview + u"/"_s + QString::number(size.width()) + u"-"_s + scheme + u".png"_s));
        QVERIFY(mock.calls.isEmpty());
    }

    void batteryVisibility()
    {
        QQmlEngine engine;
        prepare(engine);
        QQmlComponent probe(&engine);
        probe.setData("import QtQml\nimport PerspicioShell\nQtObject { property var battery: Battery }", {});
        const std::unique_ptr<QObject> state(probe.create());
        QVERIFY2(state, qPrintable(probe.errorString()));
        auto *battery = qobject_cast<Battery *>(state->property("battery").value<QObject *>());
        QVERIFY(battery);
        QQmlComponent top(&engine, QUrl(u"qrc:/qt/qml/PerspicioShell/qml/TopBar.qml"_s));
        const std::unique_ptr<QObject> bar(top.create());
        QVERIFY2(bar, qPrintable(top.errorString()));
        auto *w = qobject_cast<QQuickWindow *>(bar.get());
        QVERIFY(w);
        w->show();
        QVERIFY(QTest::qWaitForWindowExposed(w));
        auto *indicator = w->findChild<QQuickItem *>(u"batteryIndicator"_s);
        auto *power = w->findChild<QQuickItem *>(u"powerButton"_s);
        QVERIFY(indicator && power);
        QVERIFY(power->isVisible());
        QCOMPARE(power->property("icon").toString(), u"power"_s);
        const auto apply = [&](bool present, double percentage, Battery::State mode) {
            const QVariantMap map{{u"IsPresent"_s,present},{u"Percentage"_s,percentage},{u"State"_s,uint(mode)}};
            return QMetaObject::invokeMethod(battery, "propertiesChanged",
                Q_ARG(QString,u"org.freedesktop.UPower.Device"_s),Q_ARG(QVariantMap,map),Q_ARG(QStringList,QStringList{}));
        };
        QVERIFY(apply(false,0,Battery::Unknown));
        QTRY_VERIFY(!indicator->isVisible());
        QVERIFY(apply(true,60,Battery::Discharging));
        QTRY_VERIFY(!indicator->isVisible());
        QVERIFY(power->property("text").toString().contains(u"60%"_s));
        const auto powerX = center(power).x();
        QVERIFY(apply(true,21,Battery::Discharging));
        QTRY_VERIFY(!indicator->isVisible());
        QVERIFY(apply(true,20,Battery::Discharging));
        QTRY_VERIFY(indicator->isVisible());
        QTRY_COMPARE(center(power).x(),powerX); // o ícone de energia não se desloca
        QCOMPARE(indicator->property("icon").toString(),u"battery-20"_s);
        QVERIFY(apply(true,0,Battery::Empty));
        QTRY_VERIFY(indicator->isVisible());
        QVERIFY(apply(true,63,Battery::Charging));
        QTRY_VERIFY(indicator->isVisible());
        QCOMPARE(indicator->property("icon").toString(),u"battery-63-charging"_s);
        QVERIFY(apply(true,100,Battery::FullyCharged));
        QTRY_VERIFY(indicator->isVisible());
        QVERIFY(apply(true,80,Battery::PendingCharge));
        QTRY_VERIFY(indicator->isVisible());
        QVERIFY(apply(true,80,Battery::Discharging));
        QTRY_VERIFY(!indicator->isVisible());
        QVERIFY(apply(false,80,Battery::Charging)); // remoção/ausência
        QTRY_VERIFY(!indicator->isVisible());
        QVERIFY(power->isVisible());
        QCOMPARE(power->property("icon").toString(),u"power"_s);
    }

    void managedDirect()
    {
        // Verifica a ordem real do PanelLoader: oculta e agenda a destruição
        // antes de despachar uma única chamada ao mock.
        FakeSession mock;
        QQmlEngine::setObjectOwnership(&mock, QQmlEngine::CppOwnership);
        QQmlEngine engine;
        prepare(engine);
        QQmlComponent control(&engine);
        control.setData("import QtQuick\nimport PerspicioShell\nQtObject { function toggle() { Panels.toggle(\"power\", Application.screens[0]) } }", {});
        const std::unique_ptr<QObject> probe(control.create());
        QVERIFY2(probe, qPrintable(control.errorString()));
        QQmlComponent loader(&engine, QUrl(u"qrc:/qt/qml/PerspicioShell/qml/PanelLoader.qml"_s));
        const std::unique_ptr<QObject> root(loader.create());
        QVERIFY2(root, qPrintable(loader.errorString()));
        QVERIFY(QMetaObject::invokeMethod(probe.get(), "toggle"));
        auto *w = qobject_cast<QQuickWindow *>(root->property("window").value<QObject *>());
        QVERIFY(w);
        QVERIFY(w->setProperty("sessionActions", QVariant::fromValue(static_cast<QObject *>(&mock))));
        QCOMPARE(w->property("sessionActions").value<QObject *>(), static_cast<QObject *>(&mock));
        QPointer<QQuickWindow> old(w);
        QVERIFY(QTest::qWaitForWindowExposed(w));
        auto *off = w->findChild<QQuickItem *>(u"powerOff"_s);
        QVERIFY(off && off->isVisible());
        QTest::mouseClick(w, Qt::LeftButton, {}, center(off));
        QTRY_COMPARE(mock.calls, QStringList{u"powerOff"_s});
        QTRY_VERIFY(!root->property("window").value<QObject *>());
        QTRY_VERIFY(old.isNull());
    }

    void lifecycle()
    {
        // Usa o loader real e só abre/fecha; nenhum botão de ação é acionado.
        QQmlEngine engine;
        prepare(engine);
        QQmlComponent control(&engine);
        control.setData("import QtQuick\nimport PerspicioShell\nQtObject { function toggle() { Panels.toggle(\"power\", Application.screens[0]) } }", {});
        const std::unique_ptr<QObject> probe(control.create());
        QVERIFY2(probe, qPrintable(control.errorString()));
        QQmlComponent loader(&engine, QUrl(u"qrc:/qt/qml/PerspicioShell/qml/PanelLoader.qml"_s));
        const std::unique_ptr<QObject> root(loader.create());
        QVERIFY2(root, qPrintable(loader.errorString()));
        QList<double> times;
        qint64 first = -1, tenth = -1;
        const auto before = pssKiB();
        for (int i = 0; i < 30; ++i) {
            QElapsedTimer timer;
            timer.start();
            QVERIFY(QMetaObject::invokeMethod(probe.get(), "toggle"));
            auto *w = qobject_cast<QQuickWindow *>(root->property("window").value<QObject *>());
            QVERIFY(w && w->objectName() == u"powerWindow"_s);
            QPointer<QQuickWindow> old(w);
            QVERIFY(QTest::qWaitForWindowExposed(w));
            if (i % 3 == 0) QTest::mouseClick(w, Qt::LeftButton, {}, {18,14});
            else if (i % 3 == 1) QTest::keyClick(w, Qt::Key_Escape);
            else QVERIFY(QMetaObject::invokeMethod(probe.get(), "toggle"));
            QTRY_VERIFY(!root->property("window").value<QObject *>());
            QTRY_VERIFY(old.isNull());
            times.append(timer.nsecsElapsed()/1e6);
            if (i == 0) first = pssKiB();
            if (i == 9) tenth = pssKiB();
        }
        std::sort(times.begin(), times.end());
        QTextStream(stdout) << "PERF power cycles=30 median_open_close_ms=" << times.at(15)
            << " pss_before_kib=" << before << " pss_first_kib=" << first
            << " pss_10_kib=" << tenth << " pss_30_kib=" << pssKiB() << Qt::endl;
    }
};

int main(int argc, char **argv)
{
    ::mallopt(M_ARENA_MAX, 2);
    ::mallopt(M_TRIM_THRESHOLD, 128 * 1024);
    QGuiApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);
    TestPower test;
    return QTest::qExec(&test, argc, argv);
}
#include "tst_power.moc"
