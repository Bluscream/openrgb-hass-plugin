// SPDX-License-Identifier: GPL-2.0-or-later
#include "ColorMapping.h"

#include <QJsonArray>
#include <algorithm>
#include <cmath>
#include <limits>

namespace hass
{

namespace
{

constexpr int kKelvinStep = 50;

int maxChannel(Rgb c)
{
    return std::max({c.r, c.g, c.b});
}

// Colour with the brightest channel pushed to 255, so hue and brightness are separate.
Rgb normalized(Rgb c)
{
    const int peak = maxChannel(c);
    if(peak == 0)
    {
        return {};
    }
    const auto up = [peak](std::uint8_t v) {
        return static_cast<std::uint8_t>(std::lround(v * 255.0 / peak));
    };
    return {up(c.r), up(c.g), up(c.b)};
}

// Position on the warm (-1, red) to cold (+1, blue) axis, the only axis a
// colour-temperature light can move along.
double coolness(Rgb c)
{
    const int peak = maxChannel(c);
    return peak == 0 ? 0.0 : (c.b - c.r) / static_cast<double>(peak);
}

QJsonObject turnOn(int brightness)
{
    return {{QStringLiteral("brightness"), std::clamp(brightness, 1, 255)},
            {QStringLiteral("transition"), 0}};
}

}

int closestKelvin(Rgb color, int minKelvin, int maxKelvin)
{
    const double target = coolness(color);
    if(minKelvin > maxKelvin)
    {
        std::swap(minKelvin, maxKelvin);
    }

    int    best         = maxKelvin;
    double bestDistance = std::numeric_limits<double>::max();
    for(int k = minKelvin; k <= maxKelvin; k += kKelvinStep)
    {
        const double d = std::abs(target - coolness(kelvinToRgb(k)));
        if(d < bestDistance)
        {
            bestDistance = d;
            best         = k;
        }
    }
    return best;
}

LightCommand mapColor(Rgb color, const LightInfo& light, const MappingOptions& options)
{
    const int peak = maxChannel(color);

    if(peak == 0)
    {
        if(options.blackTurnsOff || light.capability == ColorCapability::OnOff)
        {
            return {QStringLiteral("turn_off"), {{QStringLiteral("transition"), 0}}};
        }
        return {QStringLiteral("turn_on"), turnOn(1)};
    }

    switch(light.capability)
    {
        case ColorCapability::Color:
        {
            const Rgb   full = normalized(color);
            QJsonObject data = turnOn(peak);
            data.insert(QStringLiteral("rgb_color"), QJsonArray{full.r, full.g, full.b});
            return {QStringLiteral("turn_on"), data};
        }
        case ColorCapability::ColorTemp:
        {
            QJsonObject data = turnOn(peak);
            data.insert(QStringLiteral("color_temp_kelvin"), closestKelvin(color, light.minKelvin, light.maxKelvin));
            return {QStringLiteral("turn_on"), data};
        }
        case ColorCapability::Brightness:
            return {QStringLiteral("turn_on"), turnOn(peak)};
        case ColorCapability::OnOff:
            break;
    }
    return {QStringLiteral("turn_on"), {}};
}

}
