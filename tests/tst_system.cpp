// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "services/battery.h"
#include "services/brightness.h"
#include "services/clock.h"
#include "services/session.h"
#include "services/wallpaper.h"
#include "ui/themedefaults.h"

#include <KConfig>
#include <KConfigGroup>

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDir>
#include <QImage>
#include <QTemporaryDir>
#include <QSignalSpy>
#include <QTest>
#include <QUrl>

using namespace Qt::StringLiterals;

// ---------- Serviços de mentira, registrados no barramento do teste ----------

class FakeBattery : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.UPower.Device")
    Q_PROPERTY(bool IsPresent MEMBER present)
    Q_PROPERTY(double Percentage MEMBER percentage)
    Q_PROPERTY(uint State MEMBER state)
    Q_PROPERTY(qlonglong TimeToEmpty MEMBER toEmpty)
    Q_PROPERTY(qlonglong TimeToFull MEMBER toFull)
public:
    bool present = true;
    double percentage = 62.6;
    uint state = 2;
    qlonglong toEmpty = 5400;
    qlonglong toFull = 0;
};

class FakeDisplays : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.ScreenBrightness")
    Q_PROPERTY(QStringList DisplaysDBusNames MEMBER names)
public:
    QStringList names{u"display0"_s, u"display1"_s};
signals:
    void BrightnessChanged(const QString &name, int value, const QString &client, const QString &context);
};

class FakeDisplay : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.ScreenBrightness.Display")
    Q_PROPERTY(QString Label MEMBER label)
    Q_PROPERTY(bool IsInternal MEMBER internal)
    Q_PROPERTY(int MaxBrightness MEMBER max)
    Q_PROPERTY(int Brightness MEMBER value)
public:
    FakeDisplay(const QString &label, bool internal) : label(label), internal(internal) {}
    QString label;
    bool internal;
    int max = 200;
    int value = 100;
public slots:
    void SetBrightness(int brightness, uint) { value = brightness; }
};

class FakeShutdown : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.Shutdown")
public:
    QStringList calls;
public slots:
    void logout() { calls.append(u"logout"_s); }
    void logoutAndReboot() { calls.append(u"reboot"_s); }
    void logoutAndShutdown() { calls.append(u"shutdown"_s); }
};

class FakeLogind : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.login1.Manager")
public:
    int suspended = 0;
public slots:
    QString CanSuspend() { return u"yes"_s; }
    QString CanPowerOff() { return u"challenge"_s; }
    QString CanReboot() { return u"no"_s; }
    void Suspend(bool) { ++suspended; }
};

class TestSystem : public QObject
{
    Q_OBJECT
private slots:
    void clockWaitsForTheNextMinute()
    {
        QCOMPARE(Clock::untilNextMinute(QDateTime(QDate(2026, 12, 25), QTime(8, 10, 0, 0))), 60000);
        QCOMPARE(Clock::untilNextMinute(QDateTime(QDate(2026, 12, 25), QTime(8, 10, 59, 900))), 100);
    }

    void battery()
    {
        QDBusConnection bus = QDBusConnection::systemBus();
        FakeBattery fake;
        QVERIFY(bus.registerObject(u"/org/freedesktop/UPower/devices/DisplayDevice"_s, &fake, QDBusConnection::ExportAllProperties));
        QVERIFY(bus.registerService(u"org.freedesktop.UPower"_s));
        Battery battery;
        QTRY_VERIFY(battery.present());
        QCOMPARE(battery.percentage(), 63);
        QVERIFY(!battery.charging());
        QCOMPARE(battery.description(), u"Restam cerca de 1 h 30 min"_s);

        // Aviso do UPower, sem nova leitura
        QDBusMessage change = QDBusMessage::createSignal(u"/org/freedesktop/UPower/devices/DisplayDevice"_s,
                                                         u"org.freedesktop.DBus.Properties"_s, u"PropertiesChanged"_s);
        change << u"org.freedesktop.UPower.Device"_s << QVariantMap{{u"State"_s, 1u}, {u"Percentage"_s, 64.0}, {u"TimeToFull"_s, 600ll}} << QStringList();
        QVERIFY(bus.send(change));
        QTRY_COMPARE(battery.percentage(), 64);
        QVERIFY(battery.charging());
        QCOMPARE(battery.description(), u"Carregando, faltam 10 min"_s);

        bus.unregisterService(u"org.freedesktop.UPower"_s);
        QTRY_VERIFY(!battery.present());    // sem UPower, o indicador some
    }

    void brightnessThroughKde()
    {
        QDBusConnection bus = QDBusConnection::sessionBus();
        FakeDisplays displays;
        FakeDisplay external(u"Monitor"_s, false), internal(u"Tela"_s, true);
        const auto all = QDBusConnection::ExportAllContents;
        QVERIFY(bus.registerObject(u"/org/kde/ScreenBrightness"_s, &displays, all));
        QVERIFY(bus.registerObject(u"/org/kde/ScreenBrightness/display0"_s, &external, all));
        QVERIFY(bus.registerObject(u"/org/kde/ScreenBrightness/display1"_s, &internal, all));
        QVERIFY(bus.registerService(u"org.kde.ScreenBrightness"_s));
        Brightness brightness;
        QSignalSpy level(&brightness, &Brightness::levelChanged);
        QTRY_COMPARE(brightness.displays().size(), 2);
        QCOMPARE(brightness.displays().at(0)->label(), u"Tela"_s);    // a integrada vem primeiro
        QCOMPARE(brightness.displays().at(0)->ratio(), 0.5);
        brightness.set(0, 0.25);
        QTRY_COMPARE(internal.value, 50);
        QTRY_COMPARE(brightness.displays().at(0)->ratio(), 0.25);
        QCOMPARE(external.value, 100);
        brightness.set(0, 7);     // fora da faixa
        QTRY_COMPARE(internal.value, 200);
        QTRY_COMPARE(brightness.displays().at(0)->ratio(), 1.0);
        brightness.set(9, 0.5);   // tela que não existe
        emit displays.BrightnessChanged(u"display1"_s, 20, {}, {});    // tecla do notebook
        QTRY_COMPARE(brightness.displays().at(0)->ratio(), 0.1);
        QCOMPARE(level.count(), 3);  // dois ajustes locais e uma tecla externa
        QCOMPARE(level.last().at(0).toInt(), 10);
        bus.unregisterService(u"org.kde.ScreenBrightness"_s);
    }

    void sessionActions()
    {
        FakeLogind logind;
        FakeShutdown shutdown;
        QDBusConnection bus = QDBusConnection::sessionBus();
        QVERIFY(bus.registerObject(u"/org/freedesktop/login1"_s, &logind, QDBusConnection::ExportAllSlots));
        QVERIFY(QDBusConnection::systemBus().registerObject(u"/org/freedesktop/login1"_s, &logind, QDBusConnection::ExportAllSlots));
        QVERIFY(QDBusConnection::systemBus().registerService(u"org.freedesktop.login1"_s));
        QVERIFY(bus.registerObject(u"/Shutdown"_s, &shutdown, QDBusConnection::ExportAllSlots));
        QVERIFY(bus.registerService(u"org.kde.Shutdown"_s));
        Session session;
        QTRY_VERIFY(session.canSuspend() && session.canPowerOff());
        QVERIFY(!session.canReboot());
        session.suspend();
        QTRY_COMPARE(logind.suspended, 1);
        QTRY_VERIFY(!session.pending());
        QSignalSpy failed(&session, &Session::operationFailed);
        session.logout();
        QTRY_COMPARE(shutdown.calls, (QStringList{u"logout"_s}));
        QTRY_VERIFY(!session.pending());
        session.reboot(); // CanReboot=no: back end also enforces the capability.
        QCOMPARE(failed.count(), 1);
        session.powerOff();
        QTRY_COMPARE(shutdown.calls, (QStringList{u"logout"_s, u"shutdown"_s}));
        QTRY_VERIFY(!session.pending());
        bus.unregisterService(u"org.kde.Shutdown"_s);
        session.logout();
        QTRY_COMPARE(failed.count(), 2);
        QTRY_VERIFY(!session.pending());
        QDBusConnection::systemBus().unregisterService(u"org.freedesktop.login1"_s);
        QTRY_VERIFY(!session.canSuspend() && !session.canPowerOff());
    }

    void wallpaper()
    {
        const QStringList files{u"/x/1920x1080.png"_s, u"/x/3840x2160.png"_s, u"/x/1280x720.png"_s};
        QCOMPARE(Wallpaper::bestImage(files, {1366, 768}), u"/x/1920x1080.png"_s);
        QCOMPARE(Wallpaper::bestImage(files, {2560, 1440}), u"/x/3840x2160.png"_s);
        QCOMPARE(Wallpaper::bestImage(files, {7680, 4320}), u"/x/3840x2160.png"_s);
        QCOMPARE(Wallpaper::bestImage({}, {1, 1}), QString());

        // Configuração do Plasma: ignora painéis e aceita URL
        const QString image = QDir::homePath() + "/foto.png"_L1;
        QFile(image).open(QIODevice::WriteOnly);
        const QString path = QDir::homePath() + "/appletsrc"_L1;
        KConfig config(path, KConfig::SimpleConfig);
        KConfigGroup all = config.group(u"Containments"_s);
        all.group(u"2"_s).writeEntry("plugin", "org.kde.panel");
        KConfigGroup desktop = all.group(u"10"_s);
        desktop.writeEntry("wallpaperplugin", "org.kde.image");
        desktop.group(u"Wallpaper"_s).group(u"org.kde.image"_s).group(u"General"_s).writeEntry("Image", QUrl::fromLocalFile(image).toString());
        config.sync();
        QCOMPARE(Wallpaper::fromPlasmaConfig(path), image);
        QCOMPARE(Wallpaper::fromPlasmaConfig(u"/nao/existe"_s), QString());
        QCOMPARE(Wallpaper::image(image, {10, 10}, true), QUrl::fromLocalFile(image));
    }

    void nativeWallpaper()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(u"imagem com espaço.png"_s);
        QImage picture(16, 16, QImage::Format_RGB32);
        picture.fill(Qt::blue);
        QVERIFY(picture.save(path));
        Wallpaper wallpaper(nullptr);
        QSignalSpy changes(&wallpaper, &Wallpaper::changed);
        QVERIFY(wallpaper.setSource(path));
        QCOMPARE(wallpaper.source(), path);
        QCOMPARE(changes.count(), 1);
        QVERIFY(!wallpaper.setSource(dir.filePath(u"inexistente.png"_s)));
        QVERIFY(!wallpaper.setSource(u"https://example.invalid/papel.png"_s));
        QCOMPARE(wallpaper.source(), path);
        Wallpaper next(nullptr);
        QCOMPARE(next.source(), path);
    }

    void themeDefaultsForNewUsers()
    {
        const QString data = qEnvironmentVariable("TEST_SYSTEM_DATA");
        QDir().mkpath(data + "/plasma/look-and-feel/org.teste/contents"_L1);
        QDir().mkpath(data + "/color-schemes"_L1);
        QDir().mkpath(qEnvironmentVariable("XDG_CONFIG_DIRS"));
        const auto write = [](const QString &path, const QByteArray &text) {
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write(text);
        };
        write(qEnvironmentVariable("XDG_CONFIG_DIRS") + "/kdeglobals"_L1, "[KDE]\nLookAndFeelPackage=org.teste\n");
        write(data + "/plasma/look-and-feel/org.teste/contents/defaults"_L1,
              "[kdeglobals][General]\nColorScheme=Teste\n\n[kdeglobals][Icons]\nTheme=Icones\n\n[kwinrc][org.kde.kdecoration2]\ntheme=t\n");
        write(data + "/color-schemes/Teste.colors"_L1, "[Colors:Window]\nBackgroundNormal=1,2,3\n\n[General]\nName=Teste\n");
        const QString folder = QDir::homePath() + "/padroes"_L1;
        QVERIFY(ThemeDefaults::prepare(folder));
        const KConfig globals(folder + "/kdeglobals"_L1, KConfig::SimpleConfig);
        QCOMPARE(globals.group(u"Icons"_s).readEntry("Theme"), u"Icones"_s);
        QCOMPARE(globals.group(u"Colors:Window"_s).readEntry("BackgroundNormal"), u"1,2,3"_s);
        QCOMPARE(KConfig(folder + "/kwinrc"_L1, KConfig::SimpleConfig).group(u"org.kde.kdecoration2"_s).readEntry("theme"), u"t"_s);
        QVERIFY(!QFile::exists(QDir::homePath() + "/.config/kdeglobals"_L1));    // nada na configuração do usuário
    }
};

QTEST_MAIN(TestSystem)
#include "tst_system.moc"
