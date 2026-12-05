// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QJsonObject>
#include <QString>
#include <cstdint>
#include <optional>

namespace hass
{

// What a light can do, derived from its "supported_color_modes" attribute.
enum class ColorCapability
{
    Color,          // hs / rgb / rgbw / rgbww / xy: full colour
    ColorTemp,      // color_temp only: white with adjustable temperature
    Brightness,     // brightness only
    OnOff,          // onoff only (or unknown)
};

struct Rgb
{
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;

    friend bool operator==(const Rgb&, const Rgb&) = default;
};

// A Home Assistant light entity as far as this plugin cares.
struct LightInfo
{
    QString         entityId;           // light.kitchen
    QString         name;               // friendly_name, falls back to entityId
    ColorCapability capability = ColorCapability::OnOff;
    int             minKelvin  = 2000;
    int             maxKelvin  = 6500;
    QString         platform;           // integration from the entity registry ("hue", "openrgb", ...)
    bool            isGroup    = false; // HA light group or Hue/ZHA group
    bool            available  = true;  // state is not "unavailable"/"unknown"
    bool            isOn       = false;
    Rgb             color;              // current colour scaled by brightness (black when off)

    // Parses a HA state object ({"entity_id": ..., "state": ..., "attributes": {...}}).
    // Returns nothing for non-light entities.
    [[nodiscard]] static std::optional<LightInfo> fromState(const QJsonObject& state);

    [[nodiscard]] QString capabilityName() const;

    // Lights that HA's own OpenRGB integration creates from OpenRGB devices. Exposing them in
    // OpenRGB again would make every colour change loop back to itself.
    [[nodiscard]] bool isOpenRgbLoop() const { return platform == QStringLiteral("openrgb"); }
};

// Approximate sRGB colour of a black-body source at the given temperature.
[[nodiscard]] Rgb kelvinToRgb(int kelvin);

}
