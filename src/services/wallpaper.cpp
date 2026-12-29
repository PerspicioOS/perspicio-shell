// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "services/wallpaper.h"
#include "core/settings.h"
#include <QCoreApplication>
#include <QImageReader>
#include <QQmlEngine>

#include <KConfig>
#include <KConfigGroup>

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

// Caminho de um papel de parede informado como caminho, URL ou só pelo nome ("Perspicio-Dark")
static QString located(const QString &value)
{
    if (value.isEmpty())
        return {};
    QString path = value.startsWith("file:"_L1) ? QUrl(value).toLocalFile() : value;
    if (!path.startsWith(u'/'))
        path = QStandardPaths::locate(QStandardPaths::GenericDataLocation, u"wallpapers/"_s + path,
                                      QStandardPaths::LocateFile | QStandardPaths::LocateDirectory);
    while (path.endsWith(u'/'))
        path.chop(1);
    return QFileInfo::exists(path) ? path : QString();
}

Wallpaper::Wallpaper(QObject *parent)
    : QObject(parent)
    , m_config(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
               + "/plasma-org.kde.plasma.desktop-appletsrc"_L1)
{
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, &Wallpaper::reload);
    reload();
}

Wallpaper *Wallpaper::instance()
{
    static Wallpaper *wallpaper = new Wallpaper(qApp);
    return wallpaper;
}

Wallpaper *Wallpaper::create(QQmlEngine *, QJSEngine *)
{
    QQmlEngine::setObjectOwnership(instance(), QQmlEngine::CppOwnership);
    return instance();
}

bool Wallpaper::setSource(const QString &path)
{
    // Só arquivos locais e pacotes com imagem legível. Nunca grava no Plasma.
    const QFileInfo info(path);
    if (!info.isAbsolute() || !info.exists())
        return false;
    const QString normalized = QDir::cleanPath(info.absoluteFilePath());
    const QUrl candidate = image(normalized, {1920, 1080}, false);
    if (candidate.isEmpty() || !QImageReader(candidate.toLocalFile()).canRead())
        return false;
    if (!Settings::instance().setWallpaper(normalized))
        return false;
    reload();
    return true;
}

QString Wallpaper::fromPlasmaConfig(const QString &path)
{
    if (!QFileInfo::exists(path))
        return {};
    const KConfig config(path, KConfig::SimpleConfig);
    const KConfigGroup containments = config.group(u"Containments"_s);
    QStringList ids = containments.groupList();
    std::sort(ids.begin(), ids.end(), [](const QString &a, const QString &b) { return a.toInt() < b.toInt(); });
    for (const QString &id : std::as_const(ids)) {
        const KConfigGroup containment = containments.group(id);
        if (containment.readEntry("wallpaperplugin") != "org.kde.image"_L1)
            continue;
        const KConfigGroup general = containment.group(u"Wallpaper"_s).group(u"org.kde.image"_s).group(u"General"_s);
        if (const QString image = located(general.readPathEntry("Image", QString())); !image.isEmpty())
            return image;
    }
    return {};
}

void Wallpaper::reload()
{
    // O KDE regrava o arquivo (apaga e cria outro), então ele precisa ser observado de novo
    if (QFileInfo::exists(m_config) && !m_watcher.files().contains(m_config))
        m_watcher.addPath(m_config);

    QString source = located(Settings::instance().wallpaper());
    if (source.isEmpty())
        source = fromPlasmaConfig(m_config);
    if (source.isEmpty()) {
        const KConfig globals(u"kdeglobals"_s);
        const QString theme = globals.group(u"KDE"_s).readEntry("LookAndFeelPackage", QString());
        const QString defaults = QStandardPaths::locate(QStandardPaths::GenericDataLocation,
                                                        u"plasma/look-and-feel/%1/contents/defaults"_s.arg(theme));
        if (!theme.isEmpty() && !defaults.isEmpty())
            source = located(KConfig(defaults, KConfig::SimpleConfig).group(u"Wallpaper"_s).readEntry("Image"));
    }
    for (const QString &name : {u"Perspicio-Dark"_s, u"Next"_s}) {
        if (source.isEmpty())
            source = located(name);
    }
    if (source != m_source) {
        m_source = source;
        emit changed();
    }
}

QString Wallpaper::bestImage(const QStringList &files, const QSize &size)
{
    // A menor imagem que cobre a tela; se nenhuma cobre, a maior
    static const QRegularExpression pattern(u"^(\\d+)x(\\d+)\\."_s);
    QString best;
    qint64 bestArea = 0;
    bool bestCovers = false;
    for (const QString &file : files) {
        const QRegularExpressionMatch match = pattern.match(QFileInfo(file).fileName());
        const int width = match.captured(1).toInt(), height = match.captured(2).toInt();
        const qint64 area = qint64(width) * height;
        const bool covers = width >= size.width() && height >= size.height();
        if (best.isEmpty() || (covers && !bestCovers) || (covers == bestCovers && (covers ? area < bestArea : area > bestArea))) {
            best = file;
            bestArea = area;
            bestCovers = covers;
        }
    }
    return best;
}

QUrl Wallpaper::image(const QString &source, const QSize &size, bool dark)
{
    if (source.isEmpty())
        return {};
    if (QFileInfo(source).isFile())
        return QUrl::fromLocalFile(source);
    QStringList folders{source + "/contents/images"_L1};
    if (dark)
        folders.prepend(source + "/contents/images_dark"_L1);
    for (const QString &folder : std::as_const(folders)) {
        QStringList files;
        const QFileInfoList list = QDir(folder).entryInfoList({u"*.png"_s, u"*.jpg"_s, u"*.jpeg"_s, u"*.webp"_s, u"*.jxl"_s, u"*.avif"_s},
                                                              QDir::Files, QDir::Name);
        for (const QFileInfo &file : list)
            files.append(file.absoluteFilePath());
        if (const QString best = bestImage(files, size); !best.isEmpty())
            return QUrl::fromLocalFile(best);
    }
    return {};
}
