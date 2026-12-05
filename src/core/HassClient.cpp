// SPDX-License-Identifier: GPL-2.0-or-later
#include "HassClient.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <algorithm>

namespace hass
{

namespace
{
constexpr int kBackoffStartMs = 1000;
constexpr int kBackoffMaxMs   = 30000;

QString str(const char* s)
{
    return QString::fromLatin1(s);
}
}

HassClient::HassClient(QObject* parent)
    : QObject(parent)
{
    reconnectTimer_.setSingleShot(true);
    connect(&reconnectTimer_, &QTimer::timeout, this, [this] {
        if(running_)
        {
            setStatus(Status::Connecting, tr("Connecting to %1").arg(url_.toString()));
            socket_.open(url_);
        }
    });
    // String-based connects on purpose: pointer-to-member connects reference
    // QWebSocket::staticMetaObject, a data import that rules out delay-loading
    // Qt6WebSockets.dll on Windows (see src/plugin/DependencyLoader.h).
    connect(&socket_, SIGNAL(connected()), this, SLOT(onConnected()));
    connect(&socket_, SIGNAL(disconnected()), this, SLOT(onDisconnected()));
    connect(&socket_, SIGNAL(textMessageReceived(QString)), this, SLOT(onTextMessage(QString)));
    connect(&socket_, SIGNAL(errorOccurred(QAbstractSocket::SocketError)), this, SLOT(onSocketError()));
}

void HassClient::onSocketError()
{
    if(status_ == Status::Connecting)
    {
        setStatus(Status::Disconnected, tr("Connection failed: %1").arg(socket_.errorString()));
    }
}

void HassClient::start(const QUrl& webSocketUrl, const QString& accessToken)
{
    stop();
    url_       = webSocketUrl;
    token_     = accessToken;
    running_   = true;
    backoffMs_ = kBackoffStartMs;
    reconnectTimer_.start(0);
}

void HassClient::stop()
{
    running_ = false;
    reconnectTimer_.stop();
    pendingCalls_.clear();
    if(socket_.state() != QAbstractSocket::UnconnectedState)
    {
        socket_.abort();
    }
    setStatus(Status::Stopped, tr("Not connected"));
}

void HassClient::callService(const QString& entityId, const LightCommand& command)
{
    if(status_ != Status::Connected)
    {
        return;
    }
    const int id = send({
        {str("type"),         str("call_service")},
        {str("domain"),       str("light")},
        {str("service"),      command.service},
        {str("service_data"), command.data},
        {str("target"),       QJsonObject{{str("entity_id"), entityId}}},
    });
    pendingCalls_.insert(id, entityId);
}

void HassClient::onConnected()
{
    setStatus(Status::Authenticating, tr("Authenticating"));
}

void HassClient::onDisconnected()
{
    pendingCalls_.clear();
    if(!running_ || status_ == Status::AuthFailed)
    {
        return;
    }
    setStatus(Status::Disconnected, tr("Disconnected, retrying in %1 s").arg(backoffMs_ / 1000));
    scheduleReconnect();
}

void HassClient::scheduleReconnect()
{
    reconnectTimer_.start(backoffMs_);
    backoffMs_ = std::min(backoffMs_ * 2, kBackoffMaxMs);
}

void HassClient::onTextMessage(const QString& message)
{
    const QJsonObject msg  = QJsonDocument::fromJson(message.toUtf8()).object();
    const QString     type = msg.value(str("type")).toString();

    if(type == str("auth_required"))
    {
        // Not via send(): the auth message must not carry an id.
        socket_.sendTextMessage(QString::fromUtf8(QJsonDocument(QJsonObject{
            {str("type"), str("auth")}, {str("access_token"), token_}}).toJson(QJsonDocument::Compact)));
    }
    else if(type == str("auth_ok"))
    {
        // Registry first (needed to recognise looped OpenRGB lights), get_states once it answered.
        backoffMs_   = kBackoffStartMs;
        getStatesId_ = 0;
        registryId_  = send({{str("type"), str("config/entity_registry/list")}});
        setStatus(Status::Connected, tr("Connected to Home Assistant %1").arg(msg.value(str("ha_version")).toString()));
    }
    else if(type == str("auth_invalid"))
    {
        setStatus(Status::AuthFailed, tr("Access token rejected: %1").arg(msg.value(str("message")).toString()));
        socket_.close();
    }
    else if(type == str("result"))
    {
        handleResult(msg);
    }
    else if(type == str("event"))
    {
        handleEvent(msg);
    }
}

void HassClient::handleResult(const QJsonObject& msg)
{
    const int id = msg.value(str("id")).toInt();

    if(id == registryId_)
    {
        handleRegistry(msg);
        return;
    }
    if(id == getStatesId_)
    {
        QList<LightInfo> lights;
        for(const QJsonValue& v : msg.value(str("result")).toArray())
        {
            if(auto light = parseLight(v.toObject()))
            {
                lights.append(*light);
            }
        }
        emit lightsLoaded(lights);
        return;
    }

    const auto call = pendingCalls_.find(id);
    if(call == pendingCalls_.end())
    {
        return;
    }
    const QString entityId = call.value();
    pendingCalls_.erase(call);
    if(!msg.value(str("success")).toBool())
    {
        const QJsonObject error = msg.value(str("error")).toObject();
        emit serviceFailed(entityId, error.value(str("message")).toString(tr("unknown error")));
    }
}

void HassClient::handleEvent(const QJsonObject& msg)
{
    const QJsonObject data     = msg.value(str("event")).toObject().value(str("data")).toObject();
    const QString     entityId = data.value(str("entity_id")).toString();
    if(!entityId.startsWith(str("light.")))
    {
        return;
    }

    const QJsonValue newState = data.value(str("new_state"));
    if(newState.isNull() || !newState.isObject())
    {
        emit lightRemoved(entityId);
        return;
    }
    if(auto light = parseLight(newState.toObject()))
    {
        emit lightChanged(*light);
    }
}

void HassClient::handleRegistry(const QJsonObject& msg)
{
    platforms_.clear();
    if(msg.value(str("success")).toBool())
    {
        for(const QJsonValue& v : msg.value(str("result")).toArray())
        {
            const QJsonObject entry = v.toObject();
            platforms_.insert(entry.value(str("entity_id")).toString(), entry.value(str("platform")).toString());
        }
    }
    // A non-admin token cannot read the registry; carry on without platform info.
    getStatesId_ = send({{str("type"), str("get_states")}});
    send({{str("type"), str("subscribe_events")}, {str("event_type"), str("state_changed")}});
}

std::optional<LightInfo> HassClient::parseLight(const QJsonObject& state) const
{
    auto light = LightInfo::fromState(state);
    if(light)
    {
        light->platform = platforms_.value(light->entityId);
    }
    return light;
}

int HassClient::send(QJsonObject msg)
{
    const int id = nextId_++;
    msg.insert(str("id"), id);
    socket_.sendTextMessage(QString::fromUtf8(QJsonDocument(msg).toJson(QJsonDocument::Compact)));
    return id;
}

void HassClient::setStatus(Status status, const QString& text)
{
    if(status == status_ && text == statusText_)
    {
        return;
    }
    status_     = status;
    statusText_ = text;
    emit statusChanged(status, text);
}

}
