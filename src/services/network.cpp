// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "services/network.h"

#include "core/listsync.h"

#include <NetworkManagerQt/AccessPoint>
#include <NetworkManagerQt/Connection>
#include <NetworkManagerQt/ConnectionSettings>
#include <NetworkManagerQt/Manager>
#include <NetworkManagerQt/Settings>
#include <NetworkManagerQt/Utils>
#include <NetworkManagerQt/WirelessSecuritySetting>
#include <NetworkManagerQt/WirelessSetting>

#include <QUuid>
#include <pwd.h>
#include <unistd.h>

using namespace NetworkManager;
using namespace Qt::StringLiterals;

// ---------- Lista de redes ----------

void WifiModel::setNetworks(const QList<WifiNetwork> &networks)
{
    const int before = m_networks.size();
    SYNC_LIST(m_networks, networks, [](const WifiNetwork &n) { return n.ssid; });
    if (before != m_networks.size())
        emit countChanged();
}

QVariant WifiModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};
    const WifiNetwork &n = m_networks.at(index.row());
    switch (role) {
    case Qt::DisplayRole:
    case Qt::UserRole + 1: return n.ssid;
    case Qt::UserRole + 2: return Network::strengthIcon(n.strength);
    case Qt::UserRole + 3: return n.secured;
    case Qt::UserRole + 4: return n.supported;
    case Qt::UserRole + 5: return n.known;
    case Qt::UserRole + 6: return n.active;
    case Qt::UserRole + 7: return n.connecting;
    }
    return {};
}

QHash<int, QByteArray> WifiModel::roleNames() const
{
    return {{Qt::UserRole + 1, "ssid"}, {Qt::UserRole + 2, "strengthIcon"}, {Qt::UserRole + 3, "secured"},
            {Qt::UserRole + 4, "supported"}, {Qt::UserRole + 5, "known"}, {Qt::UserRole + 6, "active"},
            {Qt::UserRole + 7, "connecting"}};
}

// ---------- Conexões salvas ----------

static bool secured(const AccessPoint::Ptr &ap)
{
    return ap->capabilities().testFlag(AccessPoint::Privacy) || ap->wpaFlags() || ap->rsnFlags();
}

static Connection::Ptr savedNetwork(const AccessPoint::Ptr &ap, const Connection::List &list)
{
    // Compare bytes, not the display name (distinct SSIDs can decode to the
    // same string). Never reuse a secured profile for an open access point.
    const auto flags = ap->wpaFlags() | ap->rsnFlags();
    for (const auto &connection : list) {
        const auto settings = connection->settings();
        if (!settings || settings->connectionType() != ConnectionSettings::Wireless)
            continue;
        const auto wifi = settings->setting(Setting::Wireless).staticCast<WirelessSetting>();
        if (!wifi || wifi->mode() != WirelessSetting::Infrastructure || wifi->ssid() != ap->rawSsid())
            continue;
        if (!wifi->bssid().isEmpty()) {
            QByteArray address = ap->hardwareAddress().toLatin1();
            address.replace(":", "");
            if (wifi->bssid() != QByteArray::fromHex(address) && wifi->bssid().toLower() != ap->hardwareAddress().toLatin1().toLower())
                continue;
        }
        const auto security = settings->setting(Setting::WirelessSecurity).staticCast<WirelessSecuritySetting>();
        if (wifi->security().isEmpty() && (!security || security->isNull())) {
            if (!secured(ap))
                return connection;
            continue;
        }
        if (!security || security->isNull() || !secured(ap))
            continue;
        using K = WirelessSecuritySetting;
        const auto key = security->keyMgmt();
        if ((key == K::WpaPsk && flags.testFlag(AccessPoint::KeyMgmtPsk))
            || (key == K::SAE && flags.testFlag(AccessPoint::KeyMgmtSAE))
            || (key == K::WpaEap && flags.testFlag(AccessPoint::KeyMgmt8021x))
            || (key == K::WpaEapSuiteB192 && flags.testFlag(AccessPoint::KeyMgmtEapSuiteB192))
            || (key == K::OWE && (flags.testFlag(AccessPoint::KeyMgmtOWE) || flags.testFlag(AccessPoint::KeyMgmtOWETM)))
            || ((key == K::Wep || key == K::Ieee8021x) && !flags && ap->capabilities().testFlag(AccessPoint::Privacy)))
            return connection;
    }
    return {};
}

// ---------- Rede ----------

Network::Network(QObject *parent)
    : QObject(parent)
{
    m_update.setSingleShot(true);
    m_update.setInterval(50);    // o NetworkManager manda vários avisos seguidos
    connect(&m_update, &QTimer::timeout, this, &Network::update);
    m_attemptTimeout.setSingleShot(true);
    m_attemptTimeout.setInterval(45000);
    connect(&m_attemptTimeout, &QTimer::timeout, this, [this] {
        invalidateAttempt();
        setError(tr("A conexão não foi confirmada a tempo."));
        schedule();
    });

    const auto refresh = [this] { schedule(); };
    const Notifier *n = notifier();
    connect(n, &Notifier::deviceAdded, this, refresh);
    connect(n, &Notifier::deviceRemoved, this, refresh);
    connect(n, &Notifier::wirelessEnabledChanged, this, refresh);
    connect(n, &Notifier::wirelessHardwareEnabledChanged, this, refresh);
    connect(n, &Notifier::activeConnectionsChanged, this, refresh);
    connect(n, &Notifier::primaryConnectionChanged, this, refresh);
    connect(n, &Notifier::activatingConnectionChanged, this, refresh);
    connect(n, &Notifier::connectivityChanged, this, refresh);
    connect(n, &Notifier::statusChanged, this, refresh);
    connect(n, &Notifier::serviceAppeared, this, refresh);
    connect(n, &Notifier::serviceDisappeared, this, [this] { invalidateAttempt(); schedule(); });
    connect(settingsNotifier(), &SettingsNotifier::connectionAdded, this, refresh);
    connect(settingsNotifier(), &SettingsNotifier::connectionRemoved, this, refresh);
    update();
}

void Network::update()
{
    WirelessDevice::Ptr wifi;
    const Device::List devices = networkInterfaces();
    for (const Device::Ptr &device : devices) {
        if (device->type() == Device::Wifi && !wifi)
            wifi = device.objectCast<WirelessDevice>();
    }
    if (wifi != m_wifi) {
        if (m_wifi) {
            invalidateAttempt();
            m_wifi->disconnect(this);
        }
        m_wifi = wifi;
        if (m_wifi) {
            const auto refresh = [this] { schedule(); };
            connect(m_wifi.data(), &WirelessDevice::networkAppeared, this, refresh);
            connect(m_wifi.data(), &WirelessDevice::networkDisappeared, this, refresh);
            connect(m_wifi.data(), &WirelessDevice::activeAccessPointChanged, this, refresh);
            connect(m_wifi.data(), &Device::stateChanged, this, refresh);
        }
    }

    m_wired = false;
    m_connecting = false;
    m_name.clear();
    m_strength = -1;
    QByteArray activeSsid, connectingSsid;
    const ActiveConnection::List active = activeConnections();
    for (const ActiveConnection::Ptr &connection : active) {
        const auto type = connection->type();
        const bool up = connection->state() == ActiveConnection::Activated;
        const bool starting = connection->state() == ActiveConnection::Activating;
        if (starting || up)
            connect(connection.data(), &ActiveConnection::stateChanged, this, &Network::schedule, Qt::UniqueConnection);
        if (type == ConnectionSettings::Wired && (up || starting)) {
            m_wired = m_wired || up;
            m_connecting = m_connecting || starting;
            if (m_name.isEmpty())
                m_name = connection->id();
        } else if (type == ConnectionSettings::Wireless && (up || starting) && connection->connection()) {
            const auto setting = connection->connection()->settings()->setting(Setting::Wireless).staticCast<WirelessSetting>();
            if (!setting)
                continue;
            const QByteArray ssid = setting->ssid();
            m_connecting = m_connecting || starting;
            (up ? activeSsid : connectingSsid) = ssid;
        }
    }

    QList<WifiNetwork> list;
    if (m_wifi && isWirelessEnabled()) {
        const auto saved = listConnections();
        const WirelessNetwork::List found = m_wifi->networks();
        for (const WirelessNetwork::Ptr &network : found) {
            const AccessPoint::Ptr ap = network->referenceAccessPoint();
            if (network->ssid().isEmpty() || !ap)
                continue;
            connect(network.data(), &WirelessNetwork::signalStrengthChanged, this, &Network::schedule, Qt::UniqueConnection);
            WifiNetwork item;
            item.ssid = network->ssid();
            item.rawSsid = ap->rawSsid();
            item.strength = network->signalStrength();
            item.secured = secured(ap);
            item.known = !savedNetwork(ap, saved).isNull();
            item.supported = item.known || !item.secured || !keyManagement(ap->wpaFlags(), ap->rsnFlags()).isEmpty();
            item.active = item.rawSsid == activeSsid;
            item.connecting = item.rawSsid == connectingSsid;
            if (item.active)
                m_strength = item.strength;
            list.append(item);
        }
        // A posição não muda a cada oscilação do sinal: só entre os quatro níveis do ícone
        std::sort(list.begin(), list.end(), [](const WifiNetwork &a, const WifiNetwork &b) {
            const auto rank = [](const WifiNetwork &n) {
                return std::make_tuple(!n.active, !n.connecting, !n.known, -((n.strength + 12) / 25));
            };
            return rank(a) != rank(b) ? rank(a) < rank(b) : a.ssid.localeAwareCompare(b.ssid) < 0;
        });
    }
    if (!activeSsid.isEmpty()) {
        m_strength = qMax(m_strength, 0);
        if (!m_wired)
            m_name = QString::fromUtf8(activeSsid);
    } else if (m_name.isEmpty()) {
        m_name = QString::fromUtf8(connectingSsid);
    }
    m_networks.setNetworks(list);
    checkAttempt();
    emit changed();
}

bool Network::available() const { return NetworkManager::status() != NetworkManager::Unknown; }
bool Network::wirelessEnabled() const { return isWirelessEnabled(); }
bool Network::wirelessBlocked() const { return m_wifi && !isWirelessHardwareEnabled(); }

void Network::setWirelessEnabled(bool enabled)
{
    if (!enabled)
        invalidateAttempt();
    setError({});
    NetworkManager::setWirelessEnabled(enabled);
}

QString Network::strengthIcon(int strength)
{
    return u"wifi-%1"_s.arg(qBound(0, (strength + 12) / 25, 4) == 0 ? 1 : qMin(3, (strength + 32) / 33));
}

QString Network::icon() const
{
    if (m_wired)
        return u"wired"_s;
    if (m_strength >= 0)
        return strengthIcon(m_strength);
    return m_wifi ? (isWirelessEnabled() ? u"wifi-none"_s : u"wifi-off"_s) : u"wired-off"_s;
}

QString Network::summary() const
{
    if (!available())
        return tr("O NetworkManager não está em execução");
    if (m_connecting)
        return m_name.isEmpty() ? tr("Conectando…") : tr("Conectando a %1…").arg(m_name);
    if (m_wired || m_strength >= 0) {
        const QString how = m_wired ? tr("Rede com fio") : m_name;
        const Connectivity state = connectivity();
        if (state == Portal)
            return tr("%1, falta entrar na página da rede").arg(how);
        return state == Limited || state == NoConnectivity ? tr("%1, sem internet").arg(how) : how;
    }
    return m_wifi && !isWirelessEnabled() ? tr("Wi-Fi desligado") : tr("Desconectado");
}

void Network::setError(const QString &error)
{
    if (error != m_error) {
        m_error = error;
        emit changed();
    }
}

void Network::scan()
{
    setError({});
    // O NetworkManager recusa procuras muito seguidas; nesse caso a lista atual já é recente
    if (m_wifi && isWirelessEnabled())
        m_wifi->requestScan();
}

bool Network::passwordIsValid(const QString &password) { return wpaPskIsValid(password); }

QString Network::keyManagement(AccessPoint::WpaFlags wpa, AccessPoint::WpaFlags rsn)
{
    // WPA2 e WPA3 no mesmo ponto de acesso: o WPA2 funciona em qualquer placa
    if ((wpa | rsn).testFlag(AccessPoint::KeyMgmtPsk))
        return u"wpa-psk"_s;
    return rsn.testFlag(AccessPoint::KeyMgmtSAE) ? u"sae"_s : QString();
}

void Network::connectTo(const QString &ssid, const QString &password)
{
    if (!m_wifi)
        return;
    const WirelessNetwork::Ptr network = m_wifi->findNetwork(ssid);
    const AccessPoint::Ptr ap = network ? network->referenceAccessPoint() : AccessPoint::Ptr();
    if (!ap) {
        setError(tr("A rede saiu do alcance."));
        return;
    }
    const WifiNetwork displayed = m_networks.find(ssid);
    if (displayed.ssid.isEmpty() || displayed.rawSsid != ap->rawSsid() || displayed.secured != secured(ap)) {
        setError(tr("A rede mudou. Atualize a lista antes de conectar."));
        schedule();
        return;
    }
    invalidateAttempt();
    const auto generation = m_generation;
    setError({});
    const auto failed = [this](const QDBusError &error) {
        qWarning("NetworkManager: %s", qPrintable(error.name()));
        setError(tr("Não foi possível conectar."));
    };

    if (const Connection::Ptr saved = savedNetwork(ap, listConnections())) {
        auto *watcher = new QDBusPendingCallWatcher(activateConnection(saved->path(), m_wifi->uni(), ap->uni()), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, failed, generation] {
            const QDBusPendingReply<QDBusObjectPath> reply = *watcher;
            watcher->deleteLater();
            if (generation != m_generation)
                return;
            if (reply.isError())
                failed(reply.error());
            else
                follow(reply.value().path(), {});
        });
        return;
    }

    const QString securityKey = keyManagement(ap->wpaFlags(), ap->rsnFlags());
    if (secured(ap) && (securityKey.isEmpty() || !passwordIsValid(password))) {
        setError(tr("A rede exige uma configuração de segurança ou senha válida."));
        return;
    }
    ConnectionSettings settings(ConnectionSettings::Wireless);
    settings.setId(ssid);
    settings.setUuid(QUuid::createUuid().toString(QUuid::WithoutBraces));
    settings.setAutoconnect(true);
    // Quem não pode criar redes para o computador todo cria uma só sua, sem senha de administrador
    if (permissions().value(u"org.freedesktop.NetworkManager.settings.modify.system"_s) != "yes"_L1) {
        const auto *user = ::getpwuid(::geteuid());
        if (!user || !user->pw_name || !*user->pw_name) {
            setError(tr("Não foi possível identificar o usuário da conexão."));
            return;
        }
        settings.addToPermissions(QString::fromLocal8Bit(user->pw_name), {});
    }
    const auto wifi = settings.setting(Setting::Wireless).staticCast<WirelessSetting>();
    wifi->setInitialized(true);
    wifi->setSsid(ap->rawSsid());
    wifi->setMode(WirelessSetting::Infrastructure);
    if (const QString key = securityKey; !key.isEmpty()) {
        const auto security = settings.setting(Setting::WirelessSecurity).staticCast<WirelessSecuritySetting>();
        security->setInitialized(true);
        security->setKeyMgmt(key == "sae"_L1 ? WirelessSecuritySetting::SAE : WirelessSecuritySetting::WpaPsk);
        security->setPsk(password);
        security->setPskFlags(Setting::None);    // guardada pelo próprio NetworkManager
        wifi->setSecurity(u"802-11-wireless-security"_s);
    }
    auto *watcher = new QDBusPendingCallWatcher(addAndActivateConnection(settings.toMap(), m_wifi->uni(), ap->uni()), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, failed, generation] {
        const QDBusPendingReply<QDBusObjectPath, QDBusObjectPath> reply = *watcher;
        watcher->deleteLater();
        if (generation != m_generation)
            return;
        if (reply.isError())
            failed(reply.error());
        else
            follow(reply.argumentAt<1>().path(), reply.argumentAt<0>().path());
    });
}

void Network::invalidateAttempt()
{
    ++m_generation;
    QObject::disconnect(m_stateConnection);
    m_attempt.reset();
    m_activePath.clear();
    m_createdPath.clear();
    m_attemptTimeout.stop();
}

void Network::follow(const QString &activePath, const QString &createdConnection)
{
    m_activePath = activePath;
    m_createdPath = createdConnection;
    m_attemptTimeout.start();
    checkAttempt();
    schedule();
}

void Network::checkAttempt()
{
    if (m_activePath.isEmpty())
        return;
    if (!m_attempt) {
        m_attempt = findActiveConnection(m_activePath);
        if (!m_attempt)
            return; // activeConnectionsChanged will retry, with a finite timeout
        m_stateConnection = connect(m_attempt.data(), &ActiveConnection::stateChanged, this,
                                    [this] { checkAttempt(); schedule(); });
    }
    const auto state = m_attempt->state();
    if (state == ActiveConnection::Activated) {
        invalidateAttempt();
        emit connected();
    } else if (state == ActiveConnection::Deactivated) {
        const QString createdPath = m_createdPath;
        invalidateAttempt();
        setError(tr("Não foi possível conectar. Confira a senha e tente de novo."));
        // Only remove a profile created by this still-current attempt.
        if (const auto created = createdPath.isEmpty() ? Connection::Ptr() : findConnection(createdPath))
            created->remove();
    }
}

void Network::disconnectWifi()
{
    invalidateAttempt();
    if (m_wifi)
        m_wifi->disconnectInterface();
}
