// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QDateTime>
#include <QObject>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

// Data e hora, com precisão de minuto: a shell acorda uma vez por minuto, exatamente na virada,
// e também quando o computador volta da suspensão ou a hora ou o fuso do sistema mudam.
class Clock : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QDateTime now READ now NOTIFY changed)

public:
    explicit Clock(QObject *parent = nullptr);

    QDateTime now() const { return m_now; }
    // Milissegundos até a próxima virada de minuto (público para os testes)
    static int untilNextMinute(const QDateTime &now);

signals:
    void changed();

private slots:
    void update();
    void prepareForSleep(bool sleeping);
    void timezoneChanged();

private:
    QDateTime m_now;
    QTimer m_timer;
};
