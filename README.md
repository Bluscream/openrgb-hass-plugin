# OpenRGB Home Assistant Plugin

> [!WARNING]
> **Deprecated and archived.** This C++ version is no longer maintained. Use the Rust rewrite
> **[openrgb-hass-plugin-rs](https://github.com/Bluscream/openrgb-hass-plugin-rs)**
> ([releases](https://github.com/Bluscream/openrgb-hass-plugin-rs/releases)) instead. It reads the same
> `HassPlugin` settings, so your server URL, token and light choices carry over. Remove this plugin's
> `OpenRGBHassPlugin.dll` and `Qt6WebSockets.dll` from the plugins folder before installing it; running both
> creates every light twice.
>
> The last C++ builds stay available: [v0.1.0](https://github.com/Bluscream/openrgb-hass-plugin/releases/tag/v0.1.0)
> and [cpp-v0.2.0](https://github.com/Bluscream/openrgb-hass-plugin/releases/tag/cpp-v0.2.0) (branch `cpp`).

Makes every [Home Assistant](https://www.home-assistant.io/) light an [OpenRGB](https://openrgb.org/) device.
Colour them from OpenRGB, save them in profiles, or drive them with the
[Effects plugin](https://gitlab.com/OpenRGBDevelopers/OpenRGBEffectsPlugin), together with your PC hardware.

This is the opposite direction of Home Assistant's own
[OpenRGB integration](https://www.home-assistant.io/integrations/openrgb/), which puts OpenRGB devices into Home
Assistant. It answers [OpenRGB issue #4218](https://gitlab.com/CalcProgrammer1/OpenRGB/-/issues/4218).

## Features

- Connects over the Home Assistant **WebSocket API** with a long-lived access token and reconnects on its own
  (1 s up to 30 s back-off).
- Every `light.*` entity becomes a one-LED OpenRGB device of type *Light*, named after the entity.
- **Uses what each light can do** (`supported_color_modes`):

  | Light supports | OpenRGB colour becomes |
  |---|---|
  | colour (`hs`, `rgb`, `rgbw`, `rgbww`, `xy`) | `rgb_color` at full saturation + `brightness` from the brightest channel |
  | colour temperature only | the closest colour temperature in the light's range (warm for red/orange, cold for blue) + brightness |
  | brightness only | brightness from the brightest channel |
  | on/off only | on when any channel is lit |

  Black turns the light off (optional: dimmest setting instead). Every command uses `transition: 0`, so lights
  follow effects instead of fading behind them.
- **Rate-limited per light, latest colour wins.** Effects push 30-60 frames per second, Zigbee and cloud lights
  handle about one or two commands per second. The plugin keeps only the newest colour for each light, sends at
  most one command per light per interval (default 500 ms, 50-10000 ms) and skips repeats of what the light
  already shows. One slow light never delays the others.
- **Live state from Home Assistant**: lights added, removed or renamed in Home Assistant appear, disappear or
  change in OpenRGB, and changes made in Home Assistant show up in OpenRGB (optional).
- **You choose which lights appear.** Every light has a checkbox in the tab, e.g. to hide lights OpenRGB already
  controls directly. Two kinds start hidden but can be shown: light groups (they repeat their member lights) and
  lights that Home Assistant's OpenRGB integration created from OpenRGB devices (recognised through the entity
  registry; showing them would send their colours back to OpenRGB in a loop).

## Requirements

- OpenRGB **1.1** or newer (plugin API 5 with virtual devices). Builds against the `release_1.1` headers.
- Home Assistant with a long-lived access token (*Profile → Security → Long-lived access tokens*). An
  administrator token also lets the plugin read the entity registry for the loop protection above.

## Install

### Windows

Download `OpenRGBHassPlugin-windows-x64.zip` from the [releases](https://github.com/Bluscream/openrgb-hass-plugin/releases)
and put **both** files into `%APPDATA%\OpenRGB\plugins\`:

- `OpenRGBHassPlugin.dll`: the plugin
- `Qt6WebSockets.dll`: Qt's WebSocket library, which OpenRGB does not ship. The plugin loads it from its own
  folder. OpenRGB lists it in the log as "does not have a MetaData field, skipping"; that is expected.

The release is built with Qt 6.8.3 and MSVC, the same as official OpenRGB 1.1 for Windows.

### Linux

Build from source (below) and copy `libOpenRGBHassPlugin.so` to `~/.config/OpenRGB/plugins/`. Install Qt 6
WebSockets from your distribution (e.g. `qt6-websockets`), in the same Qt version OpenRGB uses.

## Use

1. Start OpenRGB and open the **Home Assistant** tab.
2. Enter the server URL (e.g. `http://homeassistant.local:8123`) and the access token, then **Save & connect**.
3. The lights appear in OpenRGB's device list. Untick a light under *Lights* to leave it out.

Settings are stored in OpenRGB's settings file (`OpenRGB.json`, key `HassPlugin`), including the token in plain
text, like other OpenRGB plugin settings. Use a dedicated Home Assistant user and token for the plugin if
that matters to you.

### What to expect

Home Assistant lights are not LED strips. Each colour change is a service call that goes through Home Assistant
and the light's radio or cloud, so expect a noticeable delay and roughly one or two updates per second on Zigbee
and cloud lights. Fast effects therefore look stepped on them. Wi-Fi/ESPHome lights handle shorter intervals
(100-200 ms). Lights that OpenRGB already supports directly (Philips Hue, WiZ, Yeelight, LIFX, Nanoleaf, Govee,
Elgato, Kasa, WLED over DDP/E1.31) are faster when used through OpenRGB's own drivers; untick them here then.

OpenRGB's SDK server only serves hardware devices, not devices added by plugins, so SDK clients (including Home
Assistant's OpenRGB integration) do not see these lights. That also means they cannot loop back through it.

## Build

Needs CMake 3.21+, a C++20 compiler and Qt 6.5+ with the WebSockets module.

```sh
git clone --recurse-submodules https://github.com/Bluscream/openrgb-hass-plugin
cd openrgb-hass-plugin
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/path/to/Qt/6.8.3/<kit>
cmake --build build
ctest --test-dir build --output-on-failure
```

On Windows, `scripts\build.ps1 -QtDir C:\Qt\6.8.3\msvc2022_64` runs the whole gate (configure, build with
warnings as errors, tests).

Use the same Qt version and compiler as your OpenRGB build; a plugin built against a different Qt will not load.

`build/hass_probe <server-url>` (token in `HASS_TOKEN`) is a read-only check of the connection: it lists all lights
with their capabilities and integration and sends nothing.

## Layout

| Path | What |
|---|---|
| `src/core/` | No OpenRGB types; unit-tested. `HassClient` (WebSocket API), `LightInfo` (entity parsing), `ColorMapping` (colour → service call), `CommandQueue` (per-light throttling), `Settings` |
| `src/plugin/` | The OpenRGB side: `HassPlugin` (plugin interface), `LightDevice` (virtual device per light), `SettingsWidget` (tab), `DependencyLoader` (Windows DLL loading) |
| `tests/` | Qt Test unit tests, the size-limit check and `hass_probe` |
| `OpenRGB/` | OpenRGB headers (submodule, pinned to `release_1.1`) |

## License

GPL-2.0-or-later, like OpenRGB, whose plugin headers it is built against.
