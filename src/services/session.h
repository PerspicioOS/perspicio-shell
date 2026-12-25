// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QObject>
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

private:
    void query(const QString &method, bool *target);
    void shutdown(const QString &method);

    bool m_suspend = false;
    bool m_powerOff = false;
    bool m_reboot = false;
};
