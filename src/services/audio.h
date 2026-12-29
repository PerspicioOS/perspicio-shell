// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QObject>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

namespace PulseAudioQt { class Sink; }

// Saída de som do PipeWire, pela interface compatível com o PulseAudio (pipewire-pulse), a mesma
// usada pelo Plasma. Tudo chega por avisos do servidor.
class Audio : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(double volume READ volume WRITE setVolume NOTIFY changed)    // 0 a 1
    Q_PROPERTY(bool muted READ muted WRITE setMuted NOTIFY changed)
    Q_PROPERTY(QVariantList outputs READ outputs NOTIFY outputsChanged)     // [{name, current}]

public:
    explicit Audio(QObject *parent = nullptr);

    bool available() const { return m_sink; }
    double volume() const;
    void setVolume(double volume);
    bool muted() const;
    void setMuted(bool muted);
    QVariantList outputs() const;
    Q_INVOKABLE void selectOutput(int index);

signals:
    void changed();
    void outputsChanged();
    void levelChanged(int percent, bool muted);

private:
    void updateSink();

    PulseAudioQt::Sink *m_sink = nullptr;
};
