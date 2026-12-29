// SPDX-License-Identifier: MIT
// Reproducible local benchmark, without KWin, D-Bus or real applications.
#include "apps/launchermodel.h"
#include "core/settings.h"
#include "windows/dockmodel.h"
#include <QElapsedTimer>
#include <QDir>
#include <KSycoca>
#include <fstream>
#include <string>
#include <QFile>
#include <QSignalSpy>
#include <QTest>
#include <QTextStream>
#include <algorithm>

using namespace Qt::StringLiterals;

class BenchCatalog : public AppCatalog
{
public:
    QList<AppInfo> entries;
    mutable int resolves = 0, finds = 0, loads = 0;
    QList<AppInfo> all() const override { ++loads; return entries; }
    AppInfo find(const QString &id) const override
    {
        ++finds;
        const auto it = std::find_if(entries.cbegin(), entries.cend(), [&](const AppInfo &a) { return a.id == id; });
        return it == entries.cend() ? AppInfo() : *it;
    }
    QString resolve(const QString &appId, const QString & = {}) const override
    {
        ++resolves;
        return appId;
    }
    void launch(const QString &) override {}
};

class BenchWindows : public WindowSource
{
public:
    QList<WindowInfo> list;
    QList<WindowInfo> windows() const override { return list; }
    void activate(quint64) override {}
    void minimize(quint64) override {}
    void close(quint64) override {}
};

static qint64 pssKiB()
{
    std::ifstream file("/proc/self/smaps_rollup");
    std::string line;
    while (std::getline(file, line)) {
        if (line.rfind("Pss:", 0) == 0)
            return QString::fromStdString(line.substr(4)).trimmed().section(u' ', 0, 0).toLongLong();
    }
    return -1;
}

static void fillCatalog(BenchCatalog &c, int count)
{
    c.entries.reserve(count);
    for (int i = 0; i < count; ++i) {
        const QString number = QStringLiteral("%1").arg(i, 5, 10, QLatin1Char('0'));
        c.entries.append({u"app"_s + number + u".desktop"_s, u"Aplicativo "_s + number,
                          i % 4 == 0 ? u"Editor de imagens"_s : u"Ferramenta de texto"_s,
                          u"application-x-executable"_s, u"app"_s + number,
                          {u"utilitário"_s, i % 5 == 0 ? u"fotografia"_s : u"documentos"_s}});
    }
}

class TestPerformance : public QObject
{
    Q_OBJECT
private slots:
    void launcher_data()
    {
        QTest::addColumn<int>("size");
        QTest::newRow("1000") << 1000;
        QTest::newRow("10000") << 10000;
    }
    void launcher()
    {
        QFETCH(int, size);
        BenchCatalog catalog;
        fillCatalog(catalog, size);
        const qint64 before = pssKiB();
        QElapsedTimer timer;
        timer.start();
        LauncherModel model(&catalog, nullptr);
        const double load = timer.nsecsElapsed() / 1e6;
        QCOMPARE(model.count(), size);
        const QStringList queries{u"a"_s, u"ap"_s, u"apl"_s, u"apli"_s, u"aplicativo"_s,
                                  u"aplicativo 0"_s, u"aplicativo 00"_s, u"aplicativo 000"_s,
                                  u"aplicativo 0000"_s, u"aplicativo 00000"_s,
                                  u"editor"_s, u"editor imagens"_s, u"fotografia"_s, u"não existe"_s, QString()};
        QSignalSpy resets(&model, &QAbstractItemModel::modelReset);
        QList<double> runs;
        for (int run = 0; run < 9; ++run) {
            timer.start();
            for (const auto &query : queries)
                model.setQuery(query);
            runs.append(timer.nsecsElapsed() / 1e6);
            QCOMPARE(model.count(), size);
        }
        std::sort(runs.begin(), runs.end());
        model.setQuery(u"aplicativo 00000"_s);
        QCOMPARE(model.count(), 1);
        QCOMPARE(model.appId(0), u"app00000.desktop"_s);
        model.setQuery(u"fotografia"_s);
        QCOMPARE(model.count(), (size + 4) / 5);
        model.setQuery(u"editor imagens"_s);
        QCOMPARE(model.count(), (size + 3) / 4);
        const qint64 after = pssKiB();
        QTextStream(stdout) << "PERF launcher size=" << size << " load_ms=" << load
                            << " sequence_median_ms=" << runs.at(4) << " resets=" << resets.count()
                            << " pss_before_kib=" << before << " pss_after_kib=" << after
                            << " catalog_loads=" << catalog.loads << Qt::endl;
    }

    void reopenLauncher()
    {
        BenchCatalog catalog;
        fillCatalog(catalog, 1000);
        QList<double> times;
        qint64 afterFirst = -1, afterTen = -1;
        for (int i = 0; i < 50; ++i) {
            QElapsedTimer timer;
            timer.start();
            {
                LauncherModel model(&catalog, nullptr);
                model.setQuery(u"editor"_s);
                QCOMPARE(model.count(), 250);
            }
            times.append(timer.nsecsElapsed() / 1e6);
            if (i == 0) afterFirst = pssKiB();
            if (i == 9) afterTen = pssKiB();
        }
        std::sort(times.begin(), times.end());
        QTextStream(stdout) << "PERF reopen cycles=50 median_ms=" << times.at(25)
                            << " pss_first_kib=" << afterFirst << " pss_10_kib=" << afterTen
                            << " pss_50_kib=" << pssKiB() << Qt::endl;
    }

    void dockGeometry()
    {
        BenchCatalog catalog;
        fillCatalog(catalog, 100);
        BenchWindows windows;
        QStringList pinned;
        for (int i = 0; i < 20; ++i)
            pinned.append(catalog.entries.at(i).id);
        Settings::instance().setPinned(pinned);
        for (int i = 0; i < 50; ++i) {
            WindowInfo w;
            w.id = i + 1;
            w.appId = catalog.entries.at(i).id;
            w.title = catalog.entries.at(i).name;
            w.geometry = QRect(100, 100, 500, 400);
            w.active = i == 0;
            windows.list.append(w);
        }
        DockModel model(&catalog, &windows);
        QCOMPARE(model.count(), 50);
        QSignalSpy changed(&model, &QAbstractItemModel::dataChanged);
        catalog.finds = catalog.resolves = 0;
        QElapsedTimer timer;
        QList<double> runs;
        for (int run = 0; run < 7; ++run) {
            timer.start();
            for (int i = 0; i < 1000; ++i) {
                windows.list[0].geometry.translate(1, 0);
                emit windows.changed();
            }
            runs.append(timer.nsecsElapsed() / 1e6);
        }
        std::sort(runs.begin(), runs.end());
        QCOMPARE(changed.count(), 0);
        QCOMPARE(model.count(), 50);
        QTextStream(stdout) << "PERF dock events=7000 median_1000_ms=" << runs.at(3)
                            << " resolves=" << catalog.resolves << " finds=" << catalog.finds << Qt::endl;
        windows.list[0].title = u"Alterado"_s;
        emit windows.changed();
        QCOMPARE(changed.count(), 1);
    }
    void realCatalog()
    {
        const QString root = qEnvironmentVariable("TEST_SYSTEM_DATA");
        QVERIFY(!root.isEmpty());
        qputenv("XDG_DATA_DIRS", root.toUtf8());
        const QString menus = qEnvironmentVariable("XDG_CONFIG_DIRS") + u"/menus"_s;
        QVERIFY(QDir().mkpath(menus));
        QFile menu(menus + u"/applications.menu"_s);
        QVERIFY(menu.open(QIODevice::WriteOnly));
        menu.write("<!DOCTYPE Menu PUBLIC \"-//freedesktop//DTD Menu 1.0//EN\" \"http://www.freedesktop.org/standards/menu-spec/1.0/menu.dtd\">"
                   "<Menu><Name>Applications</Name><DefaultAppDirs/><Include><All/></Include></Menu>");
        menu.close();
        QVERIFY(QDir().mkpath(root + u"/applications"_s));
        for (int i = 0; i < 1000; ++i) {
            QFile entry(root + u"/applications/bench-%1.desktop"_s.arg(i));
            QVERIFY(entry.open(QIODevice::WriteOnly));
            entry.write(("[Desktop Entry]\nType=Application\nName=Benchmark "
                         + QByteArray::number(i) + "\nExec=bench-program-" + QByteArray::number(i)
                         + "\nStartupWMClass=BenchClass" + QByteArray::number(i)
                         + "\nIcon=application-x-executable\n"));
        }
        KSycoca::self()->ensureCacheValid();
        AppCatalog catalog;
        QElapsedTimer timer;
        timer.start();
        const auto entries = catalog.all();
        QCOMPARE(entries.size(), 1000);
        const double cold = timer.nsecsElapsed() / 1e6;
        QList<double> warm;
        for (int i = 0; i < 31; ++i) {
            timer.start();
            QCOMPARE(catalog.all().size(), 1000);
            warm.append(timer.nsecsElapsed() / 1e6);
        }
        std::sort(warm.begin(), warm.end());
        timer.start();
        for (int i = 0; i < 1000; ++i) {
            QCOMPARE(catalog.find(u"bench-1.desktop"_s).name, u"Benchmark 1"_s);
            QCOMPARE(catalog.resolve(u"BenchClass1"_s), u"bench-1.desktop"_s);
        }
        QTextStream(stdout) << "PERF catalog count=1000 first_ms=" << cold << " warm_median_ms=" << warm.at(15)
                            << " 1000_find_resolve_ms=" << timer.nsecsElapsed() / 1e6 << Qt::endl;
    }

};

QTEST_MAIN(TestPerformance)
#include "tst_performance.moc"
