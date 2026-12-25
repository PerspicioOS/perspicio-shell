// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QIcon>
#include <QObject>
#include <QRect>

struct WindowInfo {
    quint64 id = 0;
    QString appId;
    QString resourceName;
    QString title;
    QRect geometry;                 // coordenadas da área de trabalho inteira (todos os monitores)
    bool active = false;
    bool minimized = false;
    bool attention = false;
    bool onCurrentDesktop = true;
};

// De onde vêm as janelas. A shell usa o KWin (KWinWindows); os testes, uma lista de mentira.
class WindowSource : public QObject
{
    Q_OBJECT
public:
    using QObject::QObject;
    static WindowSource *instance();

    virtual QList<WindowInfo> windows() const = 0;    // só as que pertencem a uma barra de tarefas
    virtual void activate(quint64 id) = 0;            // também tira do minimizado
    virtual void minimize(quint64 id) = 0;
    virtual void close(quint64 id) = 0;
    virtual QIcon icon(quint64 id) const { Q_UNUSED(id) return {}; }

signals:
    void changed();      // qualquer mudança; várias seguidas chegam como uma só
};
