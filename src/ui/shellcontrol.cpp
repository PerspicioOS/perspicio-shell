// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "ui/shellcontrol.h"

#include "apps/appcatalog.h"
#include "services/notifications.h"
#include "services/wallpaper.h"
#include <QDesktopServices>
#include <QDir>
#include <QProcess>
#include <QStandardPaths>

#include <KGlobalAccel>
#include <KWayland/Client/surface.h>
#include <KWindowEffects>

#include <QAction>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QPalette>
#include <QDBusConnection>
#include <QQmlEngine>
#include <QTimer>
#include <QWindow>

using namespace Qt::StringLiterals;

ShellControl::ShellControl(QObject *parent)
    : QObject(parent)
{
    const auto refreshIcons = [this] { ++m_iconRevision; emit iconsChanged(); };
    // Queued: the provider/cache invalidation and catalog model changes must
    // finish before any QML image requests are issued for this revision.
    connect(AppCatalog::instance(), &AppCatalog::changed, this, refreshIcons, Qt::QueuedConnection);
    connect(qGuiApp, &QGuiApplication::paletteChanged, this, refreshIcons, Qt::QueuedConnection);
    connect(AppCatalog::instance(), &AppCatalog::launchFailed, this, [](const QString &name, const QString &reason) {
        Notifications::instance()->notify(u"Perspicio Shell"_s, 0, u"dialog-error"_s,
                                          tr("Não foi possível abrir %1").arg(name), reason);
    });
}

ShellControl *ShellControl::instance()
{
    static ShellControl *control = new ShellControl(qApp);
    return control;
}

ShellControl *ShellControl::create(QQmlEngine *, QJSEngine *)
{
    QQmlEngine::setObjectOwnership(instance(), QQmlEngine::CppOwnership);
    return instance();
}

bool ShellControl::registerObject()
{
    return QDBusConnection::sessionBus().registerObject(u"/Shell"_s, this, QDBusConnection::ExportScriptableSlots);
}

bool ShellControl::registerService()
{
    return QDBusConnection::sessionBus().registerService(u"org.perspicioos.Shell"_s);
}

void ShellControl::registerShortcut()
{
    // Mesmo componente e mesma ação do lançador do Plasma. Assim a tecla escolhida pela pessoa vale
    // nas duas sessões, e nenhuma configuração do Plasma muda: um atalho com outro nome brigaria pela
    // tecla Meta, já reservada em kglobalshortcutsrc. As duas shells nunca estão abertas ao mesmo tempo.
    m_launcher = new QAction(tr("Abrir o lançador de aplicativos"), this);
    m_launcher->setObjectName(u"activate application launcher"_s);
    m_launcher->setProperty("componentName", u"plasmashell"_s);
    m_launcher->setProperty("componentDisplayName", u"plasmashell"_s);
    const QList<QKeySequence> keys{QKeySequence(Qt::Key_Meta), QKeySequence(Qt::ALT | Qt::Key_F1)};
    KGlobalAccel::self()->setDefaultShortcut(m_launcher, keys);
    KGlobalAccel::self()->setShortcut(m_launcher, keys);
    connect(m_launcher, &QAction::triggered, this, [this] { emit toggleRequested(u"launcher"_s); });
}

bool ShellControl::hasApp(const QString &id) const { return !AppCatalog::instance()->find(id).id.isEmpty(); }

void ShellControl::launch(const QString &id) { AppCatalog::instance()->launch(id); }

QString ShellControl::wallpaper() const { return Wallpaper::instance()->source(); }
bool ShellControl::setWallpaper(const QString &path) { return Wallpaper::instance()->setSource(path); }

void ShellControl::openSettings(const QString &page)
{
    const QString program = QStandardPaths::findExecutable(u"pconfig"_s);
    if (program.isEmpty() || !QProcess::startDetached(program, {page}))
        Notifications::instance()->notify(u"Perspicio Shell"_s, 0, u"dialog-error"_s,
                                          tr("Não foi possível abrir as configurações"), tr("Verifique se o PConfig está instalado."));
}

void ShellControl::openDesktop()
{
    const QString desktop = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
    if (!desktop.isEmpty() && QDir().mkpath(desktop)) {
        const QString fine = QStandardPaths::findExecutable(u"fine"_s);
        if ((!fine.isEmpty() && QProcess::startDetached(fine, {desktop})) ||
            QDesktopServices::openUrl(QUrl::fromLocalFile(desktop)))
            return;
    }
    Notifications::instance()->notify(u"Perspicio Shell"_s, 0, u"dialog-error"_s,
                                      tr("Não foi possível abrir a pasta da área de trabalho"), {});
}

void ShellControl::prepare(QObject *object, Qt::Edge edge)
{
    auto *window = qobject_cast<QWindow *>(object);
    if (!window)
        return;
    KWindowEffects::slideWindow(window, edge == Qt::TopEdge     ? KWindowEffects::TopEdge
                                        : edge == Qt::RightEdge ? KWindowEffects::RightEdge
                                                                : KWindowEffects::BottomEdge);
    // No Wayland, a região do desfoque só vale no próximo envio da superfície, e uma janela parada não
    // desenha outro quadro. A WindowBlur define a região 40 ms depois de uma mudança; o envio vem depois.
    auto *timer = new QTimer(window);
    timer->setSingleShot(true);
    timer->setInterval(80);
    connect(timer, &QTimer::timeout, window, [this, window] { commit(window); });
    const auto later = qOverload<>(&QTimer::start);
    connect(window, &QWindow::widthChanged, timer, later);
    connect(window, &QWindow::heightChanged, timer, later);
    connect(window, &QWindow::visibleChanged, timer, later);
    timer->start();
}

void ShellControl::commit(QObject *object)
{
    auto *window = qobject_cast<QWindow *>(object);
    if (!window || !window->isVisible())
        return;
    if (auto *surface = KWayland::Client::Surface::fromWindow(window))
        surface->commit(KWayland::Client::Surface::CommitFlag::None);
}
