// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QCache>
#include <QObject>

struct AppInfo {
    QString id;            // identificador da entrada .desktop: "org.exemplo.App.desktop"
    QString name;
    QString generic;
    QString icon;
    QString command;       // nome do programa, para a pesquisa
    QStringList keywords;
};

// Aplicativos do sistema. DEB, Flatpak e AppImage chegam pelo mesmo caminho: uma entrada .desktop
// numa pasta "applications" do XDG_DATA_DIRS ou de ~/.local/share. Quem lê e vigia essas pastas é o
// KService, o mesmo do Plasma; a shell não guarda uma lista própria.
class AppCatalog : public QObject
{
    Q_OBJECT
public:
    explicit AppCatalog(QObject *parent = nullptr);
    static AppCatalog *instance();

    // Aplicativos que devem aparecer num menu, em ordem alfabética
    virtual QList<AppInfo> all() const;
    virtual AppInfo find(const QString &id) const;
    // Entrada .desktop de uma janela, a partir do identificador que o KWin informa ("" se não houver)
    virtual QString resolve(const QString &windowAppId, const QString &resourceName = {}) const;
    virtual void launch(const QString &id);

    // Primeiros aplicativos da dock: os nativos do Perspicio OS ou os equivalentes do KDE
    QStringList defaultPinned() const;

signals:
    void changed();
    void launchFailed(const QString &name, const QString &reason);

private:
    // Estimates include strings and container overhead; oversized results are
    // still returned fully, but never retained by these caches.
    static constexpr int catalogBudget = 1024 * 1024;
    mutable bool m_catalogCached = false;
    mutable QList<AppInfo> m_cachedApps;
    mutable QCache<QString, AppInfo> m_info{256 * 1024};
    mutable QCache<QString, QString> m_resolved{128 * 1024};
};
