// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "services/audio.h"

#include <PulseAudioQt/Context>
#include <PulseAudioQt/Server>
#include <PulseAudioQt/Sink>

using namespace PulseAudioQt;
using namespace Qt::StringLiterals;

Audio::Audio(QObject *parent)
    : QObject(parent)
{
    Context::setApplicationId(u"org.perspicioos.shell"_s);
    Context *context = Context::instance();
    connect(context->server(), &Server::defaultSinkChanged, this, &Audio::updateSink);
    connect(context, &Context::sinkAdded, this, [this](Sink *sink) {
        connect(sink, &Sink::descriptionChanged, this, &Audio::outputsChanged);
        updateSink();
    });
    connect(context, &Context::sinkRemoved, this, &Audio::updateSink);
    connect(context, &Context::stateChanged, this, &Audio::updateSink);
    updateSink();
}

void Audio::updateSink()
{
    Sink *sink = Context::instance()->server()->defaultSink();
    if (sink != m_sink) {
        if (m_sink)
            m_sink->disconnect(this);
        m_sink = sink;
        if (m_sink) {
            const auto level = [this] {
                emit changed();
                emit levelChanged(qRound(volume() * 100), muted());
            };
            connect(m_sink, &Sink::volumeChanged, this, level);
            connect(m_sink, &Sink::mutedChanged, this, level);
            connect(m_sink, &QObject::destroyed, this, [this] {
                m_sink = nullptr;
                emit changed();
            });
        }
        emit changed();
    }
    emit outputsChanged();
}

double Audio::volume() const { return m_sink ? double(m_sink->volume()) / normalVolume() : 0; }

void Audio::setVolume(double volume)
{
    if (!m_sink)
        return;
    m_sink->setVolume(qRound64(qBound(0.0, volume, 1.0) * normalVolume()));
    if (volume > 0 && m_sink->isMuted())
        m_sink->setMuted(false);
}

bool Audio::muted() const { return m_sink && m_sink->isMuted(); }

void Audio::setMuted(bool muted)
{
    if (m_sink)
        m_sink->setMuted(muted);
}

QVariantList Audio::outputs() const
{
    QVariantList list;
    const QList<Sink *> sinks = Context::instance()->sinks();
    for (Sink *sink : sinks)
        list.append(QVariantMap{{u"name"_s, sink->description()}, {u"current"_s, sink == m_sink}});
    return list;
}

void Audio::selectOutput(int index)
{
    const QList<Sink *> sinks = Context::instance()->sinks();
    if (index < 0 || index >= sinks.size())
        return;
    sinks.at(index)->setDefault(true);
    sinks.at(index)->switchStreams();    // leva junto o que já está tocando
}
