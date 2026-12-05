// SPDX-License-Identifier: GPL-2.0-or-later
#include "SettingsWidget.h"

#include "HassPlugin.h"

#include <QCheckBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>
#include <algorithm>

namespace hass
{

namespace
{
enum Column
{
    ColEnabled,
    ColName,
    ColEntity,
    ColCapability,
    ColState,
    ColCount,
};
}

SettingsWidget::SettingsWidget(HassPlugin* plugin, QWidget* parent)
    : QWidget(parent)
    , plugin_(plugin)
{
    buildUi();
    loadFromSettings();
    refreshLights();

    connect(plugin_, &HassPlugin::lightsUpdated, this, &SettingsWidget::refreshLights);
    if(HassClient* client = plugin_->client())
    {
        connect(client, &HassClient::statusChanged, this,
                [this](HassClient::Status, const QString& text) { status_->setText(text); });
        status_->setText(client->statusText());
    }
    else
    {
        status_->setText(tr("Plugin inactive: %1").arg(plugin_->loadError()));
    }
}

void SettingsWidget::buildUi()
{
    url_ = new QLineEdit(this);
    url_->setPlaceholderText(QStringLiteral("http://homeassistant.local:8123"));

    token_ = new QLineEdit(this);
    token_->setEchoMode(QLineEdit::Password);
    token_->setPlaceholderText(tr("Profile > Security > Long-lived access tokens"));

    interval_ = new QSpinBox(this);
    interval_->setRange(Settings::kMinIntervalFloorMs, Settings::kMinIntervalCeilingMs);
    interval_->setSingleStep(50);
    interval_->setSuffix(QStringLiteral(" ms"));
    interval_->setToolTip(tr("Minimum time between two commands to the same light. Zigbee and cloud lights "
                             "need about 500-1000 ms; Wi-Fi/ESPHome lights cope with 100 ms."));

    sync_       = new QCheckBox(tr("Show changes made in Home Assistant in OpenRGB"), this);
    blackOff_   = new QCheckBox(tr("Black turns the light off (otherwise: dimmest setting)"), this);

    auto* save = new QPushButton(tr("Save && connect"), this);
    connect(save, &QPushButton::clicked, this, &SettingsWidget::applyToPlugin);

    status_ = new QLabel(this);
    status_->setWordWrap(true);

    auto* form = new QFormLayout;
    form->addRow(tr("Server URL"), url_);
    form->addRow(tr("Access token"), token_);
    form->addRow(tr("Command interval"), interval_);
    form->addRow(QString(), sync_);
    form->addRow(QString(), blackOff_);

    auto* buttons = new QHBoxLayout;
    buttons->addWidget(save);
    buttons->addWidget(status_, 1);

    auto* connection = new QGroupBox(tr("Connection"), this);
    auto* connectionLayout = new QVBoxLayout(connection);
    connectionLayout->addLayout(form);
    connectionLayout->addLayout(buttons);

    lights_ = new QTableWidget(0, ColCount, this);
    lights_->setHorizontalHeaderLabels({tr("Show"), tr("Name"), tr("Entity"), tr("Supports"), tr("State")});
    lights_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    lights_->horizontalHeader()->setSectionResizeMode(ColName, QHeaderView::Stretch);
    lights_->verticalHeader()->hide();
    lights_->setSelectionMode(QAbstractItemView::NoSelection);
    lights_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    connect(lights_, &QTableWidget::cellChanged, this, &SettingsWidget::onLightToggled);

    auto* lightsHint = new QLabel(tr("Untick a light to hide it from OpenRGB, e.g. lights OpenRGB already controls "
                                     "directly. Groups and lights that come from OpenRGB start hidden."), this);
    lightsHint->setWordWrap(true);

    auto* lightsBox = new QGroupBox(tr("Lights"), this);
    auto* lightsLayout = new QVBoxLayout(lightsBox);
    lightsLayout->addWidget(lightsHint);
    lightsLayout->addWidget(lights_);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(connection);
    layout->addWidget(lightsBox, 1);
}

void SettingsWidget::loadFromSettings()
{
    const Settings& s = plugin_->settings();
    url_->setText(s.serverUrl);
    token_->setText(s.accessToken);
    interval_->setValue(s.minIntervalMs);
    sync_->setChecked(s.syncFromHass);
    blackOff_->setChecked(s.blackTurnsOff);
}

void SettingsWidget::applyToPlugin()
{
    Settings s      = plugin_->settings();
    s.serverUrl     = url_->text().trimmed();
    s.accessToken   = token_->text().trimmed();
    s.minIntervalMs = interval_->value();
    s.syncFromHass  = sync_->isChecked();
    s.blackTurnsOff = blackOff_->isChecked();
    plugin_->applySettings(s);
}

void SettingsWidget::refreshLights()
{
    refreshing_ = true;
    const QList<LightInfo> lights   = plugin_->knownLights();
    const Settings&        settings = plugin_->settings();

    lights_->setRowCount(static_cast<int>(lights.size()));
    for(int row = 0; row < lights.size(); row++)
    {
        const LightInfo& light   = lights.at(row);
        auto* enabled = new QTableWidgetItem;
        enabled->setFlags(Qt::ItemIsUserCheckable | Qt::ItemIsEnabled);
        enabled->setCheckState(settings.isShown(light) ? Qt::Checked : Qt::Unchecked);
        enabled->setData(Qt::UserRole, light.entityId);
        if(light.isOpenRgbLoop())
        {
            enabled->setToolTip(tr("Created by Home Assistant's OpenRGB integration from an OpenRGB device. "
                                   "Showing it here sends its colours back to OpenRGB in a loop."));
        }

        const QString state = !light.available ? tr("unavailable") : light.isOn ? tr("on") : tr("off");

        lights_->setItem(row, ColEnabled, enabled);
        QString name = light.name;
        if(light.isOpenRgbLoop())
        {
            name += tr(" (from OpenRGB)");
        }
        else if(light.isGroup)
        {
            name += tr(" (group)");
        }
        lights_->setItem(row, ColName, new QTableWidgetItem(name));
        lights_->setItem(row, ColEntity, new QTableWidgetItem(light.entityId));
        lights_->setItem(row, ColCapability, new QTableWidgetItem(light.capabilityName()));
        lights_->setItem(row, ColState, new QTableWidgetItem(state));
    }
    refreshing_ = false;
}

void SettingsWidget::onLightToggled(int row, int column)
{
    if(refreshing_ || column != ColEnabled)
    {
        return;
    }
    const QTableWidgetItem* item = lights_->item(row, ColEnabled);
    const QString entityId       = item->data(Qt::UserRole).toString();

    const QList<LightInfo> lights = plugin_->knownLights();
    const auto light = std::find_if(lights.begin(), lights.end(),
                                    [&](const LightInfo& l) { return l.entityId == entityId; });
    if(light == lights.end())
    {
        return;
    }
    Settings s = plugin_->settings();
    s.setShown(*light, item->checkState() == Qt::Checked);
    // Deferred: applySettings() rebuilds this table, which must not happen inside cellChanged.
    QMetaObject::invokeMethod(plugin_, [plugin = plugin_, s] { plugin->applySettings(s); }, Qt::QueuedConnection);
}

}
