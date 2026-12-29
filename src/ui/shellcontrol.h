// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QObject>
#include <QtQml/qqmlregistration.h>

class QJSEngine;
class QQmlEngine;

class QAction;

// Ponto de contato da shell com o resto da sessão: a tecla Meta e a interface D-Bus
// org.perspicioos.Shell, que também garante uma única shell por sessão.
class ShellControl : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_CLASSINFO("D-Bus Interface", "org.perspicioos.Shell")
    Q_PROPERTY(quint64 iconRevision READ iconRevision NOTIFY iconsChanged)

public:
    static ShellControl *create(QQmlEngine *, QJSEngine *);
    static ShellControl *instance();
    explicit ShellControl(QObject *parent);    // sem valor padrão: o QML precisa usar create()

    quint64 iconRevision() const { return m_iconRevision; }
    bool registerObject();     // antes de carregar a interface
    bool registerService();    // depois: avisa ao systemd que a shell está pronta
    void registerShortcut();

    // Abre um aplicativo pelo identificador .desktop, se ele existir
    Q_INVOKABLE bool hasApp(const QString &id) const;
    Q_INVOKABLE void launch(const QString &id);
    Q_INVOKABLE void openSettings(const QString &page);
    Q_INVOKABLE void openDesktop();
    // Prepara uma superfície da shell: ela desliza a partir da borda ao aparecer e sumir (animação do
    // próprio KWin), e o que muda fora do desenho, como a região do desfoque, é enviado logo em seguida
    Q_INVOKABLE void prepare(QObject *window, Qt::Edge edge);
    // Faz valer já o que foi pedido ao KWin para esta superfície (desfoque, margens)
    Q_INVOKABLE void commit(QObject *window);

public slots:
    // Painéis: launcher, network, sound, brightness, notifications, calendar, power
    Q_SCRIPTABLE QString wallpaper() const;
    Q_SCRIPTABLE bool setWallpaper(const QString &path);
    Q_SCRIPTABLE void toggle(const QString &panel) { emit toggleRequested(panel); }

signals:
    void toggleRequested(const QString &panel);
    void iconsChanged();

private:
    QAction *m_launcher = nullptr;
    quint64 m_iconRevision = 0;
};
