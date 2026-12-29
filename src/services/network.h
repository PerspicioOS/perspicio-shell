// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <NetworkManagerQt/ActiveConnection>
#include <NetworkManagerQt/WirelessDevice>

#include <QAbstractListModel>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

struct WifiNetwork {
    QString ssid;
    QByteArray rawSsid;
    int strength = 0;
    bool secured = false;
    bool supported = true;     // falso: redes corporativas (802.1X) e WEP, configuradas em outro lugar
    bool known = false;        // já existe uma conexão salva
    bool active = false;
    bool connecting = false;
    bool operator==(const WifiNetwork &o) const
    {
        return ssid == o.ssid && rawSsid == o.rawSsid && strength == o.strength && secured == o.secured && supported == o.supported
            && known == o.known && active == o.active && connecting == o.connecting;
    }
};

class WifiModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    using QAbstractListModel::QAbstractListModel;
    void setNetworks(const QList<WifiNetwork> &networks);
    int count() const { return m_networks.size(); }
    WifiNetwork find(const QString &ssid) const { for (const auto &n : m_networks) if (n.ssid == ssid) return n; return {}; }
    int rowCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : m_networks.size(); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

signals:
    void countChanged();

private:
    QList<WifiNetwork> m_networks;
};

// Rede pelo NetworkManager. As senhas vão direto para ele, que as guarda em /etc com acesso só do
// administrador (o padrão do Perspicio OS); a shell não grava nem registra nenhuma.
class Network : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QString icon READ icon NOTIFY changed)             // nome no GlyphProvider
    Q_PROPERTY(QString summary READ summary NOTIFY changed)
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(bool wired READ wired NOTIFY changed)
    Q_PROPERTY(bool hasWireless READ hasWireless NOTIFY changed)
    Q_PROPERTY(bool wirelessEnabled READ wirelessEnabled WRITE setWirelessEnabled NOTIFY changed)
    Q_PROPERTY(bool wirelessBlocked READ wirelessBlocked NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(WifiModel *networks READ networks CONSTANT)

public:
    explicit Network(QObject *parent = nullptr);

    QString icon() const;
    QString summary() const;
    bool available() const;
    bool wired() const { return m_wired; }
    bool hasWireless() const { return !m_wifi.isNull(); }
    bool wirelessEnabled() const;
    void setWirelessEnabled(bool enabled);
    bool wirelessBlocked() const;    // chave física ou modo avião do teclado
    QString error() const { return m_error; }
    WifiModel *networks() { return &m_networks; }

    Q_INVOKABLE void scan();
    Q_INVOKABLE void connectTo(const QString &ssid, const QString &password = {});
    Q_INVOKABLE void disconnectWifi();
    Q_INVOKABLE static bool passwordIsValid(const QString &password);

    static QString strengthIcon(int strength);
    // Tipo de chave para uma rede doméstica: "wpa-psk", "sae" ou "" quando não é suportada aqui
    static QString keyManagement(NetworkManager::AccessPoint::WpaFlags wpa, NetworkManager::AccessPoint::WpaFlags rsn);

signals:
    void changed();
    void connected();

private:
    void schedule() { m_update.start(); }
    void update();
    void setError(const QString &error);
    void follow(const QString &activePath, const QString &createdConnection);
    void checkAttempt();
    void invalidateAttempt();
    QTimer m_attemptTimeout;
    quint64 m_generation = 0;
    QString m_activePath;
    QString m_createdPath;
    QMetaObject::Connection m_stateConnection;

    WifiModel m_networks;
    QTimer m_update;
    NetworkManager::WirelessDevice::Ptr m_wifi;
    NetworkManager::ActiveConnection::Ptr m_attempt;    // conexão pedida pelo usuário agora
    QString m_error;
    QString m_name;
    int m_strength = -1;
    bool m_wired = false;
    bool m_connecting = false;
};
