// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QObject>
#include <QStringList>
#include <QtQml/qqmlregistration.h>

// Uma tela com brilho ajustável
class BrightnessDisplay : public QObject
{
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(QString label READ label NOTIFY changed)
    Q_PROPERTY(double ratio READ ratio NOTIFY changed)

public:
    using QObject::QObject;
    QString label() const { return m_label; }
    double ratio() const { return m_max > 0 ? double(m_value) / m_max : 0; }

    QString id;         // nome no org.kde.ScreenBrightness ou pasta em /sys/class/backlight
    QString m_label;
    int m_value = 0;
    int m_max = 0;
    quint64 request = 0;

signals:
    void changed();
};

// Brilho da tela. Com o serviço de energia do KDE ativo, é ele quem manda: conversa com o KWin e
// também ajusta monitores externos. Sem ele, usa a tela do notebook pelo systemd-logind, que
// permite à sessão mudar o brilho sem privilégios.
class Brightness : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QList<BrightnessDisplay *> displays READ displays NOTIFY displaysChanged)

public:
    explicit Brightness(QObject *parent = nullptr);

    QList<BrightnessDisplay *> displays() const { return m_displays; }
    Q_INVOKABLE void set(int index, double ratio);
    // Relê o brilho; necessário só no modo logind, que não avisa sobre mudanças
    Q_INVOKABLE void refresh();

signals:
    void displaysChanged();
    void levelChanged(int percent);

private slots:
    void brightnessChanged(const QString &display, int value);
    void rangeChanged(const QString &display, int max, int value);
    void reload();

private:
    void loadBacklight();
    void clear();
    BrightnessDisplay *find(const QString &id) const;

    QList<BrightnessDisplay *> m_displays;
    bool m_kde = false;
    quint64 m_generation = 0;
};
