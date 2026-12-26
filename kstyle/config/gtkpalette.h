// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

namespace Darkly
{
struct GtkSurfaceOpacity {
    int window = 100;
    int header = 100;
    int popup = 100;

    bool operator==(const GtkSurfaceOpacity &) const = default;
};

bool gtkPaletteEnabled();
bool applyGtkPalette(bool enabled, const GtkSurfaceOpacity &opacity);
void refreshGtkPalette();
}
