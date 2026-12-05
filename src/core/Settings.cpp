// SPDX-License-Identifier: GPL-2.0-or-later
#include "Settings.h"

#include <QJsonArray>
#include <algorithm>

namespace hass
{

namespace
{
QJsonArray sortedArray(const QSet<QString>& set)
{
    QStringList sorted(set.begin(), set.end());
    sorted.sort();
    return QJsonArray::fromStringList(sorted);
}

QSet<QString> stringSet(const QJsonValue& value)
{
    QSet<QString> set;
    for(const QJsonValue& v : value.toArray())
    {
        if(v.isString() && !v.toString().isEmpty())
        {
            set.insert(v.toString());
        }
    }
    return set;
}
}

bool Settings::hiddenByDefault(const LightInfo& light)
{
    return light.isGroup || light.isOpenRgbLoop();
}

bool Settings::isShown(const LightInfo& light) const
{
    if(excludedEntities.contains(light.entityId))
    {
        return false;
    }
    return !hiddenByDefault(light) || includedEntities.contains(light.entityId);
}

void Settings::setShown(const LightInfo& light, bool shown)
{
    excludedEntities.remove(light.entityId);
    includedEntities.remove(light.entityId);
    if(shown && hiddenByDefault(light))
    {
        includedEntities.insert(light.entityId);
    }
    else if(!shown && !hiddenByDefault(light))
    {
        excludedEntities.insert(light.entityId);
    }
}

QJsonObject Settings::toJson() const
{
    return QJsonObject{
        {QStringLiteral("server_url"),     serverUrl},
        {QStringLiteral("access_token"),   accessToken},
        {QStringLiteral("min_interval_ms"), minIntervalMs},
        {QStringLiteral("sync_from_hass"), syncFromHass},
        {QStringLiteral("black_turns_off"), blackTurnsOff},
        {QStringLiteral("excluded"),       sortedArray(excludedEntities)},
        {QStringLiteral("included"),       sortedArray(includedEntities)},
    };
}

Settings Settings::fromJson(const QJsonObject& json)
{
    Settings s;
    s.serverUrl     = json.value(QStringLiteral("server_url")).toString(s.serverUrl).trimmed();
    s.accessToken   = json.value(QStringLiteral("access_token")).toString().trimmed();
    s.minIntervalMs = std::clamp(json.value(QStringLiteral("min_interval_ms")).toInt(s.minIntervalMs),
                                 kMinIntervalFloorMs, kMinIntervalCeilingMs);
    s.syncFromHass     = json.value(QStringLiteral("sync_from_hass")).toBool(s.syncFromHass);
    s.blackTurnsOff    = json.value(QStringLiteral("black_turns_off")).toBool(s.blackTurnsOff);
    s.excludedEntities = stringSet(json.value(QStringLiteral("excluded")));
    s.includedEntities = stringSet(json.value(QStringLiteral("included")));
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
