// SPDX-License-Identifier: GPL-2.0-or-later
#include "gtkpalette.h"

#include <KConfig>
#include <KConfigGroup>
#include <QFile>
#include <QFileInfo>
#include <QLockFile>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>
#include <array>

namespace Darkly
{
namespace
{
const QByteArray beginMarker = "\n/* DMT palette: begin */\n";
const QByteArray endMarker = "\n/* DMT palette: end */";

QString gtkConfigDir(int version)
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/gtk-%1.0/").arg(version);
}

struct Stylesheet {
    QString path;
    QByteArray original;
    QByteArray updated;
};

bool writeStylesheet(const QString &path, const QByteArray &contents)
{
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size() && file.commit();
}

QByteArray surfaceColors(const GtkSurfaceOpacity &opacity)
{
    const auto alpha = [](int percent) { return QByteArray::number(std::clamp(percent, 0, 100) / 100.0); };
    const auto window = alpha(opacity.window);
    const auto header = alpha(opacity.header);
    const auto popup = alpha(opacity.popup);
    return "@define-color dmt_window_bg alpha(@theme_bg_color_breeze, " + window + ");\n"
        + "@define-color dmt_view_bg alpha(@theme_base_color_breeze, " + window + ");\n"
        + "@define-color dmt_header_bg alpha(@theme_header_background_breeze, " + header + ");\n"
        + "@define-color dmt_header_backdrop alpha(@theme_header_background_backdrop_breeze, " + header + ");\n"
        + "@define-color dmt_popup_bg alpha(@tooltip_background_breeze, " + popup + ");\n";
}

bool prepareStylesheet(int version, bool enabled, const GtkSurfaceOpacity &opacity, Stylesheet &style)
{
    const QString directory = gtkConfigDir(version);
    style.path = directory + QStringLiteral("gtk.css");
    QFile file(style.path);
    if (!file.open(QIODevice::ReadOnly))
        return !enabled && !file.exists();

    style.original = file.readAll();
    if (file.error() != QFileDevice::NoError)
        return false;

    style.updated = style.original;
    const auto start = style.updated.indexOf(beginMarker);
    if (start >= 0) {
        const auto end = style.updated.indexOf(endMarker, start + beginMarker.size());
        if (end < 0)
            return false;
        style.updated.remove(start, end + endMarker.size() - start);
    }

    if (enabled) {
        // KDE owns colors.css and updates its named colors whenever the Plasma palette changes.
        if (!QFileInfo(directory + QStringLiteral("colors.css")).isReadable() || !style.updated.contains("colors.css"))
            return false;

        QFile common(QStringLiteral(":/dmt/gtk/common.css"));
        if (!common.open(QIODevice::ReadOnly))
            return false;
        style.updated += beginMarker + surfaceColors(opacity) + common.readAll().trimmed();
        if (version == 4) {
            QFile gtk4(QStringLiteral(":/dmt/gtk/gtk4.css"));
            if (!gtk4.open(QIODevice::ReadOnly))
                return false;
            style.updated += '\n' + gtk4.readAll().trimmed();
        }
        style.updated += endMarker;
    }
    return true;
}
}

bool gtkPaletteEnabled()
{
    for (const int version : {3, 4}) {
        QFile file(gtkConfigDir(version) + QStringLiteral("gtk.css"));
        if (file.open(QIODevice::ReadOnly) && file.readAll().contains(beginMarker))
            return true;
    }
    return false;
}

static bool updateGtkPalette(bool enabled, const GtkSurfaceOpacity &opacity, bool refreshOnly)
{
    QLockFile lock(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/dmt-gtk-palette.lock"));
    if (!lock.tryLock(500))
        return false;
    if (refreshOnly && !gtkPaletteEnabled())
        return true;
    std::array<Stylesheet, 2> styles;
    if (!prepareStylesheet(3, enabled, opacity, styles[0]) || !prepareStylesheet(4, enabled, opacity, styles[1]))
        return false;

    for (auto it = styles.begin(); it != styles.end(); ++it) {
        if (it->updated == it->original)
            continue;
        if (!writeStylesheet(it->path, it->updated)) {
            for (auto previous = styles.begin(); previous != it; ++previous) {
                if (previous->updated != previous->original)
                    writeStylesheet(previous->path, previous->original);
            }
            return false;
        }
    }
    return true;
}
bool applyGtkPalette(bool enabled, const GtkSurfaceOpacity &opacity)
{
    return updateGtkPalette(enabled, opacity, false);
}

void refreshGtkPalette()
{
    const KConfig config(QStringLiteral("dmtrc"), KConfig::NoGlobals);
    const auto style = config.group("Style");
    updateGtkPalette(true,
                     {style.readEntry("GtkWindowOpacity", 100), style.readEntry("GtkHeaderOpacity", 100), style.readEntry("GtkPopupOpacity", 100)},
                     true);
}
}
