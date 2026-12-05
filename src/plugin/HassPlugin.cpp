// SPDX-License-Identifier: GPL-2.0-or-later
#include "HassPlugin.h"

#include "DependencyLoader.h"
#include "SettingsWidget.h"

#include <QJsonDocument>
#include <algorithm>

namespace hass
{

namespace
{
// OpenRGB LogManager levels.
constexpr unsigned int kLogError   = 1;
constexpr unsigned int kLogWarning = 2;
constexpr unsigned int kLogInfo    = 3;

constexpr int  kFlushIntervalMs = 25;
const char*    kSettingsKey     = "HassPlugin";
}

HassPlugin::HassPlugin()
    : queue_(std::make_shared<CommandQueue>(Settings{}.minIntervalMs))
{
    flushTimer_.setInterval(kFlushIntervalMs);
    connect(&flushTimer_, &QTimer::timeout, this, &HassPlugin::flushQueue);
}

HassPlugin::~HassPlugin() = default;

HassClient* HassPlugin::client()
{
    if(client_ || dependenciesChecked_)
    {
        return client_.get();
    }

    // Must happen before the first QWebSocket exists (see DependencyLoader.h). Without the
    // library a QWebSocket would crash OpenRGB, so the plugin stays inactive instead.
    dependenciesChecked_ = true;
    loadError_           = loadBundledDependencies();
    if(!loadError_.isEmpty())
    {
        log(kLogError, loadError_);
        return nullptr;
    }

    client_ = std::make_unique<HassClient>();
    connect(client_.get(), &HassClient::lightsLoaded, this, &HassPlugin::onLightsLoaded);
    connect(client_.get(), &HassClient::lightChanged, this, &HassPlugin::onLightChanged);
    connect(client_.get(), &HassClient::lightRemoved, this, &HassPlugin::onLightRemoved);
    connect(client_.get(), &HassClient::statusChanged, this, [this](HassClient::Status status, const QString& text) {
        log(status == HassClient::Status::AuthFailed ? kLogError : kLogInfo, text);
    });
    connect(client_.get(), &HassClient::serviceFailed, this, [this](const QString& entityId, const QString& message) {
        log(kLogWarning, QStringLiteral("%1: %2").arg(entityId, message));
    });
    return client_.get();
}

OpenRGBPluginInfo HassPlugin::GetPluginInfo()
{
    OpenRGBPluginInfo info;
    info.Name            = "Home Assistant";
    info.Description     = "Makes every Home Assistant light an OpenRGB device";
    info.Version         = HASS_PLUGIN_VERSION;
    info.Commit          = "";
    info.URL             = "https://github.com/Bluscream/openrgb-hass-plugin";
    info.Location        = OPENRGB_PLUGIN_LOCATION_TOP;
    info.Label           = "Home Assistant";
    info.ProtocolVersion = 0;
    return info;
}

unsigned int HassPlugin::GetPluginAPIVersion()
{
    return OPENRGB_PLUGIN_API_VERSION;
}

void HassPlugin::Load(OpenRGBPluginAPIInterface* plugin_api_ptr)
{
    api_ = plugin_api_ptr;
    clock_.start();
    loadSettings();
    flushTimer_.start();
    reconnect();
}

QWidget* HassPlugin::GetWidget()
{
    if(!widget_)
    {
        widget_ = new SettingsWidget(this);   // OpenRGB takes ownership of the tab widget
    }
    return widget_;
}

QMenu* HassPlugin::GetTrayMenu()
{
    return nullptr;
}

void HassPlugin::Unload()
{
    flushTimer_.stop();
    if(client_)
    {
        client_->stop();
    }
    for(auto& device : devices_)
    {
        LightDevice::retireAsync(device);
    }
    devices_.clear();
    queue_->clear();
}

void HassPlugin::OnProfileAboutToLoad() {}
void HassPlugin::OnProfileLoad(nlohmann::json /*profile_data*/) {}
nlohmann::json HassPlugin::OnProfileSave() { return {}; }
unsigned char* HassPlugin::OnSDKCommand(unsigned int, unsigned char*, unsigned int*) { return nullptr; }
void HassPlugin::ProfileManagerUpdated(unsigned int) {}
void HassPlugin::ResourceManagerUpdated(unsigned int) {}
void HassPlugin::SettingsManagerUpdated(unsigned int) {}

void HassPlugin::loadSettings()
{
    const nlohmann::json json = api_->GetSettings(kSettingsKey);
    const QByteArray     raw  = QByteArray::fromStdString(json.is_object() ? json.dump() : std::string("{}"));
    settings_ = Settings::fromJson(QJsonDocument::fromJson(raw).object());
    queue_->setMinInterval(settings_.minIntervalMs);
}

void HassPlugin::saveSettings()
{
    const QByteArray raw = QJsonDocument(settings_.toJson()).toJson(QJsonDocument::Compact);
    api_->SetSettings(kSettingsKey, nlohmann::json::parse(raw.toStdString()));
    api_->SaveSettings();
}

void HassPlugin::applySettings(const Settings& settings)
{
    const bool connectionChanged = settings.serverUrl != settings_.serverUrl
                                || settings.accessToken != settings_.accessToken;
    settings_ = settings;
    saveSettings();
    queue_->setMinInterval(settings_.minIntervalMs);
    for(auto& device : devices_)
    {
        device->setOptions(mappingOptions());
    }

    if(connectionChanged || client() == nullptr || client()->status() != HassClient::Status::Connected)
    {
        reconnect();
    }
    else
    {
        syncDevices();
    }
}

void HassPlugin::reconnect()
{
    HassClient* c = client();
    if(c == nullptr)
    {
        return;
    }
    if(!settings_.isComplete())
    {
        c->stop();
        log(kLogInfo, QStringLiteral("Not configured: set the server URL and access token in the Home Assistant tab"));
        return;
    }
    c->start(settings_.webSocketUrl(), settings_.accessToken);
}

QList<LightInfo> HassPlugin::knownLights() const
{
    QList<LightInfo> list = lights_.values();
    std::sort(list.begin(), list.end(), [](const LightInfo& a, const LightInfo& b) {
        return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
    });
    return list;
}

bool HassPlugin::wanted(const LightInfo& light) const
{
    return !light.isOpenRgbLoop() && !settings_.excludedEntities.contains(light.entityId)
        && !(settings_.skipGroups && light.isGroup);
}

MappingOptions HassPlugin::mappingOptions() const
{
    return MappingOptions{settings_.blackTurnsOff};
}

void HassPlugin::onLightsLoaded(const QList<LightInfo>& lights)
{
    lights_.clear();
    for(const LightInfo& light : lights)
    {
        lights_.insert(light.entityId, light);
        const auto device = devices_.find(light.entityId);
        if(device != devices_.end())
        {
            device.value()->applyState(light, settings_.syncFromHass);   // after a reconnect
        }
    }
    log(kLogInfo, QStringLiteral("%1 lights found in Home Assistant").arg(lights.size()));
    syncDevices();
}

void HassPlugin::onLightChanged(const LightInfo& light)
{
    const bool isNew = !lights_.contains(light.entityId);
    lights_.insert(light.entityId, light);

    const auto device = devices_.find(light.entityId);
    if(device != devices_.end())
    {
        device.value()->applyState(light, settings_.syncFromHass);
    }
    if(isNew)
    {
        syncDevices();
    }
}

void HassPlugin::onLightRemoved(const QString& entityId)
{
    lights_.remove(entityId);
    syncDevices();
}

// Registers wanted lights that have no device yet and retires devices that are no longer wanted.
void HassPlugin::syncDevices()
{
    for(auto it = devices_.begin(); it != devices_.end();)
    {
        const auto light = lights_.constFind(it.key());
        if(light == lights_.constEnd() || !wanted(light.value()))
        {
            queue_->remove(it.key());
            LightDevice::retireAsync(it.value());
            it = devices_.erase(it);
        }
        else
        {
            ++it;
        }
    }

    for(const LightInfo& light : lights_)
    {
        if(wanted(light) && !devices_.contains(light.entityId))
        {
            auto device = std::make_shared<LightDevice>(api_, queue_, light, mappingOptions());
            device->registerAsync();
            devices_.insert(light.entityId, device);
        }
    }
    emit lightsUpdated();
}

void HassPlugin::flushQueue()
{
    if(!client_ || client_->status() != HassClient::Status::Connected)
    {
        return;
    }
    for(const QueuedCommand& queued : queue_->takeDue(clock_.elapsed()))
    {
        client_->callService(queued.entityId, queued.command);
    }
}

void HassPlugin::log(unsigned int level, const QString& message) const
{
    if(api_ != nullptr)
    {
        api_->LogEntry(__FILE__, __LINE__, level, "[Home Assistant] %s", message.toUtf8().constData());
    }
}

}
