// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QFileSystemWatcher>
#include <QObject>
#include <QSize>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

class QQmlEngine;
class QJSEngine;

// Papel de parede próprio da shell, com fallback à escolha do Plasma e ao tema do sistema.
class Wallpaper : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QString source READ source NOTIFY changed)

public:
    explicit Wallpaper(QObject *parent);
    static Wallpaper *instance();
    static Wallpaper *create(QQmlEngine *, QJSEngine *);
    bool setSource(const QString &path);

    QString source() const { return m_source; }
    // Arquivo de imagem para uma tela desse tamanho. "source" pode ser um arquivo ou um pacote de
    // papel de parede (pasta com contents/images e, às vezes, contents/images_dark).
    Q_INVOKABLE static QUrl image(const QString &source, const QSize &size, bool dark);

    // Públicos para os testes
    static QString fromPlasmaConfig(const QString &path);
    static QString bestImage(const QStringList &files, const QSize &size);

signals:
    void changed();

private:
    void reload();

    QString m_config;
    QString m_source;
    QFileSystemWatcher m_watcher;
};
