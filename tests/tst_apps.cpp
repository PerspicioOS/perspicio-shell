// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "apps/launchermodel.h"

#include <KSycoca>

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTest>

using namespace Qt::StringLiterals;

static void writeEntry(const QString &folder, const QString &name, const QByteArray &body)
{
    QVERIFY(QDir().mkpath(folder));
    QFile file(folder + u'/' + name);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("[Desktop Entry]\nType=Application\n" + body);
}

// Entradas .desktop de verdade, lidas pelo KService, nos três lugares de onde vêm os aplicativos
class TestApps : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase()
    {
        const QString system = qEnvironmentVariable("TEST_SYSTEM_DATA");
        const QString user = qEnvironmentVariable("XDG_DATA_HOME");
        QVERIFY(!system.isEmpty() && !user.isEmpty());
        // O KService monta a lista a partir do menu do desktop (no sistema, plasma-applications.menu)
        const QString menus = qEnvironmentVariable("XDG_CONFIG_DIRS") + "/menus"_L1;
        QVERIFY(QDir().mkpath(menus));
        QFile menu(menus + "/applications.menu"_L1);
        QVERIFY(menu.open(QIODevice::WriteOnly));
        menu.write("<!DOCTYPE Menu PUBLIC \"-//freedesktop//DTD Menu 1.0//EN\" \"http://www.freedesktop.org/standards/menu-spec/1.0/menu.dtd\">"
                   "<Menu><Name>Applications</Name><DefaultAppDirs/><Include><All/></Include></Menu>");
        menu.close();
        const QString flatpak = system + "/../flatpak/share"_L1;
        writeEntry(system + "/applications"_L1, u"meueditor.desktop"_s,
                   "Name=Editor Fácil\nGenericName=Editor de texto\nKeywords=nota;escrever;\nExec=meueditor %U\nIcon=meueditor\n");
        writeEntry(system + "/applications"_L1, u"escondido.desktop"_s, "Name=Escondido\nExec=true\nNoDisplay=true\n");
        writeEntry(system + "/applications"_L1, u"so-gnome.desktop"_s, "Name=Só no GNOME\nExec=true\nOnlyShowIn=GNOME;\n");
        writeEntry(system + "/applications"_L1, u"antigo.desktop"_s, "Name=Programa Antigo\nExec=/opt/antigo/Antigo\nStartupWMClass=AntigoWM\n");
        writeEntry(flatpak + "/applications"_L1, u"org.exemplo.Musica.desktop"_s,
                   "Name=Música\nExec=/usr/bin/flatpak run --branch=stable org.exemplo.Musica\nIcon=org.exemplo.Musica\nX-Flatpak=org.exemplo.Musica\n");
        writeEntry(user + "/applications"_L1, u"pstore-appimage-jogo.desktop"_s,
                   "Name=Jogo\nExec=\"/home/ana/Aplicativos/Jogo 1.0.AppImage\" %F\nIcon=pstore-appimage-jogo\n");
        qputenv("XDG_DATA_DIRS", system.toUtf8() + ':' + flatpak.toUtf8());
        KSycoca::self()->ensureCacheValid();
    }

    void listsDebFlatpakAndAppImage()
    {
        QStringList names;
        const QList<AppInfo> apps = AppCatalog::instance()->all();
        for (const AppInfo &app : apps)
            names.append(app.name);
        QCOMPARE(names, (QStringList{u"Editor Fácil"_s, u"Jogo"_s, u"Música"_s, u"Programa Antigo"_s}));
        QCOMPARE(AppCatalog::instance()->find(u"org.exemplo.Musica.desktop"_s).icon, u"org.exemplo.Musica"_s);
    }

    void searches()
    {
        LauncherModel model;
        QCOMPARE(model.count(), 4);
        const auto first = [&model](const QString &query) {
            model.setQuery(query);
            return model.count() ? model.index(0).data(LauncherModel::NameRole).toString() : QString();
        };
        QCOMPARE(first(u"facil"_s), u"Editor Fácil"_s);     // sem acento
        QCOMPARE(first(u"MUSICA"_s), u"Música"_s);
        QCOMPARE(first(u"nota"_s), u"Editor Fácil"_s);      // palavra-chave
        QCOMPARE(first(u"nada disso"_s), QString());
        QCOMPARE(first(u"escond"_s), QString());
        model.setQuery({});
        QCOMPARE(model.count(), 4);
    }

    void resolvesWindows()
    {
        const AppCatalog *catalog = AppCatalog::instance();
        QCOMPARE(catalog->resolve(u"org.exemplo.Musica"_s), u"org.exemplo.Musica.desktop"_s);
        QCOMPARE(catalog->resolve(u"meueditor.desktop"_s), u"meueditor.desktop"_s);
        QCOMPARE(catalog->resolve(u"antigowm"_s), u"antigo.desktop"_s);              // StartupWMClass
        QCOMPARE(catalog->resolve(u"xyz"_s, u"antigo"_s), u"antigo.desktop"_s);      // nome do recurso no X11
        QCOMPARE(catalog->resolve(u"desconhecido"_s), QString());
        QCOMPARE(catalog->resolve({}), QString());
    }

    void noticesInstalledApps()
    {
        LauncherModel model;
        QSignalSpy spy(AppCatalog::instance(), &AppCatalog::changed);
        QVERIFY(AppCatalog::instance()->find(u"novo.desktop"_s).id.isEmpty());
        QVERIFY(AppCatalog::instance()->resolve(u"novo"_s).isEmpty());
        QTest::qWait(2000);    // o KService não procura mudanças duas vezes no mesmo segundo e meio
        writeEntry(qEnvironmentVariable("XDG_DATA_HOME") + "/applications"_L1, u"novo.desktop"_s, "Name=Novo\nExec=novo\n");
        KSycoca::self()->ensureCacheValid();    // na sessão, quem dispara isto é o kded6
        QTRY_VERIFY(spy.count() > 0);
        QTRY_COMPARE(model.count(), 5);
        QCOMPARE(AppCatalog::instance()->find(u"novo.desktop"_s).name, u"Novo"_s);
        QCOMPARE(AppCatalog::instance()->resolve(u"novo"_s), u"novo.desktop"_s);
    }

    void launchFailureIsReported()
    {
        QSignalSpy spy(AppCatalog::instance(), &AppCatalog::launchFailed);
        AppCatalog::instance()->launch(u"nao-existe.desktop"_s);
        QCOMPARE(spy.count(), 1);
    }
};

QTEST_MAIN(TestApps)
#include "tst_apps.moc"
