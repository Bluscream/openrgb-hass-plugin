// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "CommandQueue.h"
#include "HassClient.h"
#include "LightDevice.h"
#include "Settings.h"

#include "OpenRGBPluginInterface.h"

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <memory>

namespace hass
{

class SettingsWidget;

class HassPlugin : public QObject, public OpenRGBPluginInterface
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID OpenRGBPluginInterface_IID FILE "plugin.json")
    Q_INTERFACES(OpenRGBPluginInterface)

public:
    HassPlugin();
    ~HassPlugin() override;

    HassPlugin(const HassPlugin&)            = delete;
    HassPlugin& operator=(const HassPlugin&) = delete;
    HassPlugin(HassPlugin&&)                 = delete;
    HassPlugin& operator=(HassPlugin&&)      = delete;

    OpenRGBPluginInfo GetPluginInfo() override;
    unsigned int      GetPluginAPIVersion() override;

    void           Load(OpenRGBPluginAPIInterface* plugin_api_ptr) override;
    QWidget*       GetWidget() override;
    QMenu*         GetTrayMenu() override;
    void           Unload() override;
    void           OnProfileAboutToLoad() override;
    void           OnProfileLoad(nlohmann::json profile_data) override;
    nlohmann::json OnProfileSave() override;
    unsigned char* OnSDKCommand(unsigned int pkt_id, unsigned char* pkt_data, unsigned int* pkt_size) override;
    void           ProfileManagerUpdated(unsigned int update_reason) override;
    void           ResourceManagerUpdated(unsigned int update_reason) override;
    void           SettingsManagerUpdated(unsigned int update_reason) override;

    // Used by the settings tab.
    [[nodiscard]] const Settings& settings() const { return settings_; }
    void applySettings(const Settings& settings);
    [[nodiscard]] QList<LightInfo> knownLights() const;
    // nullptr when the bundled Qt WebSockets library could not be loaded (see loadError()).
    [[nodiscard]] HassClient* client();
    [[nodiscard]] const QString& loadError() const { return loadError_; }

signals:
    void lightsUpdated();

private:
    void loadSettings();
    void saveSettings();
    void reconnect();
    void onLightsLoaded(const QList<LightInfo>& lights);
    void onLightChanged(const LightInfo& light);
    void onLightRemoved(const QString& entityId);
    void flushQueue();
    void syncDevices();
    [[nodiscard]] bool wanted(const LightInfo& light) const;
    [[nodiscard]] MappingOptions mappingOptions() const;
    void log(unsigned int level, const QString& message) const;

    OpenRGBPluginAPIInterface*                    api_ = nullptr;
    Settings                                      settings_;
    std::unique_ptr<HassClient>                   client_;    // created in client(), after the DLL preload
    std::shared_ptr<CommandQueue>                 queue_;
    QTimer                                        flushTimer_;
    QElapsedTimer                                 clock_;
    QHash<QString, LightInfo>                     lights_;    // every HA light, wanted or not
    QHash<QString, std::shared_ptr<LightDevice>>  devices_;   // registered in OpenRGB
    QPointer<SettingsWidget>                      widget_;
    QString                                       loadError_;
    bool                                          dependenciesChecked_ = false;
};

}
