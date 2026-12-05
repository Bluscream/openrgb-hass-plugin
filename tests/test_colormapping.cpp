// SPDX-License-Identifier: GPL-2.0-or-later
#include "ColorMapping.h"

#include <QJsonArray>
#include <QTest>

using namespace hass;

namespace
{
LightInfo light(ColorCapability capability)
{
    LightInfo l;
    l.entityId   = QStringLiteral("light.test");
    l.capability = capability;
    l.minKelvin  = 2000;
    l.maxKelvin  = 6500;
    return l;
}
}

class TestColorMapping : public QObject
{
    Q_OBJECT

private slots:
    void colorLightSplitsHueAndBrightness()
    {
        const LightCommand cmd = mapColor({100, 50, 0}, light(ColorCapability::Color), {});
        QCOMPARE(cmd.service, QStringLiteral("turn_on"));
        QCOMPARE(cmd.data.value(QStringLiteral("brightness")).toInt(), 100);
        QCOMPARE(cmd.data.value(QStringLiteral("rgb_color")).toArray(), (QJsonArray{255, 128, 0}));
        QCOMPARE(cmd.data.value(QStringLiteral("transition")).toInt(), 0);
    }

    void blackTurnsOffByDefault()
    {
        QCOMPARE(mapColor({0, 0, 0}, light(ColorCapability::Color), {}).service, QStringLiteral("turn_off"));
    }

    void blackCanDimInstead()
    {
        const LightCommand cmd = mapColor({0, 0, 0}, light(ColorCapability::Brightness), MappingOptions{false});
        QCOMPARE(cmd.service, QStringLiteral("turn_on"));
        QCOMPARE(cmd.data.value(QStringLiteral("brightness")).toInt(), 1);
    }

    void onOffLightAlwaysTurnsOffOnBlack()
    {
        QCOMPARE(mapColor({0, 0, 0}, light(ColorCapability::OnOff), MappingOptions{false}).service,
                 QStringLiteral("turn_off"));
        QCOMPARE(mapColor({10, 0, 0}, light(ColorCapability::OnOff), {}).service, QStringLiteral("turn_on"));
    }

    void brightnessOnlyUsesPeakChannel()
    {
        const LightCommand cmd = mapColor({20, 200, 40}, light(ColorCapability::Brightness), {});
        QCOMPARE(cmd.data.value(QStringLiteral("brightness")).toInt(), 200);
        QVERIFY(!cmd.data.contains(QStringLiteral("rgb_color")));
    }

    void colorTempPicksWarmForOrange()
    {
        const LightCommand cmd = mapColor({255, 140, 40}, light(ColorCapability::ColorTemp), {});
        const int kelvin = cmd.data.value(QStringLiteral("color_temp_kelvin")).toInt();
        QVERIFY2(kelvin < 3000, qPrintable(QString::number(kelvin)));
    }

    void colorTempPicksColdForBlueishWhite()
    {
        QVERIFY(closestKelvin({200, 220, 255}, 2000, 6500) > 5500);
    }

    void colorTempStaysInRange()
    {
        QCOMPARE(closestKelvin({0, 0, 255}, 2700, 4000), 4000);   // as blue as it gets
        QCOMPARE(closestKelvin({255, 0, 0}, 2700, 4000), 2700);   // as red as it gets
        QCOMPARE(closestKelvin({255, 0, 0}, 4000, 2700), 2700);   // swapped range
    }
};

QTEST_APPLESS_MAIN(TestColorMapping)
#include "test_colormapping.moc"
