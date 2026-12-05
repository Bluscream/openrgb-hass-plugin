// SPDX-License-Identifier: GPL-2.0-or-later
#include "LightDevice.h"

#include <thread>
#include <utility>

namespace hass
{

namespace
{

RGBColor toRgbColor(Rgb c)
{
    return static_cast<RGBColor>(c.r) | (static_cast<RGBColor>(c.g) << 8) | (static_cast<RGBColor>(c.b) << 16);
}

Rgb fromRgbColor(RGBColor c)
{
    return {static_cast<std::uint8_t>(c & 0xFFU), static_cast<std::uint8_t>((c >> 8) & 0xFFU),
            static_cast<std::uint8_t>((c >> 16) & 0xFFU)};
}

}

LightDevice::LightDevice(OpenRGBPluginAPIInterface* api, std::shared_ptr<CommandQueue> queue, const LightInfo& info,
                         const MappingOptions& options)
    : api_(api)
    , queue_(std::move(queue))
    , entityId_(info.entityId)
    , info_(info)
    , options_(options)
{
    RGBController_Setup setup{};
    fillSetup(setup, info);
    controller_ = api_->CreateVirtualRGBController(&setup);
    controller_->SetColor(0, toRgbColor(info.color));
}

LightDevice::~LightDevice() = default;

void LightDevice::fillSetup(RGBController_Setup& setup, const LightInfo& info)
{
    setup.name          = info.name.toStdString();
    setup.vendor        = "Home Assistant";
    setup.description   = "Home Assistant light (" + info.capabilityName().toStdString() + ")";
    setup.location      = "Home Assistant: " + info.entityId.toStdString();
    setup.serial        = info.entityId.toStdString();
    setup.version       = HASS_PLUGIN_VERSION;
    setup.type          = DEVICE_TYPE_LIGHT;
    setup.flags         = CONTROLLER_FLAG_VIRTUAL;
    setup.active_mode   = 0;

    mode direct;
    direct.name       = "Direct";
    direct.value      = 0;
    direct.flags      = MODE_FLAG_HAS_PER_LED_COLOR;
    direct.color_mode = MODE_COLORS_PER_LED;
    setup.modes       = {direct};

    zone light_zone;
    light_zone.name       = "Light";
    light_zone.type       = ZONE_TYPE_SINGLE;
    light_zone.leds_count = 1;
    light_zone.leds_min   = 1;
    light_zone.leds_max   = 1;
    setup.zones           = {light_zone};

    led light_led;
    light_led.name = info.name.toStdString();
    setup.leds     = {light_led};

    setup.object_ptr            = this;
    setup.DeviceUpdateLEDs      = &LightDevice::UpdateLEDs;
    setup.DeviceUpdateZoneLEDs  = &LightDevice::UpdateZoneLEDs;
    setup.DeviceUpdateSingleLED = &LightDevice::UpdateSingleLED;
    setup.DeviceUpdateMode      = &LightDevice::UpdateMode;
}

void LightDevice::registerAsync()
{
    api_->RegisterVirtualRGBControllerInThread(controller_);
}

void LightDevice::applyState(const LightInfo& info, bool mirrorColor)
{
    bool renamed = false;
    {
        const std::lock_guard lock(infoMutex_);
        renamed = info.name != info_.name || info.capability != info_.capability;
        info_   = info;
    }

    if(renamed)
    {
        RGBController_Setup setup{};
        fillSetup(setup, info);
        api_->UpdateVirtualRGBController(controller_, &setup);
    }
    if(mirrorColor)
    {
        // Our own commands come back as state changes too; those colours already match.
        mirroring_ = true;
        controller_->SetColor(0, toRgbColor(info.color));
        mirroring_ = false;
        queue_->invalidate(entityId_);
    }
}

void LightDevice::setOptions(const MappingOptions& options)
{
    const std::lock_guard lock(infoMutex_);
    options_ = options;
}

LightInfo LightDevice::info() const
{
    const std::lock_guard lock(infoMutex_);
    return info_;
}

void LightDevice::retireAsync(std::shared_ptr<LightDevice> device)
{
    std::thread([device = std::move(device)] {
        device->api_->UnregisterVirtualRGBController(device->controller_);
        device->api_->DeleteVirtualRGBController(device->controller_);
        device->controller_ = nullptr;
    }).detach();
}

void LightDevice::onColorsChanged()
{
    if(mirroring_ || controller_ == nullptr)
    {
        return;
    }

    LightInfo      info;
    MappingOptions options;
    {
        const std::lock_guard lock(infoMutex_);
        info    = info_;
        options = options_;
    }
    if(!info.available)
    {
        return;
    }
    queue_->submit(entityId_, mapColor(fromRgbColor(controller_->GetColor(0)), info, options));
}

void LightDevice::UpdateLEDs(void* self)
{
    static_cast<LightDevice*>(self)->onColorsChanged();
}

void LightDevice::UpdateZoneLEDs(void* self, int /*zone*/)
{
    static_cast<LightDevice*>(self)->onColorsChanged();
}

void LightDevice::UpdateSingleLED(void* self, int /*led*/)
{
    static_cast<LightDevice*>(self)->onColorsChanged();
}

void LightDevice::UpdateMode(void* self)
{
    static_cast<LightDevice*>(self)->onColorsChanged();
}

}
