// SPDX-License-Identifier: GPL-2.0-or-later
// Check of HassClient against a real Home Assistant (token from HASS_TOKEN):
//
//   hass_probe <server-url>                        read-only: lists all lights and exits
//   hass_probe <server-url> --set <entity> R G B   sends the command the plugin would send
//                                                  for that colour, prints the resulting state
#include "ColorMapping.h"
#include "HassClient.h"
#include "Settings.h"

#include <QCoreApplication>
#include <QJsonDocument>
#include <QTextStream>
#include <QTimer>

namespace
{

void printLights(QTextStream& out, const QList<hass::LightInfo>& lights)
{
    int loops = 0;
    for(const hass::LightInfo& l : lights)
    {
        loops += l.isOpenRgbLoop() ? 1 : 0;
        const QString state = l.available ? (l.isOn ? QStringLiteral("on") : QStringLiteral("off"))
                                          : QStringLiteral("unavailable");
        out << QStringLiteral("%1 | %2 | %3 | %4%5%6\n")
                   .arg(l.entityId, -48)
                   .arg(l.capabilityName(), -18)
                   .arg(l.platform, -10)
                   .arg(state)
                   .arg(l.isGroup ? QStringLiteral(" group") : QString())
                   .arg(l.isOpenRgbLoop() ? QStringLiteral(" OPENRGB-LOOP") : QString());
    }
    out << lights.size() << " lights, " << loops << " from OpenRGB" << Qt::endl;
}

struct SetRequest
{
    QString   entityId;
    hass::Rgb color;
};

}

int main(int argc, char** argv)
{
    QCoreApplication  app(argc, argv);
    QTextStream       out(stdout);
    const QStringList args = QCoreApplication::arguments();

    hass::Settings settings;
    settings.serverUrl   = args.value(1, QStringLiteral("http://homeassistant.local:8123"));
    settings.accessToken = qEnvironmentVariable("HASS_TOKEN");

    std::optional<SetRequest> set;
    if(args.size() == 7 && args.at(2) == QStringLiteral("--set"))
    {
        const auto channel = [&](int i) { return static_cast<std::uint8_t>(std::clamp(args.at(i).toInt(), 0, 255)); };
        set = SetRequest{args.at(3), {channel(4), channel(5), channel(6)}};
    }
    if(!settings.isComplete() || (args.size() > 2 && !set))
    {
        out << "usage: hass_probe <server-url> [--set <entity> R G B]  (HASS_TOKEN must be set)\n";
        return 2;
    }

    hass::HassClient client;
    QObject::connect(&client, &hass::HassClient::statusChanged, [&](hass::HassClient::Status status, const QString& text) {
        out << "status: " << text << Qt::endl;
        if(status == hass::HassClient::Status::AuthFailed)
        {
            app.exit(1);
        }
    });
    QObject::connect(&client, &hass::HassClient::serviceFailed, [&](const QString& entity, const QString& message) {
        out << "FAILED " << entity << ": " << message << Qt::endl;
        app.exit(1);
    });
    QObject::connect(&client, &hass::HassClient::lightsLoaded, [&](const QList<hass::LightInfo>& lights) {
        if(!set)
        {
            printLights(out, lights);
            app.exit(lights.isEmpty() ? 1 : 0);
            return;
        }
        const auto light = std::find_if(lights.begin(), lights.end(),
                                        [&](const hass::LightInfo& l) { return l.entityId == set->entityId; });
        if(light == lights.end())
        {
            out << "no such light: " << set->entityId << Qt::endl;
            app.exit(1);
            return;
        }
        const hass::LightCommand cmd = hass::mapColor(set->color, *light, {});
        out << "sending light." << cmd.service << " "
            << QString::fromUtf8(QJsonDocument(cmd.data).toJson(QJsonDocument::Compact)) << Qt::endl;
        client.callService(set->entityId, cmd);
    });
    QObject::connect(&client, &hass::HassClient::lightChanged, [&](const hass::LightInfo& light) {
        if(set && light.entityId == set->entityId)
        {
            out << "new state: " << (light.isOn ? "on" : "off") << " rgb=" << light.color.r << "," << light.color.g
                << "," << light.color.b << Qt::endl;
            app.exit(0);
        }
    });

    QTimer::singleShot(20000, &app, [&] {
        out << "timeout" << Qt::endl;
        app.exit(3);
    });
    client.start(settings.webSocketUrl(), settings.accessToken);
    return QCoreApplication::exec();
}
