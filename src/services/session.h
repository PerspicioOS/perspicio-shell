// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QObject>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QtQml/qqmlregistration.h>

// Bloquear, suspender, sair, reiniciar e desligar. O systemd-logind faz o bloqueio e a suspensão;
// para sair, o org.kde.Shutdown fecha os aplicativos com calma (os que têm algo por salvar podem
// cancelar) e só então encerra o KWin ou pede o desligamento ao logind.
class Session : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool canSuspend READ canSuspend NOTIFY changed)
    Q_PROPERTY(bool canPowerOff READ canPowerOff NOTIFY changed)
    Q_PROPERTY(bool canReboot READ canReboot NOTIFY changed)

public:
    explicit Session(QObject *parent = nullptr);

    bool pending() const { return m_pending; }
    bool canSuspend() const { return m_suspend; }
    bool canPowerOff() const { return m_powerOff; }
    bool canReboot() const { return m_reboot; }

    Q_INVOKABLE void lock();
    Q_INVOKABLE void suspend();
    Q_INVOKABLE void logout();
    Q_INVOKABLE void reboot();
    Q_INVOKABLE void powerOff();

signals:
    void changed();
    void operationFailed(const QString &message);

private:
    void query(const QString &method, bool *target);
    void shutdown(const QString &method);
    void refresh();
    void fail(const QString &message);
    void request(const QDBusConnection &bus, const QDBusMessage &message, const QString &error);

    quint64 m_generation = 0;
    bool m_pending = false;

    bool m_suspend = false;
    bool m_powerOff = false;
    bool m_reboot = false;
};
