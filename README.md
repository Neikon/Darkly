# DMT · Darkly Material Tokamak

DMT is a Plasma 6 theme built on Darkly. It combines Tokamak's distinct materials with the tonal palettes, rounded controls and visual hierarchy of Material 3 Expressive. The light and dark global themes use the KDE accent, including wallpaper-derived accents. [Tokamak design](https://nicco.love/tokamak/design/) · [Material 3 Expressive](https://m3.material.io/blog/building-with-m3-expressive)

| DMT Dark | DMT Light |
| --- | --- |
| ![DMT Dark on Bazzite Wayland](docs/dmt-dark.webp) | ![DMT Light on Bazzite Wayland](docs/dmt-light.webp) |

## Install from a package

Download the RPM for Fedora 45 (x86_64) or the DEB for Debian 13 (amd64) from the [DMT development releases](https://github.com/Neikon/Darkly/releases). Each push to the DMT branch publishes both packages for the head commit after both builds and their tests pass. Each release includes SHA256 checksums.

- Fedora desktop. Run `sudo dnf install ./dmt-*.rpm`.
- Debian desktop. Run `sudo apt install ./dmt_*.deb`.
- Bazzite. Run `sudo rpm-ostree install ./dmt-*.rpm` from the host session of the Bazzite installation and reboot into the new deployment.

If you already installed DMT from source, remove that copy first so Plasma loads the packaged plugins.

Sign out and back in on Fedora or Debian, then choose DMT under Global Theme. To uninstall, choose another Global Theme first and remove the `dmt` package using your system package manager. On Bazzite, run `sudo rpm-ostree uninstall dmt` and reboot.

## Build from source

Build with Qt 6 and KDE Frameworks development headers compatible with the target Plasma installation. On an immutable system such as Bazzite, run the installer in a Distrobox that shares the desktop user's home. Use a Fedora image matching the Bazzite release. The other prerequisites are a C++20 compiler, CMake, Extra CMake Modules, and the development packages for Qt Base, Qt Declarative, KDecoration and the KDE Frameworks listed in [CMakeLists.txt](CMakeLists.txt).

```bash
git clone --branch DMT https://github.com/Neikon/Darkly.git DMT
cd DMT
./install.sh
```

The installer builds and installs DMT under `~/.local/opt/dmt` and registers its assets for the current Plasma user. Set `DMT_BUILD_DIR` to reuse an out-of-tree build directory and `DMT_BUILD_JOBS` to change the build parallelism.

DMT uses softly outlined, rounded surfaces across its Plasma style, Qt controls and optional GTK palette. Hover and selected states use the active palette to distinguish controls, fields, tabs and tasks.


## Activate

1. Sign out and sign back in to load DMT's Qt plugins.
2. In **System Settings → Colors & Themes → Global Theme**, choose **DMT Dark** or **DMT Light**. DMT also appears individually in **Application Style**, **Plasma Style**, and **Window Decorations**. Open `dmt-settings6` for Darkly's inherited style and decoration settings, which DMT stores in `dmtrc`.
3. In **Desktop Effects**, use **Blur** for Frost. If you already use **Better Blur DX**, keep only that blur effect active. To try the experimental window animations and Veil, enable **DMT Motion** and turn off **Maximize**, **Squash**, and **Dialog Parent** to avoid duplicate effects. KWin may disable animation effects on software renderers. In **DMT Settings → Animations**, clear **Enable Veil** to keep DMT Motion without the blur around menus, tooltips, and dialogs.

To return to another theme, select it in **Global Theme** and restore your previous desktop effects. Then run `./uninstall.sh` and sign out and back in. Your DMT settings are kept in `~/.config/dmtrc`.

## Wallpaper colors

With DMT Dark or DMT Light selected, open **DMT Settings → General → Color palette**, choose a mode and click **Apply**.

- **Fixed DMT** keeps the original surface colors and uses Plasma’s accent setting for highlights.
- **Tokamak Pastel** uses Plasma’s wallpaper accent to tint the DMT surfaces, including window backgrounds, headers, menus, and the panel.
- **Material 3** extracts a seed from the wallpaper on Plasma’s first screen and uses Google’s Tonal Spot algorithm to generate the light or dark palette. DMT maps the separate surface, container, accent and text roles to the Plasma color scheme. It checks for wallpaper changes while the mode is active. Leaving Material 3 restores Plasma’s accent settings, with wallpaper accent enabled when you choose Pastel.

Material 3 reads local wallpaper images, including Plasma wallpaper packages, or a solid color when the wallpaper plugin exposes one. Plugins that do not expose an image or a color use the Material fallback. [Material 3 color sources](https://m3.material.io/styles/color/dynamic/choosing-a-source)

## Plasma panel opacity

With **DMT** selected in **Plasma Style**, open **DMT Settings → Transparency → Plasma** and adjust **Panel background** from 0% to 100%. Click **Apply** to update all Plasma panels. The slider changes the panel background fill. KWin's active blur effect controls the blur behind it. DMT replaces the current custom opacity variant each time you apply a different value. The default 90% restores the original DMT Plasma style and removes the custom variant.

Plasma may take a moment to redraw the panel after applying a change. If it still shows the old opacity, right-click the panel, enter **Edit Mode**, then exit. Signing out and back in also refreshes the panel.

## GTK and libadwaita colors

In **DMT Settings → General**, select **Use DMT colors in GTK and libadwaita apps**. It uses Plasma’s GTK color export and follows the current Plasma palette, including Pastel and Material 3. Reopen GTK apps after toggling the option or changing colors if they keep a cached palette. Flatpaks need access to the GTK configuration and may use their own stylesheet.

In **DMT Settings → Transparency → GTK and libadwaita**, set the opacity of window backgrounds, header bars, and menus and popovers. **100%** is opaque and is the default for all three. Text and controls retain their own opacity. Apps with their own opaque surfaces may cover the tinted background. The compositor controls background blur. Apps that do not request it can use Better Blur DX’s optional per-window rules.

Clear the checkbox to remove DMT’s GTK color and opacity rules. Existing GTK stylesheets and Plasma’s own GTK integration are preserved. Turn the option off before uninstalling if you want to remove the user color rules.

## Blur in Konsole and other apps

DMT uses KWin's built-in **Blur** effect for Frost. An app with a translucent background also needs to request blur for its own window. DMT Motion supplies Veil separately.

- **Konsole.** Open **Edit Current Profile → Appearance**, edit the active color scheme, and enable **Blur background** alongside background transparency. Bazzite's Vapor scheme has 90% opacity and leaves its blur setting disabled.
- **Zen Browser.** In `about:config`, set `zen.widget.linux.transparency` and `browser.tabs.allow_transparent_browser` to `true`. For a translucent sidebar, also set `zen.theme.acrylic-sidebar` to `true`. Restart Zen. Opaque page backgrounds still cover the desktop.

With Zen 1.28b (Flatpak) on Bazzite Wayland, a transparent test page showed the desktop clearly. The browser never sent a blur request to KWin during the test, so the background stayed sharp. To blur behind Zen or similar apps, **Better Blur DX** is an optional replacement for KWin's built-in Blur. Its force-blur rules let you target individual translucent windows.

Use one blur effect at a time. When switching between **Blur** and **Better Blur DX**, disable the current effect and click **Apply** before enabling the other. If blur extends outside a floating panel after switching effects, disable both, click **Apply**, then enable your chosen effect. [KWin floating panel issue](https://bugs.kde.org/show_bug.cgi?id=517396) · [Better Blur DX compatibility](https://github.com/xarblu/kwin-effects-better-blur-dx#incompatibility-with-other-effects)

## Design coverage

| Tokamak idea | DMT implementation |
| --- | --- |
| **Pastel** | Light and dark palettes with optional wallpaper tint across the color scheme. The opacity of content and sidebars follows the DMT transparency settings. |
| **Wells** | Recessed fields, groups, and slider tracks with a hairline and soft inner shading. |
| **Frost** | Menus, tooltips, dialogs, headers, status bars, and Plasma surfaces use a 90% tint where their surface supports alpha. Blur and contrast depend on the compositor. |
| **Glaze** | Tonal hover, checked and pressed states, with a pointer-following highlight on push buttons and a distinct fill for primary actions. |
| **Veil** | A transparent KWin veil blurs and lightly desaturates the area around native dialogs, menus, drop-downs and tooltips. It fades with distance over 200 px. Modal dialogs also softly veil the rest of the blocked window. |
| **Timing and direction** | Widget state fades and stacked-page transitions follow KDE's animation speed. Widget motion uses a critically damped curve. Stacked pages move in index order, mirrored for right-to-left layouts. |
| **Arcs and origin** | DMT Motion uses staggered axes for window transitions and grows app popups from the pointer when it can infer their origin. KWin supplies the geometry for minimize and restore. |
| **Iconography** | DMT ships symbolic actions at 16, 22, 32, and 48 px, plus layered folders at 32, 48, 64, and 96 px. Missing icons come from Tokamak when installed and otherwise from Breeze. |

The full Tokamak behavior also involves application and compositor changes. DMT leaves app-specific list reflow, touchpad gesture physics, and the Veil around ordinary active windows and popups drawn inside an application surface to those layers. The KWin popup effect approximates the origin and uses scaling without Tokamak's combined crop. Qt Quick coverage depends on the application's controls and the KDE platform integration.

## Verification

Built in a Fedora 45 Distrobox. Loaded both variants in Bazzite 45 with Plasma 6.8.4 and Wayland. The Qt test suite covers inherited Darkly settings and DMT's push-button rendering. KWin Motion was exercised on the VM with animations temporarily enabled for its software renderer.

DMT is derived from [Darkly](https://github.com/Bali10050/Darkly) and retains its source license and attribution.
