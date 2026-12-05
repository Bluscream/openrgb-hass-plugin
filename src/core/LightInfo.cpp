// SPDX-License-Identifier: GPL-2.0-or-later
#include "LightInfo.h"

#include <QJsonArray>
#include <algorithm>
#include <cmath>

namespace hass
{

namespace
{

ColorCapability capabilityFromModes(const QJsonArray& modes)
{
    bool colorTemp  = false;
    bool brightness = false;

    for(const QJsonValue& v : modes)
    {
        const QString m = v.toString();
        if(m == QStringLiteral("hs") || m == QStringLiteral("rgb") || m == QStringLiteral("rgbw")
           || m == QStringLiteral("rgbww") || m == QStringLiteral("xy"))
        {
            return ColorCapability::Color;
        }
        colorTemp  = colorTemp || m == QStringLiteral("color_temp");
        brightness = brightness || m == QStringLiteral("brightness") || m == QStringLiteral("white");
    }

    if(colorTemp)
    {
        return ColorCapability::ColorTemp;
    }
    return brightness ? ColorCapability::Brightness : ColorCapability::OnOff;
}

std::uint8_t channel(double value)
{
    return static_cast<std::uint8_t>(std::lround(std::clamp(value, 0.0, 255.0)));
}

Rgb scaled(Rgb c, int brightness)
{
    const double f = std::clamp(brightness, 0, 255) / 255.0;
    return {channel(c.r * f), channel(c.g * f), channel(c.b * f)};
}

std::optional<Rgb> rgbAttribute(const QJsonObject& attrs)
{
    const QJsonArray rgb = attrs.value(QStringLiteral("rgb_color")).toArray();
    if(rgb.size() != 3)
    {
        return std::nullopt;
    }
    return Rgb{channel(rgb.at(0).toDouble()), channel(rgb.at(1).toDouble()), channel(rgb.at(2).toDouble())};
}

Rgb currentColor(const QJsonObject& attrs, ColorCapability capability)
{
    const int brightness = attrs.value(QStringLiteral("brightness")).toInt(255);

    if(capability == ColorCapability::Color)
    {
        if(const auto rgb = rgbAttribute(attrs))
        {
            return scaled(*rgb, brightness);
        }
    }
    if(capability == ColorCapability::Color || capability == ColorCapability::ColorTemp)
    {
        const int kelvin = attrs.value(QStringLiteral("color_temp_kelvin")).toInt(0);
        if(kelvin > 0)
        {
            return scaled(kelvinToRgb(kelvin), brightness);
        }
    }
    return scaled(Rgb{255, 255, 255}, brightness);
}

}

std::optional<LightInfo> LightInfo::fromState(const QJsonObject& state)
{
    const QString entityId = state.value(QStringLiteral("entity_id")).toString();
    if(!entityId.startsWith(QStringLiteral("light.")))
    {
        return std::nullopt;
    }

    const QJsonObject attrs = state.value(QStringLiteral("attributes")).toObject();
    const QString     st    = state.value(QStringLiteral("state")).toString();

    LightInfo info;
    info.entityId   = entityId;
    info.name       = attrs.value(QStringLiteral("friendly_name")).toString(entityId);
    info.capability = capabilityFromModes(attrs.value(QStringLiteral("supported_color_modes")).toArray());
    info.minKelvin  = attrs.value(QStringLiteral("min_color_temp_kelvin")).toInt(info.minKelvin);
    info.maxKelvin  = attrs.value(QStringLiteral("max_color_temp_kelvin")).toInt(info.maxKelvin);
    info.isGroup    = attrs.value(QStringLiteral("entity_id")).isArray()
                   || attrs.value(QStringLiteral("is_hue_group")).toBool(false);
    info.available  = st != QStringLiteral("unavailable") && st != QStringLiteral("unknown");
    info.isOn       = st == QStringLiteral("on");
    info.color      = info.isOn ? currentColor(attrs, info.capability) : Rgb{};

    if(info.minKelvin > info.maxKelvin)
    {
        std::swap(info.minKelvin, info.maxKelvin);
    }
    return info;
}

QString LightInfo::capabilityName() const
{
    switch(capability)
    {
        case ColorCapability::Color:      return QStringLiteral("colour");
        case ColorCapability::ColorTemp:  return QStringLiteral("colour temperature");
        case ColorCapability::Brightness: return QStringLiteral("brightness");
        case ColorCapability::OnOff:      return QStringLiteral("on/off");
    }
    return QStringLiteral("on/off");
}

// Tanner Helland's black-body approximation (valid 1000 K - 40000 K).
Rgb kelvinToRgb(int kelvin)
{
    const double t = std::clamp(kelvin, 1000, 40000) / 100.0;

    const double red   = t <= 66.0 ? 255.0 : 329.698727446 * std::pow(t - 60.0, -0.1332047592);
    const double green = t <= 66.0 ? 99.4708025861 * std::log(t) - 161.1195681661
                                   : 288.1221695283 * std::pow(t - 60.0, -0.0755148492);
    double blue = 255.0;
    if(t < 66.0)
    {
        blue = t <= 19.0 ? 0.0 : 138.5177312231 * std::log(t - 10.0) - 305.0447927307;
    }
    return {channel(red), channel(green), channel(blue)};
}

}
