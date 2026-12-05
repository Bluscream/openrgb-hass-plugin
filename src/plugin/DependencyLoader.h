// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QString>

namespace hass
{

// OpenRGB ships Qt Core/Gui/Widgets/Network but not Qt WebSockets, and Windows does not
// look in a plugin's own folder for the plugin's dependencies. The plugin therefore links
// Qt6WebSockets.dll with /DELAYLOAD and loads it from its own folder here, before the
// first QWebSocket is created. Returns an error message, empty on success. No-op elsewhere.
[[nodiscard]] QString loadBundledDependencies();

}
