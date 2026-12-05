// SPDX-License-Identifier: GPL-2.0-or-later
#include "LightInfo.h"

#include <QJsonDocument>
#include <QTest>

using namespace hass;

namespace
{
QJsonObject state(const char* json)
{
    return QJsonDocument::fromJson(QByteArray(json)).object();
}
}

class TestLightInfo : public QObject
{
    Q_OBJECT

private slots:
    void ignoresNonLights()
    {
        QVERIFY(!LightInfo::fromState(state(R"({"entity_id":"switch.fan","state":"on"})")));
    }

    void parsesColorLight()
    {
        const auto light = LightInfo::fromState(state(R"({
            "entity_id":"light.desk","state":"on",
            "attributes":{"friendly_name":"Desk","supported_color_modes":["color_temp","xy"],
                          "rgb_color":[255,0,0],"brightness":128}})"));
        QVERIFY(light);
        QCOMPARE(light->name, QStringLiteral("Desk"));
        QCOMPARE(light->capability, ColorCapability::Color);
        QVERIFY(light->isOn);
        QCOMPARE(light->color, (Rgb{128, 0, 0}));   // scaled by brightness
    }

    void parsesColorTempOnly()
    {
        const auto light = LightInfo::fromState(state(R"({
            "entity_id":"light.hall","state":"off",
            "attributes":{"supported_color_modes":["color_temp"],
                          "min_color_temp_kelvin":2200,"max_color_temp_kelvin":4000}})"));
        QVERIFY(light);
        QCOMPARE(light->capability, ColorCapability::ColorTemp);
        QCOMPARE(light->minKelvin, 2200);
        QCOMPARE(light->maxKelvin, 4000);
        QCOMPARE(light->name, QStringLiteral("light.hall"));    // no friendly_name
        QCOMPARE(light->color, Rgb{});                          // off -> black
    }

    void brightnessAndOnOff()
    {
        QCOMPARE(LightInfo::fromState(state(R"({"entity_id":"light.a","state":"on",
            "attributes":{"supported_color_modes":["brightness"]}})"))->capability, ColorCapability::Brightness);
        QCOMPARE(LightInfo::fromState(state(R"({"entity_id":"light.b","state":"on",
            "attributes":{"supported_color_modes":["onoff"]}})"))->capability, ColorCapability::OnOff);
        QCOMPARE(LightInfo::fromState(state(R"({"entity_id":"light.c","state":"on"})"))->capability,
                 ColorCapability::OnOff);
    }

    void detectsGroups()
    {
        QVERIFY(LightInfo::fromState(state(R"({"entity_id":"light.all","state":"on",
            "attributes":{"entity_id":["light.a","light.b"]}})"))->isGroup);
        QVERIFY(LightInfo::fromState(state(R"({"entity_id":"light.hue","state":"on",
            "attributes":{"is_hue_group":true}})"))->isGroup);
        QVERIFY(!LightInfo::fromState(state(R"({"entity_id":"light.one","state":"on"})"))->isGroup);
    }

    void unavailable()
    {
        QVERIFY(!LightInfo::fromState(state(R"({"entity_id":"light.x","state":"unavailable"})"))->available);
        QVERIFY(LightInfo::fromState(state(R"({"entity_id":"light.x","state":"off"})"))->available);
    }

    void kelvinEndpoints()
    {
        const Rgb warm = kelvinToRgb(2000);
        const Rgb cold = kelvinToRgb(10000);
        QCOMPARE(warm.r, std::uint8_t{255});
        QVERIFY(warm.b < warm.g);
        QVERIFY(cold.b == 255 && cold.r < 255);
        QCOMPARE(kelvinToRgb(6600), (Rgb{255, 255, 255}));
    }
};

QTEST_APPLESS_MAIN(TestLightInfo)
#include "test_lightinfo.moc"
