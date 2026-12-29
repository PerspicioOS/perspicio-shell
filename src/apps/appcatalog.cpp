// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "apps/appcatalog.h"

#include <KApplicationTrader>
#include <KIO/ApplicationLauncherJob>
#include <KService>
#include <KSycoca>

#include <QCollator>
#include <QFileInfo>
#include <QProcess>

using namespace Qt::StringLiterals;

static QString serviceId(const KService::Ptr &service)
{
    return service->menuId().isEmpty() ? service->storageId() : service->menuId();
}

static KService::Ptr serviceFor(const QString &id)
{
    if (id.isEmpty())
        return {};
    if (const KService::Ptr service = KService::serviceByMenuId(id))
        return service;
    return KService::serviceByStorageId(id);
}

static QString programName(const KService::Ptr &service)
{
    const QStringList parts = QProcess::splitCommand(service->exec());
    return parts.isEmpty() ? QString() : QFileInfo(parts.constFirst()).fileName();
}

static qsizetype stringCost(const QString &str)
{
    return 32 + str.size() * qsizetype(sizeof(QChar));
}

static qsizetype appCost(const AppInfo &app)
{
    qsizetype bytes = 128 + stringCost(app.id) + stringCost(app.name) + stringCost(app.generic)
        + stringCost(app.icon) + stringCost(app.command);
    for (const auto &keyword : app.keywords)
        bytes += stringCost(keyword) + sizeof(QString);
    return bytes;
}

static AppInfo infoFor(const KService::Ptr &service)
{
    return {serviceId(service), service->name(), service->genericName(), service->icon(),
            programName(service), service->keywords()};
}

AppCatalog::AppCatalog(QObject *parent)
    : QObject(parent)
{
    connect(KSycoca::self(), &KSycoca::databaseChanged, this, [this] {
        m_resolved.clear();
        m_info.clear();
        m_cachedApps = {};
        m_catalogCached = false;
        emit changed();
    });
}

AppCatalog *AppCatalog::instance()
{
    static AppCatalog *catalog = new AppCatalog(qApp);
    return catalog;
}

QList<AppInfo> AppCatalog::all() const
{
    // A chamada é feita apenas ao abrir/atualizar o lançador, não a cada tecla.
    KSycoca::self()->ensureCacheValid();
    if (m_catalogCached)
        return m_cachedApps;
    // O KApplicationTrader já respeita NoDisplay, Hidden, TryExec e OnlyShowIn/NotShowIn
    const KService::List services = KApplicationTrader::query([](const KService::Ptr &service) {
        return !service->noDisplay() && !service->exec().isEmpty();
    });
    QList<AppInfo> apps;
    apps.reserve(services.size());
    for (const KService::Ptr &service : services)
        apps.append(infoFor(service));

    QCollator collator;
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    collator.setNumericMode(true);
    std::stable_sort(apps.begin(), apps.end(), [&collator](const AppInfo &a, const AppInfo &b) {
        return collator.compare(a.name, b.name) < 0;
    });
    qsizetype cost = 0;
    for (const auto &app : std::as_const(apps)) {
        cost += appCost(app);
        if (cost > catalogBudget)
            break;
    }
    if (cost <= catalogBudget) {
        m_cachedApps = apps;
        m_catalogCached = true;
    }
    return apps;
}

AppInfo AppCatalog::find(const QString &id) const
{
    if (const AppInfo *cached = m_info.object(id))
        return *cached;
    const KService::Ptr service = serviceFor(id);
    const AppInfo app = service ? infoFor(service) : AppInfo();
    const qsizetype cost = appCost(app) + stringCost(id);
    if (!id.isEmpty() && id.size() <= 4096 && cost <= m_info.maxCost())
        m_info.insert(id, new AppInfo(app), cost);
    return app;
}

QString AppCatalog::resolve(const QString &windowAppId, const QString &resourceName) const
{
    if (windowAppId.isEmpty() && resourceName.isEmpty())
        return {};
    // Prefixing length makes pairs unambiguous; never retain oversized keys.
    const bool cacheable = windowAppId.size() <= 4096 && resourceName.size() <= 4096;
    const QString cacheKey = cacheable ? QString::number(windowAppId.size()) + u':' + windowAppId + resourceName : QString();
    if (cacheable) {
        if (const QString *cached = m_resolved.object(cacheKey))
            return *cached;
    }

    QStringList names;
    for (QString name : {windowAppId, resourceName}) {
        if (name.startsWith(u'/'))                       // alguns aplicativos informam o caminho
            name = QFileInfo(name).fileName();
        if (name.endsWith(".desktop"_L1))
            name.chop(8);
        if (!name.isEmpty() && !names.contains(name))
            names.append(name);
    }

    KService::Ptr found;
    for (const QString &name : std::as_const(names)) {
        found = KService::serviceByDesktopName(name);
        if (!found)
            found = KService::serviceByDesktopName(name.toLower());
        if (found)
            break;
    }
    // Consulta uma só vez os serviços para os caminhos alternativos, mantendo
    // a prioridade original: StartupWMClass, comando, nome e ordem do KService.
    if (!found && !names.isEmpty()) {
        const KService::List services = KApplicationTrader::query([](const KService::Ptr &) { return true; });
        for (int step = 0; step < 2 && !found; ++step) {
            for (const QString &name : std::as_const(names)) {
                const auto it = std::find_if(services.cbegin(), services.cend(), [&](const KService::Ptr &service) {
                    const QString candidate = step == 0 ? service->property<QString>(u"StartupWMClass"_s)
                                                        : programName(service);
                    return candidate.compare(name, Qt::CaseInsensitive) == 0;
                });
                if (it != services.cend()) {
                    found = *it;
                    break;
                }
            }
        }
    }
    const QString id = found ? serviceId(found) : QString();
    const qsizetype cost = 64 + stringCost(cacheKey) + stringCost(id);
    if (cacheable && cost <= m_resolved.maxCost())
        m_resolved.insert(cacheKey, new QString(id), cost);
    return id;
}

void AppCatalog::launch(const QString &id)
{
    const KService::Ptr service = serviceFor(id);
    if (!service) {
        emit launchFailed(id, tr("O aplicativo não está mais instalado."));
        return;
    }
    // O KIO cuida do que é padrão no desktop: campos %U, Terminal=true, ativação por D-Bus, aviso
    // de abertura e o escopo do systemd de cada aplicativo
    auto *job = new KIO::ApplicationLauncherJob(service);
    connect(job, &KJob::result, this, [this, job, name = service->name()] {
        if (job->error() && job->error() != KJob::KilledJobError)
            emit launchFailed(name, job->errorString());
    });
    job->start();
}

QStringList AppCatalog::defaultPinned() const
{
    QStringList ids;
    const auto pick = [&ids](std::initializer_list<const char *> names) {
        for (const char *name : names) {
            if (const KService::Ptr service = KService::serviceByDesktopName(QString::fromLatin1(name))) {
                ids.append(serviceId(service));
                return;
            }
        }
    };
    // Mesma escolha do painel do Perspicio Branding
    pick({"fine", "org.kde.dolphin"});
    pick({"vox", "org.kde.konsole"});
    pick({"pstore", "org.kde.discover"});
    pick({"pconfig", "systemsettings"});
    if (const KService::Ptr browser = KApplicationTrader::preferredService(u"x-scheme-handler/https"_s))
        ids.append(serviceId(browser));
    ids.removeDuplicates();
    return ids;
}
