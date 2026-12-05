// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "ColorMapping.h"
#include "LightInfo.h"

#include <QHash>
#include <QList>
#include <QObject>
#include <QTimer>
#include <QUrl>
#include <QWebSocket>

namespace hass
{

// Home Assistant WebSocket API client (https://developers.home-assistant.io/docs/api/websocket).
//
// Flow: connect -> auth_required -> auth -> auth_ok -> get_states (initial light list)
// -> subscribe_events(state_changed). Reconnects with exponential backoff (1 s .. 30 s)
// until stop() is called. Lives in, and must only be used from, its owning thread.
class HassClient : public QObject
{
    Q_OBJECT

public:
    enum class Status
    {
        Stopped,
        Connecting,
        Authenticating,
        Connected,
        AuthFailed,     // wrong token: no automatic retry, the user has to fix it
        Disconnected,   // will retry
    };
    Q_ENUM(Status)

    explicit HassClient(QObject* parent = nullptr);

    void start(const QUrl& webSocketUrl, const QString& accessToken);
    void stop();

    // Sends light.<service> for one entity. Ignored unless connected.
    void callService(const QString& entityId, const LightCommand& command);

    [[nodiscard]] Status status() const { return status_; }
    [[nodiscard]] QString statusText() const { return statusText_; }

signals:
    void statusChanged(hass::HassClient::Status status, const QString& text);
    void lightsLoaded(const QList<hass::LightInfo>& lights);   // full list after (re)connect
    void lightChanged(const hass::LightInfo& light);           // added or changed
    void lightRemoved(const QString& entityId);
    void serviceFailed(const QString& entityId, const QString& message);

private slots:
    void onConnected();
    void onDisconnected();
    void onTextMessage(const QString& message);
    void onSocketError();

private:
    void handleResult(const QJsonObject& msg);
    void handleEvent(const QJsonObject& msg);
    void handleRegistry(const QJsonObject& msg);
    [[nodiscard]] std::optional<LightInfo> parseLight(const QJsonObject& state) const;
    void scheduleReconnect();
    void setStatus(Status status, const QString& text);
    int  send(QJsonObject msg);     // adds "id", returns it

    QWebSocket          socket_;
    QTimer              reconnectTimer_;
    QUrl                url_;
    QString             token_;
    int                 nextId_            = 1;
    int                 getStatesId_       = 0;
    int                 registryId_        = 0;
    QHash<QString, QString> platforms_;     // entity_id -> integration, from the entity registry
    int                 backoffMs_         = 1000;
    bool                running_           = false;
    Status              status_            = Status::Stopped;
    QString             statusText_;
    QHash<int, QString> pendingCalls_;      // call_service id -> entity_id
};

}
