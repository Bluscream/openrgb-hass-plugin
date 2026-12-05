// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "LightInfo.h"

#include <QJsonObject>
#include <QString>

namespace hass
{

// One light.turn_on / light.turn_off call, without the target.
struct LightCommand
{
    QString     service;    // "turn_on" or "turn_off"
    QJsonObject data;       // service_data without entity_id

    friend bool operator==(const LightCommand&, const LightCommand&) = default;
};

struct MappingOptions
{
    bool blackTurnsOff = true;  // false: black becomes the dimmest "on" state instead
};

// Translates an OpenRGB colour into the best command the light supports:
//   colour lights        -> rgb_color (full saturation) + brightness (= max channel)
//   colour temperature   -> closest colour temperature in the light's range + brightness
//   brightness only      -> brightness (= max channel)
//   on/off only          -> on when any channel is lit
// Every turn_on uses transition 0 so lights follow effects instead of fading behind them.
[[nodiscard]] LightCommand mapColor(Rgb color, const LightInfo& light, const MappingOptions& options);

// Colour temperature in [minKelvin, maxKelvin] whose white point best matches the hue of `color`.
[[nodiscard]] int closestKelvin(Rgb color, int minKelvin, int maxKelvin);

}
