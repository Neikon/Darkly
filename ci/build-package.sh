#!/usr/bin/env bash
set -euo pipefail

src=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
format=${1:?Usage: build-package.sh rpm|deb BUILD_DIR OUTPUT_DIR}
build=$(realpath -m -- "${2:?Missing build directory}")
out=$(realpath -m -- "${3:?Missing output directory}")
revision=${DMT_PACKAGE_RELEASE:-1}

case "$format" in
    rpm) flags=(-DBUILD_RPMS=ON -DBUILD_DEBS=OFF) ;;
    deb) flags=(-DBUILD_RPMS=OFF -DBUILD_DEBS=ON) ;;
    *) printf 'Unsupported package format: %s\n' "$format" >&2; exit 2 ;;
esac

cmake -S "$src" -B "$build" -G Ninja "${flags[@]}" \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr \
    -DKDE_INSTALL_USE_QT_SYS_PATHS=ON -DDMT_PACKAGE_RELEASE="$revision" \
    -DBUILD_QT5=OFF -DBUILD_QT6=ON -DBUILD_TESTING=ON \
    -DWITH_DECORATIONS=ON -DWITH_KWIN_EFFECT=OFF
cmake --build "$build" --parallel "${DMT_BUILD_JOBS:-2}"
for suite in kstyle6 colors/material; do
    QT_QPA_PLATFORM=offscreen ctest --test-dir "$build/$suite" --output-on-failure --no-tests=error
done

package_dir=$(mktemp -d "$build/native-package.XXXXXX")
trap 'rm -r -- "$package_dir"' EXIT
cpack --config "$build/CPackConfig.cmake" -B "$package_dir"
shopt -s nullglob
packages=("$package_dir"/*."$format")
if (( ${#packages[@]} != 1 )); then
    printf 'Expected one %s package, found %s\n' "$format" "${#packages[@]}" >&2
    exit 1
fi

package=${packages[0]}
source /etc/os-release
mkdir -p "$out"
version=$(<"$src/VERSION")
case "$format" in
    rpm)
        rpm -qp --requires "$package"
        rpm -qpl "$package" > "$build/package-files.txt"
        asset="dmt-${version}-${revision}.fedora${VERSION_ID}.x86_64.rpm"
        ;;
    deb)
        dpkg-deb --field "$package" Package Version Architecture Depends
        dpkg-deb --fsys-tarfile "$package" | tar -tf - > "$build/package-files.txt"
        asset="dmt_${version}-${revision}_debian${VERSION_ID}_amd64.deb"
        ;;
esac

for file in /styles/dmt6.so /org.kde.kdecoration3/org.kde.dmt.so \
    /bin/dmt-settings6 /bin/dmt-material-colors /autostart/dmt-material-colors.desktop \
    /applications/io.github.Neikon.DMT.Settings.desktop \
    /color-schemes/DMTDark.colors /color-schemes/DMTLight.colors \
    /color-schemes/DMTDarkPastel.colors /color-schemes/DMTLightPastel.colors \
    /plasma/look-and-feel/io.github.Neikon.DMT.dark/metadata.json \
    /kwin/effects/dmtmotion/contents/config/main.xml \
    /kwin/effects/dmtmotion/contents/shaders/veil.frag; do
    grep -Fq "$file" "$build/package-files.txt"
done
cp -- "$package" "$out/$asset"
