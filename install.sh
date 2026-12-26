#!/usr/bin/env bash
set -euo pipefail

src=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
prefix="$HOME/.local/opt/dmt"
data="${XDG_DATA_HOME:-$HOME/.local/share}"
config="${XDG_CONFIG_HOME:-$HOME/.config}"
hook="$config/plasma-workspace/env/dmt.sh"
build="${DMT_BUILD_DIR:-$src/build-dmt}"

# Only these entries are exposed to the desktop. Everything else lives in the DMT prefix.
entries=(
    applications/io.github.Neikon.DMT.Settings.desktop
    applications/dmtstyleconfig.desktop
    applications/kcm_dmtdecoration.desktop
    color-schemes/DMTDark.colors
    color-schemes/DMTLight.colors
    color-schemes/DMTDarkPastel.colors
    color-schemes/DMTLightPastel.colors
    icons/dmt
    icons/hicolor/scalable/apps/dmt-settings.svgz
    kstyle/themes/dmt.themerc
    kwin/effects/dmtmotion
    plasma/desktoptheme/dmt
    plasma/look-and-feel/io.github.Neikon.DMT.dark
    plasma/look-and-feel/io.github.Neikon.DMT.light
)

if [[ ${1:-} == --uninstall ]]; then
    for entry in "${entries[@]}"; do
        if [[ $(readlink -- "$data/$entry") == "$prefix/share/$entry" ]]; then
            rm -- "$data/$entry"
        fi
    done
    for helper in dmt-settings6 dmt-material-colors; do
        if [[ $(readlink -- "$HOME/.local/bin/$helper") == "$prefix/bin/$helper" ]]; then
            rm -- "$HOME/.local/bin/$helper"
        fi
    done
    autostart="$config/autostart/dmt-material-colors.desktop"
    if [[ $(readlink -- "$autostart") == "$prefix/etc/xdg/autostart/dmt-material-colors.desktop" ]]; then
        rm -- "$autostart"
    fi
    if [[ -f "$hook" ]] && [[ $(head -n 1 -- "$hook") == '# Installed by DMT' ]]; then
        rm -- "$hook"
    fi
    if [[ -f "$prefix/.dmt-install" ]]; then
        rm -r -- "$prefix"
    fi
    exit 0
fi

if [[ $# -gt 1 || ( $# -eq 1 && $1 != qt6 ) ]]; then
    printf '%s\n' 'Usage: ./install.sh [qt6 | --uninstall]' >&2
    exit 2
fi
if [[ -L "$prefix" || ( -e "$prefix" && ! -f "$prefix/.dmt-install" ) ]]; then
    printf 'DMT installation path is already in use: %s\n' "$prefix" >&2
    exit 1
fi
if [[ -e "$hook" && $(head -n 1 -- "$hook") != '# Installed by DMT' ]]; then
    printf 'DMT environment hook is already in use: %s\n' "$hook" >&2
    exit 1
fi

link_entry() {
    local source=$1 destination=$2
    if [[ $(readlink -- "$destination") == "$source" || ! -e "$source" ]]; then
        return
    fi
    mkdir -p -- "$(dirname -- "$destination")"
    ln -s -- "$source" "$destination"
}

cmake -S "$src" -B "$build" -DCMAKE_BUILD_TYPE=Release \
    -DBUILD_QT5=OFF -DBUILD_QT6=ON -DWITH_DECORATIONS=ON -DWITH_KWIN_EFFECT=OFF \
    -DCMAKE_INSTALL_PREFIX="$prefix" -DKDE_INSTALL_QTPLUGINDIR=lib/qt6/plugins \
    -DKDE_INSTALL_AUTOSTARTDIR=etc/xdg/autostart
cmake --build "$build" --parallel "${DMT_BUILD_JOBS:-2}"
mkdir -p -- "$prefix"
touch -- "$prefix/.dmt-install"
cmake --install "$build"

for entry in "${entries[@]}"; do
    link_entry "$prefix/share/$entry" "$data/$entry"
done
for helper in dmt-settings6 dmt-material-colors; do
    link_entry "$prefix/bin/$helper" "$HOME/.local/bin/$helper"
done
link_entry "$prefix/etc/xdg/autostart/dmt-material-colors.desktop" "$config/autostart/dmt-material-colors.desktop"
mkdir -p -- "$(dirname -- "$hook")"
cat > "$hook" <<'ENV'
# Installed by DMT
export QT_PLUGIN_PATH="$HOME/.local/opt/dmt/lib/qt6/plugins${QT_PLUGIN_PATH:+:$QT_PLUGIN_PATH}"
ENV
printf '%s\n' 'DMT installed. Sign out and back in, then select DMT Dark or DMT Light in Global Theme.'
