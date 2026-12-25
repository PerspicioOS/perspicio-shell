// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QObject>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

// Bateria pelo UPower ("DisplayDevice", que já reúne todas as baterias do computador).
class Battery : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool present READ present NOTIFY changed)
    Q_PROPERTY(int percentage READ percentage NOTIFY changed)
    Q_PROPERTY(bool charging READ charging NOTIFY changed)
    Q_PROPERTY(QString description READ description NOTIFY changed)

public:
    explicit Battery(QObject *parent = nullptr);

    // Valores do UPower (UpDeviceState)
    enum State { Unknown = 0, Charging = 1, Discharging = 2, Empty = 3, FullyCharged = 4, PendingCharge = 5, PendingDischarge = 6 };

    bool present() const { return m_present; }
    int percentage() const { return m_percentage; }
    bool charging() const { return m_state == Charging || m_state == FullyCharged || m_state == PendingCharge; }
    QString description() const;

signals:
    void changed();

private slots:
    void propertiesChanged(const QString &interface, const QVariantMap &values, const QStringList &invalidated);

private:
    void reload();
    void apply(const QVariantMap &values);

    bool m_present = false;
    int m_percentage = 0;
    uint m_state = Unknown;
    qint64 m_toEmpty = 0;
    qint64 m_toFull = 0;
};
