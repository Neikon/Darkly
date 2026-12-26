#include "../../kstyle/config/gtkpalette.h"
#include "../../kstyle/config/plasmapanelopacity.h"

#include <KConfig>
#include <KConfigGroup>

#include <QColor>
#include <QCoreApplication>
#include <QDateTime>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusReply>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QJSEngine>
#include <QLockFile>
#include <QLoggingCategory>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>

namespace
{
const QString globalsFile = QStringLiteral("kdeglobals");
const QString materialSuffix = QStringLiteral("Material");
const QString pastelSuffix = QStringLiteral("Pastel");
const QString schemeDir = QStringLiteral("color-schemes/");
constexpr quint32 fallbackSeed = 0xff6750a4;

QString activeScheme()
{
    const KConfig globals(globalsFile, KConfig::NoGlobals);
    return globals.group("General").readEntry("ColorScheme", QString{});
}

QString baseScheme(const QString &scheme)
{
    for (const auto &base : {QStringLiteral("DMTDark"), QStringLiteral("DMTLight")}) {
        if (scheme == base || scheme == base + pastelSuffix || scheme == base + materialSuffix)
            return base;
    }
    return {};
}

bool materialActive()
{
    const QString scheme = activeScheme();
    return !baseScheme(scheme).isEmpty() && scheme.endsWith(materialSuffix);
}

QVariantMap wallpaper()
{
    auto message = QDBusMessage::createMethodCall(QStringLiteral("org.kde.plasmashell"),
                                                  QStringLiteral("/PlasmaShell"),
                                                  QStringLiteral("org.kde.PlasmaShell"),
                                                  QStringLiteral("wallpaper"));
    message << uint(0);
    const QDBusReply<QVariantMap> reply = QDBusConnection::sessionBus().call(message, QDBus::Block, 1500);
    return reply.value();
}

QString wallpaperImage(const QVariantMap &source, bool dark)
{
    const QString image = source.value(QStringLiteral("Image")).toString();
    const QUrl url(image);
    const QString path = url.isLocalFile() ? url.toLocalFile() : image;
    const QFileInfo file(path);
    if (file.isFile())
        return file.absoluteFilePath();
    if (path.isEmpty() || !file.isDir())
        return {};

    const QDir package(path);
    for (const auto &folder : {dark ? QStringLiteral("contents/images_dark") : QString{}, QStringLiteral("contents/images")}) {
        if (folder.isEmpty())
            continue;
        QString best;
        qint64 largest = 0;
        QDir images(package.filePath(folder));
        for (const auto &candidate : images.entryInfoList(QDir::Files | QDir::Readable)) {
            QImageReader reader(candidate.absoluteFilePath());
            const QSize size = reader.size();
            const qint64 area = qint64(size.width()) * size.height();
            if (size.isValid() && area > largest) {
                best = candidate.absoluteFilePath();
                largest = area;
            }
        }
        if (!best.isEmpty())
            return best;
    }
    return {};
}

QColor solidColor(const QVariant &value)
{
    if (value.metaType() == QMetaType::fromType<QDBusArgument>()) {
        const auto argument = value.value<QDBusArgument>();
        if (argument.currentSignature() == QLatin1String("(u)")) {
            quint32 rgb = 0;
            argument.beginStructure();
            argument >> rgb;
            argument.endStructure();
            return QColor::fromRgb(rgb);
        }
    }
    return value.value<QColor>();
}

class Palette
{
public:
    bool load()
    {
        QFile library(QStringLiteral(":/dmt/material-color-utilities.js"));
        if (!library.open(QIODevice::ReadOnly)) {
            qWarning("Cannot open Material Color Utilities: %s", qPrintable(library.errorString()));
            return false;
        }
        const auto result = engine.evaluate(QString::fromUtf8(library.readAll()), library.fileName());
        if (result.isError())
            qWarning("%s", qPrintable(result.toString()));
        return !result.isError();
    }

    quint32 seed(const QVariantMap &source, bool dark)
    {
        const QFileInfo file(wallpaperImage(source, dark));
        const bool imagePlugin = source.value(QStringLiteral("wallpaperPlugin")) == QLatin1String("org.kde.image");
        const auto color = imagePlugin ? QColor{} : solidColor(source.value(QStringLiteral("Color")));
        const QString signature = file.filePath() + QLatin1Char('|') + QString::number(file.lastModified().toMSecsSinceEpoch())
            + QLatin1Char('|') + color.name(QColor::HexArgb);
        if (signature == lastSource)
            return lastSeed;
        lastSource = signature;
        lastSeed = color.isValid() ? color.rgb() : fallbackSeed;
        if (!file.isFile())
            return lastSeed;

        QImageReader reader(file.filePath());
        const QSize size = reader.size();
        if (size.isValid())
            reader.setScaledSize(size.scaled(QSize(128, 128), Qt::KeepAspectRatio).expandedTo(QSize(1, 1)));
        auto image = reader.read();
        if (image.isNull())
            return lastSeed;
        if (image.width() > 128 || image.height() > 128)
            image = image.scaled(128, 128, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        image = image.convertToFormat(QImage::Format_ARGB32);

        QVariantList pixels;
        pixels.reserve(image.width() * image.height());
        for (int y = 0; y < image.height(); ++y) {
            const auto *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
            for (int x = 0; x < image.width(); ++x) {
                if (qAlpha(line[x]) == 255)
                    pixels.append(line[x]);
            }
        }
        if (!pixels.isEmpty()) {
            const auto result = engine.globalObject().property(QStringLiteral("DmtMaterial")).property(QStringLiteral("pickSeed"))
                                    .call({engine.toScriptValue(pixels)});
            if (result.isNumber())
                lastSeed = result.toUInt();
            else
                qWarning("%s", qPrintable(result.toString()));
        }
        return lastSeed;
    }

    QJSValue roles(quint32 seed, bool dark)
    {
        return engine.globalObject().property(QStringLiteral("DmtMaterial")).property(QStringLiteral("scheme"))
            .call({QJSValue(seed), QJSValue(dark)});
    }

private:
    QJSEngine engine;
    QString lastSource;
    quint32 lastSeed = fallbackSeed;
};

bool writeScheme(const QString &base, quint32 seed, const QJSValue &roles)
{
    if (!roles.isObject() || roles.isError()) {
        qWarning("%s", qPrintable(roles.toString()));
        return false;
    }
    const QString root = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (!QDir(root).mkpath(schemeDir)) {
        qWarning("Cannot create the color scheme directory in %s", qPrintable(root));
        return false;
    }
    const QString name = base + materialSuffix;
    const QString path = root + QLatin1Char('/') + schemeDir + name + QStringLiteral(".colors");
    const QString templatePath = QStandardPaths::locate(QStandardPaths::GenericDataLocation, schemeDir + base + QStringLiteral(".colors"));
    if (templatePath.isEmpty()) {
        qWarning("Cannot find the base scheme %s", qPrintable(base));
        return false;
    }

    const KConfig original(templatePath, KConfig::SimpleConfig);
    KConfig scheme(path, KConfig::SimpleConfig);
    original.copyTo(path, &scheme);
    auto general = scheme.group("General");
    general.writeEntry("ColorScheme", name);
    general.writeEntry("DMTMaterialSeed", QColor::fromRgb(seed).name());
    general.writeEntry("Name", base.endsWith(QLatin1String("Dark")) ? QStringLiteral("DMT Dark Material 3") : QStringLiteral("DMT Light Material 3"));

    const auto color = [&roles](const char *role) {
        const QRgb rgb = roles.property(QLatin1String(role)).toUInt();
        return QList<int>{qRed(rgb), qGreen(rgb), qBlue(rgb)};
    };
    const auto surface = [&](KConfigGroup group, const char *background, const char *alternate) {
        group.writeEntry("BackgroundNormal", color(background));
        group.writeEntry("BackgroundAlternate", color(alternate));
        group.writeEntry("ForegroundNormal", color("onSurface"));
        group.writeEntry("ForegroundInactive", color("onSurfaceVariant"));
        group.writeEntry("ForegroundActive", color("primary"));
        group.writeEntry("ForegroundLink", color("primary"));
        group.writeEntry("ForegroundVisited", color("tertiary"));
        group.writeEntry("ForegroundNegative", color("error"));
        group.writeEntry("DecorationFocus", color("primary"));
        group.writeEntry("DecorationHover", color("secondary"));
    };
    surface(scheme.group("Colors:Window"), "surface", "surfaceContainer");
    surface(scheme.group("Colors:View"), "surfaceContainerLowest", "surfaceContainerLow");
    surface(scheme.group("Colors:Button"), "surfaceContainerHigh", "secondaryContainer");
    surface(scheme.group("Colors:Header"), "surfaceContainerHigh", "surfaceContainer");
    surface(scheme.group("Colors:Header").group("Inactive"), "surfaceContainer", "surfaceContainerLow");
    surface(scheme.group("Colors:Tooltip"), "surfaceContainerHighest", "surfaceContainerHigh");
    surface(scheme.group("Colors:Complementary"), "surfaceContainer", "surfaceContainerHigh");

    auto selection = scheme.group("Colors:Selection");
    selection.writeEntry("BackgroundNormal", color("primary"));
    selection.writeEntry("BackgroundAlternate", color("primary"));
    for (const auto &key : {"ForegroundNormal", "ForegroundInactive", "ForegroundActive", "ForegroundLink",
                            "ForegroundVisited", "ForegroundNegative", "ForegroundNeutral", "ForegroundPositive"})
        selection.writeEntry(key, color("onPrimary"));
    selection.writeEntry("DecorationFocus", color("onPrimary"));
    selection.writeEntry("DecorationHover", color("onPrimary"));

    auto wm = scheme.group("WM");
    wm.writeEntry("activeBackground", color("surfaceContainerHigh"));
    wm.writeEntry("inactiveBackground", color("surfaceContainer"));
    wm.writeEntry("activeForeground", color("onSurface"));
    wm.writeEntry("inactiveForeground", color("onSurfaceVariant"));
    if (!scheme.sync()) {
        qWarning("Cannot write the generated color scheme to %s", qPrintable(path));
        return false;
    }
    return true;
}

bool applyScheme(const QStringList &arguments)
{
    QProcess process;
    process.setProcessChannelMode(QProcess::ForwardedChannels);
    process.start(QStringLiteral("plasma-apply-colorscheme"), arguments);
    return process.waitForFinished(5000) && process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
}

void notifyColorScheme()
{
    // Older Plasma GTK modules watch this key even when the scheme ID stays the same.
    using ChangedKeys = QHash<QString, QList<QByteArray>>;
    qDBusRegisterMetaType<QList<QByteArray>>();
    qDBusRegisterMetaType<ChangedKeys>();
    auto message = QDBusMessage::createSignal(QStringLiteral("/kdeglobals"),
                                              QStringLiteral("org.kde.kconfig.notify"),
                                              QStringLiteral("ConfigChanged"));
    message << QVariant::fromValue(ChangedKeys{{QStringLiteral("General"), {QByteArrayLiteral("ColorScheme")}}});
    QDBusConnection::sessionBus().send(message);
}

void restoreAccent(KConfigGroup &general, const KConfigGroup &saved)
{
    for (const auto &key : {"AccentColor", "accentColorFromWallpaper"}) {
        if (saved.hasKey(key))
            general.writeEntry(key, saved.readEntry(key, QString{}), KConfig::Notify);
        else
            general.deleteEntry(key, KConfig::Notify);
    }
}

bool changeMode(const QString &mode, KConfig &state)
{
    const QString current = activeScheme();
    const QString base = baseScheme(current);
    if (base.isEmpty()) {
        qWarning("An active DMT color scheme is required (found %s)", qPrintable(current));
        return false;
    }

    const bool material = mode == QLatin1String("material");
    const bool pastel = mode == QLatin1String("pastel");
    const QString target = material ? base + materialSuffix : pastel ? base + pastelSuffix : base;
    if (target == current)
        return true;

    if (material) {
        Palette palette;
        const bool dark = base.endsWith(QLatin1String("Dark"));
        if (!palette.load())
            return false;
        const quint32 seed = palette.seed(wallpaper(), dark);
        if (!writeScheme(base, seed, palette.roles(seed, dark)))
            return false;
    }

    KConfig globals(globalsFile, KConfig::NoGlobals);
    auto general = globals.group("General");
    auto saved = state.group("AccentBeforeMaterial");
    const bool wasMaterial = current.endsWith(materialSuffix);
    QMap<QByteArray, QString> previous;
    for (const auto &key : {"AccentColor", "accentColorFromWallpaper"}) {
        if (general.hasKey(key))
            previous.insert(key, general.readEntry(key, QString{}));
    }

    if (material) {
        saved.deleteGroup();
        for (auto entry = previous.cbegin(); entry != previous.cend(); ++entry)
            saved.writeEntry(entry.key().constData(), entry.value());
        saved.writeEntry("Recorded", true);
        if (!state.sync()) {
            qWarning("Cannot save the previous Plasma accent settings");
            return false;
        }
        general.writeEntry("AccentColor", QList<int>{0, 0, 0, 0}, KConfig::Notify);
        general.writeEntry("accentColorFromWallpaper", false, KConfig::Notify);
    } else {
        if (wasMaterial && saved.readEntry("Recorded", false))
            restoreAccent(general, saved);
        if (pastel)
            general.writeEntry("accentColorFromWallpaper", true, KConfig::Notify);
    }

    if (!globals.sync() || !applyScheme({target})) {
        globals.reparseConfiguration();
        for (const auto &key : {"AccentColor", "accentColorFromWallpaper"}) {
            if (previous.contains(key))
                general.writeEntry(key, previous.value(key), KConfig::Notify);
            else
                general.deleteEntry(key, KConfig::Notify);
        }
        globals.sync();
        return false;
    }
    if (!material) {
        saved.deleteGroup();
        state.sync();
    }
    return true;
}

bool watchPalette(KConfig &state, QCoreApplication &app)
{
    if (!materialActive())
        return true;
    const QString runtime = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    QLockFile singleton(runtime + QStringLiteral("/dmt-material-watch.lock"));
    if (!singleton.tryLock())
        return true;
    QLockFile updateLock(runtime + QStringLiteral("/dmt-material-update.lock"));
    Palette palette;
    if (!palette.load())
        return false;

    QTimer timer;
    timer.setInterval(3000);
    QString lastScheme;
    quint32 lastSeed = 0;
    const auto update = [&] {
        if (!updateLock.tryLock())
            return;
        const QString current = activeScheme();
        if (!materialActive()) {
            state.reparseConfiguration();
            auto saved = state.group("AccentBeforeMaterial");
            KConfig globals(globalsFile, KConfig::NoGlobals);
            auto general = globals.group("General");
            if (saved.readEntry("Recorded", false) && !general.readEntry("accentColorFromWallpaper", false)
                && general.readEntry("AccentColor", QList<int>{}) == QList<int>{0, 0, 0, 0}) {
                restoreAccent(general, saved);
                if (globals.sync()) {
                    const auto rgb = general.readEntry("AccentColor", QList<int>{});
                    const QColor accent = rgb.size() >= 3 ? QColor(rgb[0], rgb[1], rgb[2], rgb.value(3, 255)) : QColor(Qt::transparent);
                    applyScheme({QStringLiteral("--accent-color"), accent.name(QColor::HexArgb)});
                }
            }
            saved.deleteGroup();
            state.sync();
            updateLock.unlock();
            app.quit();
            return;
        }

        const QString base = baseScheme(current);
        const bool dark = base.endsWith(QLatin1String("Dark"));
        const auto source = wallpaper();
        if (!source.isEmpty()) {
            const quint32 seed = palette.seed(source, dark);
            if ((current != lastScheme || seed != lastSeed) && activeScheme() == current
                && writeScheme(base, seed, palette.roles(seed, dark))
                && applyScheme({QStringLiteral("--accent-color"), QStringLiteral("transparent")})) {
                notifyColorScheme();
                lastScheme = current;
                lastSeed = seed;
            }
        }
        updateLock.unlock();
    };
    QObject::connect(&timer, &QTimer::timeout, &app, update);
    QTimer::singleShot(0, &app, update);
    timer.start();
    return app.exec() == 0;
}
}

#ifdef DMT_PALETTE_SELF_TEST
static bool selfTest()
{
    QTemporaryDir directory;
    if (!directory.isValid())
        return false;
    const QString path = directory.filePath(QStringLiteral("wallpaper.png"));
    const quint32 expected = 0xff4285f4;
    QImage image(64, 32, QImage::Format_RGB32);
    image.fill(expected);
    if (!image.save(path))
        return false;

    const QVariantMap source{{QStringLiteral("Image"), QUrl::fromLocalFile(path).toString()}};
    Palette palette;
    if (!palette.load() || palette.seed(source, false) != expected)
        return false;
    const auto light = palette.roles(expected, false);
    const auto dark = palette.roles(expected, true);
    const quint32 lightSurface = light.property(QStringLiteral("surface")).toUInt();
    const quint32 darkSurface = dark.property(QStringLiteral("surface")).toUInt();
    return qAlpha(lightSurface) == 255 && qRed(lightSurface) > 200 && qAlpha(darkSurface) == 255 && qRed(darkSurface) < 70
        && light.property(QStringLiteral("primary")).toUInt() != dark.property(QStringLiteral("primary")).toUInt();
}
#endif

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QLoggingCategory::setFilterRules(QStringLiteral("qt.qml.usedbeforedeclared.warning=false"));
    const QStringList args = app.arguments().mid(1);
#ifdef DMT_PALETTE_SELF_TEST
    if (args == QStringList{QStringLiteral("--self-test")})
        return selfTest() ? 0 : 1;
#endif
    KConfig state(QStringLiteral("dmt-material-colorsrc"), KConfig::SimpleConfig);
    if (args == QStringList{QStringLiteral("--watch")}) {
        Darkly::refreshPlasmaPanelStyle();
        Darkly::refreshGtkPalette();
        return watchPalette(state, app) ? 0 : 1;
    }
    if (args.size() == 2 && args.first() == QLatin1String("--select")
        && (args.last() == QLatin1String("fixed") || args.last() == QLatin1String("pastel") || args.last() == QLatin1String("material"))) {
        const QString runtime = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
        QLockFile lock(runtime + QStringLiteral("/dmt-material-update.lock"));
        if (!lock.tryLock(3000)) {
            qWarning("Cannot lock the DMT palette update: %d", int(lock.error()));
            return 1;
        }
        state.reparseConfiguration();
        if (!changeMode(args.last(), state))
            return 1;
        if (args.last() == QLatin1String("material")) {
            QProcess watcher;
            watcher.setProgram(app.applicationFilePath());
            watcher.setArguments({QStringLiteral("--watch")});
            watcher.setStandardOutputFile(QProcess::nullDevice());
            watcher.setStandardErrorFile(QProcess::nullDevice());
            if (!watcher.startDetached())
                return 1;
        }
        return 0;
    }
    qWarning("Usage: dmt-material-colors --select fixed|pastel|material or --watch");
    return 2;
}
