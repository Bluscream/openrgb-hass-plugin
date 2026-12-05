// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QJsonObject>
#include <QSet>
#include <QString>
#include <QUrl>

namespace hass
{

// Everything the user can configure. Persisted as JSON in OpenRGB's settings file
// under the "HassPlugin" key.
struct Settings
{
    QString       serverUrl          = QStringLiteral("http://homeassistant.local:8123");
    QString       accessToken;                       // Long-lived access token
    int           minIntervalMs      = 500;          // Per-light minimum time between commands
    bool          skipGroups         = true;         // Hide light groups (they double up their members)
    bool          syncFromHass       = true;         // Mirror external HA changes into OpenRGB
    bool          blackTurnsOff      = true;         // Black = turn_off, otherwise brightness 1
    QSet<QString> excludedEntities;                  // entity_ids the user switched off

    static constexpr int kMinIntervalFloorMs   = 50;
    static constexpr int kMinIntervalCeilingMs = 10000;

    [[nodiscard]] QJsonObject toJson() const;
    [[nodiscard]] static Settings fromJson(const QJsonObject& json);

    // ws://host:port/api/websocket (or wss:// for https), empty if serverUrl is unusable.
    [[nodiscard]] QUrl webSocketUrl() const;
    [[nodiscard]] bool isComplete() const;
};

}
