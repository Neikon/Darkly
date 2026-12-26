// SPDX-License-Identifier: GPL-2.0-or-later
#include "plasmapanelopacity.h"

#include <KConfig>
#include <KConfigGroup>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTemporaryDir>

namespace Darkly
{
namespace
{
const QString themeRoot = QStringLiteral("plasma/desktoptheme/");
const QString baseTheme = QStringLiteral("dmt");
const QString legacyThemePrefix = QStringLiteral("dmt-panel-");
const QString previousThemePrefix = QStringLiteral("dmt-panel-v2-");
const QString themePrefix = QStringLiteral("dmt-panel-v3-");
const QString asset = QStringLiteral("widgets/panel-background.svg");
const QString metadataFile = QStringLiteral("metadata.json");
const QString opacityKey = QStringLiteral("X-DMT-Panel-Opacity");

QDir userThemes()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QLatin1Char('/') + themeRoot);
}

QString basePanelPath()
{
    return QStandardPaths::locate(QStandardPaths::GenericDataLocation, themeRoot + baseTheme + QLatin1Char('/') + asset);
}

QJsonObject metadata(const QDir &theme)
{
    QFile file(theme.filePath(metadataFile));
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject{};
}

std::optional<int> managedOpacity(const QString &name)
{
    const auto &prefix = name.startsWith(themePrefix) ? themePrefix
        : name.startsWith(previousThemePrefix)        ? previousThemePrefix
                                                      : legacyThemePrefix;
    if (!name.startsWith(prefix))
        return std::nullopt;
    bool valid = false;
    const auto opacity = name.mid(prefix.size()).toInt(&valid);
    if (!valid || opacity < 0 || opacity > 100 || name != prefix + QString::number(opacity))
        return std::nullopt;
    const QDir folder(userThemes().filePath(name));
    if (QFileInfo(folder.absolutePath()).isSymLink() || metadata(folder).value(opacityKey).toInt(-1) != opacity)
        return std::nullopt;
    return opacity;
}

bool linkAssets(const QDir &source, const QDir &target, const QStringList &excluded)
{
    for (const auto &entry : source.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot)) {
        if (!excluded.contains(entry.fileName()) && !QFile::link(entry.absoluteFilePath(), target.filePath(entry.fileName())))
            return false;
    }
    return true;
}

bool writeFile(const QString &path, const QByteArray &contents)
{
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size() && file.commit();
}

bool prepareTheme(const QString &name, const QString &sourcePath, int opacity)
{
    QDir root = userThemes();
    if (!QDir().mkpath(root.absolutePath()))
        return false;
    if (QFileInfo::exists(root.filePath(name)))
        return managedOpacity(name) == opacity && QFileInfo(root.filePath(name + QLatin1Char('/') + asset)).isFile();

    QTemporaryDir staging(root.filePath(QStringLiteral(".dmt-panel-XXXXXX")));
    if (!staging.isValid())
        return false;
    QDir target(staging.path());
    const QDir sourceWidgets = QFileInfo(sourcePath).dir();
    QDir source = sourceWidgets;
    if (!source.cdUp() || !target.mkdir(QStringLiteral("widgets")))
        return false;

    QFile panel(sourcePath);
    if (!panel.open(QIODevice::ReadOnly))
        return false;
    auto svg = panel.readAll();
    const QByteArray originalFill = "opacity:0.9;fill:currentColor";
    if (!svg.contains(originalFill))
        return false;
    svg.replace(originalFill, "opacity:" + QByteArray::number(opacity / 100.0) + ";fill:currentColor");

    auto information = metadata(source);
    auto plugin = information.value(QStringLiteral("KPlugin")).toObject();
    if (plugin.isEmpty())
        return false;
    plugin.insert(QStringLiteral("Id"), name);
    plugin.insert(QStringLiteral("Name"), QStringLiteral("DMT (%1% panel)").arg(opacity));
    information.insert(QStringLiteral("KPlugin"), plugin);
    information.insert(opacityKey, opacity);

    if (!linkAssets(source, target, {metadataFile, QStringLiteral("widgets")})
        || !linkAssets(sourceWidgets, QDir(target.filePath(QStringLiteral("widgets"))), {QStringLiteral("panel-background.svg")})
        || !writeFile(target.filePath(asset), svg)
        || !writeFile(target.filePath(metadataFile), QJsonDocument(information).toJson())
        || !root.rename(staging.path(), root.filePath(name)))
        return false;
    staging.setAutoRemove(false);
    return true;
}
}

std::optional<int> plasmaPanelOpacity()
{
    if (basePanelPath().isEmpty())
        return std::nullopt;
    const KConfig config(QStringLiteral("plasmarc"), KConfig::NoGlobals);
    const auto name = config.group("Theme").readEntry("name", QString{});
    if (name == baseTheme)
        return defaultPanelOpacity;
    return managedOpacity(name);
}

bool applyPlasmaPanelOpacity(int opacity)
{
    if (opacity < 0 || opacity > 100)
        return false;
    QLockFile lock(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/dmt-panel-opacity.lock"));
    if (!lock.tryLock())
        return false;
    const auto source = basePanelPath();
    if (source.isEmpty())
        return false;
    KConfig config(QStringLiteral("plasmarc"), KConfig::NoGlobals);
    auto theme = config.group("Theme");
    const auto current = theme.readEntry("name", QString{});
    const auto previous = managedOpacity(current);
    if (current != baseTheme && !previous)
        return false;

    const QString target = opacity == defaultPanelOpacity ? baseTheme : themePrefix + QString::number(opacity);
    if (current == target)
        return true;
    if (target != baseTheme && !prepareTheme(target, source, opacity))
        return false;

    // Plasma watches this setting and reloads the new style, including its SVG cache.
    theme.writeEntry("name", target, KConfig::Notify);
    if (theme.readEntry("name", QString{}) != target || !config.sync())
        return false;
    // Keep the previous style while Plasma processes the theme change.
    const QDir root = userThemes();
    for (const auto &name : root.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        if (name != current && name != target && managedOpacity(name))
            QDir(root.filePath(name)).removeRecursively();
    }
    return true;
}
void refreshPlasmaPanelStyle()
{
    const KConfig config(QStringLiteral("plasmarc"), KConfig::NoGlobals);
    const auto name = config.group("Theme").readEntry("name", QString{});
    if (name.startsWith(legacyThemePrefix) && !name.startsWith(themePrefix)) {
        const auto opacity = managedOpacity(name);
        if (opacity)
            applyPlasmaPanelOpacity(*opacity);
    }
}

}
