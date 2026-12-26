// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <optional>

namespace Darkly
{
inline constexpr int defaultPanelOpacity = 90;

std::optional<int> plasmaPanelOpacity();
bool applyPlasmaPanelOpacity(int opacity);
void refreshPlasmaPanelStyle();
}
