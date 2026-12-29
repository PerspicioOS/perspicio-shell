// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QAbstractListModel>
#include <QDBusContext>
#include <QDateTime>
#include <QImage>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

class QJSEngine;
class QQmlEngine;

// Interface D-Bus, separada do modelo para expor só o que a norma define
class NotificationsInterface : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.Notifications")
public:
    using QObject::QObject;

public slots:
    uint Notify(const QString &app_name, uint replaces_id, const QString &app_icon, const QString &summary, const QString &body,
                const QStringList &actions, const QVariantMap &hints, int expire_timeout);
    void CloseNotification(uint id);
    QStringList GetCapabilities() const;
    QString GetServerInformation();    // nome, fornecedor, versão, versão da norma

signals:
    void NotificationClosed(uint id, uint reason);
    void ActionInvoked(uint id, const QString &action_key);
};

struct Notification {
    uint id = 0;
    QString owner;             // nome único do remetente no D-Bus; vazio para avisos internos
    QString appName;
    QString icon;              // nome no tema, caminho ou "@aviso/<id>" para uma imagem enviada
    QString summary;
    QString body;
    QStringList actions;       // pares: identificador, texto
    QDateTime time;
    bool critical = false;
    bool popup = false;        // ainda flutuando na tela
    bool operator==(const Notification &o) const { return id == o.id && time == o.time && popup == o.popup; }
};

// Servidor de notificações (org.freedesktop.Notifications 1.2). Guarda só na memória e só até
// encerrar a sessão; textos chegam como texto puro, sem marcação e sem carregar imagens externas.
class Notifications : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(bool doNotDisturb READ doNotDisturb WRITE setDoNotDisturb NOTIFY doNotDisturbChanged)

public:
    enum CloseReason { Expired = 1, Dismissed = 2, ClosedByApp = 3 };
    static constexpr int historyLimit = 50;
    static constexpr int defaultTimeout = 6000;

    static Notifications *create(QQmlEngine *, QJSEngine *);
    static Notifications *instance();
    explicit Notifications(QObject *parent);    // sem valor padrão: o QML precisa usar create()

    // Assume o nome no barramento; falso se outro programa já é o servidor de notificações
    bool registerService();

    int count() const { return m_items.size(); }
    bool doNotDisturb() const { return m_doNotDisturb; }
    void setDoNotDisturb(bool on);
    QImage image(uint id) const { return m_images.value(id); }

    int rowCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : m_items.size(); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE void invoke(uint id, const QString &action);
    Q_INVOKABLE void dismiss(uint id) { close(id, Dismissed); }
    Q_INVOKABLE void clear();
    // Mouse sobre o aviso: não some enquanto está sendo lido
    Q_INVOKABLE void hold(uint id, bool held);

    uint notify(const QString &appName, uint replaces, const QString &appIcon, const QString &summary, const QString &body,
                const QStringList &actions = {}, const QVariantMap &hints = {}, int timeout = -1, const QString &owner = {});
    bool closeFromApp(uint id, const QString &owner);
    void close(uint id, CloseReason reason);

signals:
    void closed(uint id, uint reason);
    void actionInvoked(uint id, const QString &action);
    void countChanged();
    void doNotDisturbChanged();

private:
    int indexOf(uint id) const;
    void expire(uint id);
    void armTimer(uint id, int timeout);
    void stopTimer(uint id);
    void sendToOwner(const QString &owner, const QString &signal, const QVariantList &arguments);

    QList<Notification> m_items;                 // mais recente primeiro
    QHash<uint, QImage> m_images;
    QHash<uint, QTimer *> m_timers;
    uint m_lastId = 0;
    bool m_doNotDisturb = false;
};
