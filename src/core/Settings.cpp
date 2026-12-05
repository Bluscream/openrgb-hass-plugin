// SPDX-License-Identifier: GPL-2.0-or-later
#include "Settings.h"

#include <QJsonArray>
#include <algorithm>

namespace hass
{

QJsonObject Settings::toJson() const
{
    QJsonArray excluded;
    QStringList sorted(excludedEntities.begin(), excludedEntities.end());
    sorted.sort();
    for(const QString& id : sorted)
    {
        excluded.append(id);
    }

    return QJsonObject{
        {QStringLiteral("server_url"),     serverUrl},
        {QStringLiteral("access_token"),   accessToken},
        {QStringLiteral("min_interval_ms"), minIntervalMs},
        {QStringLiteral("skip_groups"),    skipGroups},
        {QStringLiteral("sync_from_hass"), syncFromHass},
        {QStringLiteral("black_turns_off"), blackTurnsOff},
        {QStringLiteral("excluded"),       excluded},
    };
}

Settings Settings::fromJson(const QJsonObject& json)
{
    Settings s;
    s.serverUrl     = json.value(QStringLiteral("server_url")).toString(s.serverUrl).trimmed();
    s.accessToken   = json.value(QStringLiteral("access_token")).toString().trimmed();
    s.minIntervalMs = std::clamp(json.value(QStringLiteral("min_interval_ms")).toInt(s.minIntervalMs),
                                 kMinIntervalFloorMs, kMinIntervalCeilingMs);
    s.skipGroups    = json.value(QStringLiteral("skip_groups")).toBool(s.skipGroups);
    s.syncFromHass  = json.value(QStringLiteral("sync_from_hass")).toBool(s.syncFromHass);
    s.blackTurnsOff = json.value(QStringLiteral("black_turns_off")).toBool(s.blackTurnsOff);

    for(const QJsonValue& v : json.value(QStringLiteral("excluded")).toArray())
    {
        if(v.isString() && !v.toString().isEmpty())
        {
            s.excludedEntities.insert(v.toString());
        }
    }
    return s;
}

QUrl Settings::webSocketUrl() const
{
    QUrl url(serverUrl);
    if(!url.isValid() || url.host().isEmpty())
    {
        return {};
    }

    const QString scheme = url.scheme().toLower();
    if(scheme == QStringLiteral("https") || scheme == QStringLiteral("wss"))
    {
        url.setScheme(QStringLiteral("wss"));
    }
    else if(scheme == QStringLiteral("http") || scheme == QStringLiteral("ws"))
    {
        url.setScheme(QStringLiteral("ws"));
    }
    else
    {
        return {};
    }

    QString path = url.path();
    while(path.endsWith(QLatin1Char('/')))
    {
        path.chop(1);
    }
    url.setPath(path + QStringLiteral("/api/websocket"));
    url.setQuery(QString());
    url.setFragment(QString());
    return url;
}

bool Settings::isComplete() const
{
    return webSocketUrl().isValid() && !accessToken.isEmpty();
}

}
