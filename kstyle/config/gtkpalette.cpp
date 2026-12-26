// SPDX-License-Identifier: GPL-2.0-or-later
#include "gtkpalette.h"

#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>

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

bool prepareStylesheet(int version, bool enabled, Stylesheet &style)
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
        style.updated += beginMarker + common.readAll().trimmed();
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

bool setGtkPaletteEnabled(bool enabled)
{
    std::array<Stylesheet, 2> styles;
    if (!prepareStylesheet(3, enabled, styles[0]) || !prepareStylesheet(4, enabled, styles[1]))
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
}
