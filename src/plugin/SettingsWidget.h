// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QWidget>

class QCheckBox;
class QLabel;
class QLineEdit;
class QSpinBox;
class QTableWidget;

namespace hass
{

class HassPlugin;

// The "Home Assistant" tab: connection settings, behaviour options and the light list
// where individual lights can be left out of OpenRGB.
class SettingsWidget : public QWidget
{
    Q_OBJECT

public:
    explicit SettingsWidget(HassPlugin* plugin, QWidget* parent = nullptr);

private:
    void buildUi();
    void loadFromSettings();
    void applyToPlugin();
    void refreshLights();
    void onLightToggled(int row, int column);

    HassPlugin*   plugin_;
    QLineEdit*    url_          = nullptr;
    QLineEdit*    token_        = nullptr;
    QSpinBox*     interval_     = nullptr;
    QCheckBox*    skipGroups_   = nullptr;
    QCheckBox*    sync_         = nullptr;
    QCheckBox*    blackOff_     = nullptr;
    QLabel*       status_       = nullptr;
    QTableWidget* lights_       = nullptr;
    bool          refreshing_   = false;
};

}
