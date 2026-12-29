// SPDX-License-Identifier: MIT
#include "apps/launchermodel.h"
#include "core/text.h"
#include "ui/iconprovider.h"

#include <QAbstractItemModelTester>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QPersistentModelIndex>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <random>

using namespace Qt::StringLiterals;

class Catalog : public AppCatalog
{
public:
    QList<AppInfo> apps;
    QString launched;
    QList<AppInfo> all() const override { return apps; }
    void launch(const QString &id) override { launched = id; }
};

class TestOptimization : public QObject
{
    Q_OBJECT
private slots:
    void normalizationMatchesOriginal()
    {
        const QStringList cases{u" ASCII TEST  "_s, u""_s, u"MÚSICA e ÁLBUM"_s, u"Ắ Ễ Î"_s,
                                 u"ﬃ"_s, u"K"_s, u"ΣΊΓΜΑ"_s, u"á"_s,
                                 u"中文 العربية"_s, u"😀"_s, u"	  line\n"_s};
        for (const auto &input : cases) {
            const QString decomposed = input.normalized(QString::NormalizationForm_KD).toLower();
            QString original;
            for (const QChar c : decomposed)
                if (c.category() != QChar::Mark_NonSpacing) original.append(c);
            QCOMPARE(Text::normalized(input), original.trimmed());
        }
    }

    void resultMatchesReference()
    {
        Catalog catalog;
        const QStringList names{u"Álbum"_s, u"Editor de áudio"_s, u"Editor de texto"_s, u"Fotos"_s,
                                u"Música"_s, u"Pasta de notas"_s, u"Texto fácil"_s};
        for (int i = 0; i < 140; ++i)
            catalog.apps.append({QString::number(i), names.at(i % names.size()) + u" "_s + QString::number(i),
                                 i % 2 ? u"utilitário de imagens"_s : u"vídeo"_s,
                                 u"icon"_s, i % 3 ? u"editor"_s : u"music"_s,
                                 {u"documentos"_s, i % 4 ? u"nota"_s : u"imagem"_s}});
        LauncherModel model(&catalog, nullptr);
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        const auto verify = [&](const QString &query) {
            model.setQuery(query);
            const auto words = Text::normalized(query).split(u' ', Qt::SkipEmptyParts);
            QList<QPair<int, int>> results;
            for (int i = 0; i < catalog.apps.size(); ++i) {
                const auto &app = catalog.apps.at(i);
                QStringList keys;
                for (const auto &key : app.keywords) keys.append(Text::normalized(key));
                const Text::AppText text{Text::normalized(app.name), Text::normalized(app.generic),
                                         keys, Text::normalized(app.command)};
                const int score = words.isEmpty() ? 1 : Text::matchScore(words, text);
                if (score > 0) results.append({score, i});
            }
            std::stable_sort(results.begin(), results.end(), [](auto a, auto b) { return a.first > b.first; });
            QCOMPARE(model.count(), results.size());
            for (int i = 0; i < results.size(); ++i)
                QCOMPARE(model.appId(i), catalog.apps.at(results.at(i).second).id);
        };
        const QStringList queries{u"e"_s, u"ed"_s, u"edi"_s, u"editor"_s, u"editor de"_s, u"editor de á"_s,
            u"editor de audio"_s, u"editor de"_s, u"editor texto"_s, u"  EDITOR   "_s, u"nota"_s,
            u"notas"_s, u"música"_s, u"music"_s, u"vídeo"_s, u"video imagem"_s, u"i"_s, u""_s};
        for (const auto &query : queries) verify(query);
        std::mt19937 random(12345);
        for (int i = 0; i < 100; ++i)
            verify(queries.at(random() % queries.size()));
        // Catalog changes invalidate the old candidate indices.
        catalog.apps.removeAt(0);
        catalog.apps.append({u"novo"_s, u"Editor novo"_s, {}, u"icon"_s, u"editor"_s, {}});
        emit catalog.changed();
        verify(u"editor"_s);
        model.launch(0);
        QCOMPARE(catalog.launched, model.appId(0));
    }

    void retainedRowsAndEquivalentQueries()
    {
        Catalog catalog;
        catalog.apps = {{u"1"_s, u"Álbum"_s, {}, {}, {}, {}},
                        {u"2"_s, u"Álbum de fotos"_s, {}, {}, {}, {}},
                        {u"3"_s, u"Texto"_s, {}, {}, {}, {}}};
        LauncherModel model(&catalog, nullptr);
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        QPersistentModelIndex first(model.index(0));
        QSignalSpy resets(&model, &QAbstractItemModel::modelReset);
        QSignalSpy removed(&model, &QAbstractItemModel::rowsRemoved);
        QSignalSpy inserted(&model, &QAbstractItemModel::rowsInserted);
        model.setQuery(u"album"_s);
        QCOMPARE(model.count(), 2);
        QCOMPARE(removed.count(), 1);
        QVERIFY(first.isValid());
        QCOMPARE(first.data(LauncherModel::AppIdRole).toString(), u"1"_s);
        model.setQuery(u" ÁLBUM "_s);
        QCOMPARE(resets.count(), 0);
        QCOMPARE(removed.count(), 1);
        model.setQuery({});
        QCOMPARE(model.count(), 3);
        QCOMPARE(inserted.count(), 1);
    }

    void iconCacheIsBoundedAndInvalidated()
    {
        IconProvider provider;
        QSize actual;
        for (int i = 0; i < 400; ++i) {
            const auto pixmap = provider.requestPixmap(u"missing-icon-%1"_s.arg(i), &actual, {128, 128});
            QVERIFY(!pixmap.isNull());
            QVERIFY(provider.cacheCost() <= IconProvider::budget);
        }
        QVERIFY(provider.cacheCount() > 0 && provider.cacheCount() < 400);
        emit AppCatalog::instance()->changed();
        QCOMPARE(provider.cacheCount(), 0);
        provider.requestPixmap(u"application-x-executable"_s, &actual, {48, 48});
        QVERIFY(provider.cacheCost() > 0);
        provider.invalidate();
        QCOMPARE(provider.cacheCost(), 0);
    }

    void iconsRespectThemeAndFileChanges()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto makeTheme = [&](const QString &name, const QColor &color) {
            const QString folder = dir.filePath(name);
            QVERIFY(QDir().mkpath(folder + u"/48x48/apps"_s));
            QFile index(folder + u"/index.theme"_s);
            QVERIFY(index.open(QIODevice::WriteOnly));
            index.write("[Icon Theme]\nName=Test\nComment=Test\nDirectories=48x48/apps\n"
                        "[48x48/apps]\nSize=48\nType=Fixed\nContext=Applications\n");
            index.close();
            QImage image(48, 48, QImage::Format_RGB32);
            image.fill(color);
            QVERIFY(image.save(folder + u"/48x48/apps/tst-shell-icon.png"_s));
        };
        makeTheme(u"test-red"_s, Qt::red);
        makeTheme(u"test-blue"_s, Qt::blue);
        const auto previousTheme = QIcon::themeName();
        const auto previousPaths = QIcon::themeSearchPaths();
        QIcon::setThemeSearchPaths({dir.path()});
        QIcon::setThemeName(u"test-red"_s);
        IconProvider provider;
        QCOMPARE(provider.requestPixmap(u"tst-shell-icon?generation=1"_s, nullptr, {48, 48}).toImage().pixelColor(24, 24), QColor(Qt::red));
        QCOMPARE(provider.cacheCount(), 1);
        QIcon::setThemeName(u"test-blue"_s);
        QCOMPARE(provider.requestPixmap(u"tst-shell-icon?generation=2"_s, nullptr, {48, 48}).toImage().pixelColor(24, 24), QColor(Qt::blue));
        QCOMPARE(provider.cacheCount(), 1);

        const QString file = dir.filePath(u"local.png"_s);
        QImage image(48, 48, QImage::Format_RGB32);
        image.fill(Qt::green);
        QVERIFY(image.save(file));
        QCOMPARE(provider.requestPixmap(file + u"?generation=3"_s, nullptr, {48, 48}).toImage().pixelColor(24, 24), QColor(Qt::green));
        image.fill(Qt::yellow);
        QVERIFY(image.save(file));
        QCOMPARE(provider.requestPixmap(file + u"?generation=3"_s, nullptr, {48, 48}).toImage().pixelColor(24, 24), QColor(Qt::yellow));
        QCOMPARE(provider.cacheCount(), 1); // file icons never retained by this cache
        QIcon::setThemeSearchPaths(previousPaths);
        QIcon::setThemeName(previousTheme);
    }
};

QTEST_MAIN(TestOptimization)
#include "tst_optimization.moc"
