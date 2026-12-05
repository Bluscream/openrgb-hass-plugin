// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "CommandQueue.h"
#include "LightInfo.h"

#include "OpenRGBPluginInterface.h"

#include <atomic>
#include <memory>
#include <mutex>

namespace hass
{

// One Home Assistant light registered in OpenRGB as a virtual 1-LED device.
//
// OpenRGB calls the static Update* callbacks from whatever thread changed the colour
// (UI, Effects plugin, SDK server). They only read the colour and hand a command to the
// shared CommandQueue, which the plugin drains on its own thread.
class LightDevice
{
public:
    LightDevice(OpenRGBPluginAPIInterface* api, std::shared_ptr<CommandQueue> queue, const LightInfo& info,
                const MappingOptions& options);
    ~LightDevice();

    LightDevice(const LightDevice&)            = delete;
    LightDevice& operator=(const LightDevice&) = delete;
    LightDevice(LightDevice&&)                 = delete;
    LightDevice& operator=(LightDevice&&)      = delete;

    // Asynchronously adds the device to OpenRGB's device list (safe from the UI thread).
    void registerAsync();

    // Updates name/capabilities from a new HA state; mirrors the colour into OpenRGB when
    // `mirrorColor` is set. Never sends anything back to HA.
    void applyState(const LightInfo& info, bool mirrorColor);
    void setOptions(const MappingOptions& options);

    [[nodiscard]] const QString& entityId() const { return entityId_; }
    [[nodiscard]] LightInfo info() const;

    // Unregisters from OpenRGB and frees the OpenRGB controller on a background thread
    // (OpenRGB requires that off the UI thread). The device object itself stays alive
    // until that is done because the thread holds a shared_ptr to it.
    static void retireAsync(std::shared_ptr<LightDevice> device);

private:
    static void UpdateLEDs(void* self);
    static void UpdateZoneLEDs(void* self, int zone);
    static void UpdateSingleLED(void* self, int led);
    static void UpdateMode(void* self);

    void onColorsChanged();
    void fillSetup(RGBController_Setup& setup, const LightInfo& info);

    OpenRGBPluginAPIInterface*    api_;
    std::shared_ptr<CommandQueue> queue_;
    QString                       entityId_;
    RGBControllerInterface*       controller_ = nullptr;   // owned by OpenRGB's plugin API

    mutable std::mutex            infoMutex_;
    LightInfo                     info_;
    MappingOptions                options_;
    std::atomic_bool              mirroring_{false};        // suppress echo while mirroring HA -> OpenRGB
};

}
