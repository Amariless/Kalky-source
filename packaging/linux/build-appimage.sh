#!/usr/bin/env bash
# Builds the AppImage into dist/, inside the kalky-appimage image:
#   docker build -t kalky-appimage -f packaging/linux/Dockerfile.appimage packaging/linux
#   IMAGE=kalky-appimage packaging/linux/in-container.sh packaging/linux/build-appimage.sh
set -euo pipefail
cd "$(dirname "$0")/../.."
V=$(grep -oP 'project\(Kalky VERSION \K[0-9.]+' CMakeLists.txt)
B=$PWD/build-appimage
cmake -S . -B "$B" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr -DKALKY_STATIC_ENGINE=ON \
    -DCMAKE_PREFIX_PATH=/opt/qt/current >/dev/null
cmake --build "$B"
rm -rf "$B/AppDir" && DESTDIR="$B/AppDir" cmake --install "$B" --strip >/dev/null
export LD_LIBRARY_PATH=/opt/qt/current/lib
P=/opt/qt/current/plugins
export QMAKE=/opt/qt/current/bin/qmake6 EXTRA_PLATFORM_PLUGINS="$(cd $P/platforms && ls libqxcb.so libqwayland*.so | paste -sd';')" EXTRA_QT_MODULES=waylandcompositor
# Qt opens OpenSSL while running, so nothing says it is needed: rates and updates use it.
mkdir -p "$B/AppDir/usr/plugins/tls" && cp $P/tls/libqopensslbackend.so "$B/AppDir/usr/plugins/tls/"
SSL=()
# libOpenGL comes with some desktops only.
for l in libssl.so.3 libcrypto.so.3 libcom_err.so.2 libOpenGL.so.0; do
    SSL+=(--library "$(/sbin/ldconfig -p | awk -v l=$l '$1 == l && /x86-64/ {print $NF; exit}')")
done
cd "$B"

cp /opt/linuxdeploy /opt/linuxdeploy-plugin-qt /tmp/ && cd /tmp && chmod +x linuxdeploy linuxdeploy-plugin-qt
./linuxdeploy --appdir "$B/AppDir" --desktop-file "$B/AppDir/usr/share/applications/kalky.desktop" \
    --icon-file "$B/AppDir/usr/share/icons/hicolor/256x256/apps/kalky.png" "${SSL[@]}" --plugin qt >"$B/linuxdeploy.log" 2>&1 \
    || { tail -30 "$B/linuxdeploy.log"; exit 1; }
rm -rf "$B/AppDir/usr/translations"  # Qt's own dialogs are not used
# Kalky opens no pictures, draws nothing with the graphics card, makes its own
# window frames and never asks what network there is.
(cd "$B/AppDir/usr/plugins" && rm -rf imageformats networkinformation wayland-decoration-client wayland-graphics-integration-client xcbglintegrations \
    && find wayland-shell-integration -type f ! -name libxdg-shell.so -delete)
# Then the libraries nothing left asks for. Some are opened by name, so no file says it needs them.
cd "$B/AppDir/usr/lib"
while :; do
    wanted=$(find .. -type f \( -path '../bin/*' -o -name '*.so*' \) -exec readelf -d {} + 2>/dev/null | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p'; printf '%s\n' libssl.so.3 libcrypto.so.3 libdbus-1.so.3)
    extra=$(ls | grep -vxF "$wanted" || true)
    [ -n "$extra" ] || break
    echo "not needed:" $extra
    rm -f $extra
done
cd /tmp
mkdir -p "$B/../dist"
OUT="$B/../dist/Kalky-$V-x86_64.AppImage"
ARCH=x86_64 /opt/appimagetool --runtime-file /opt/runtime -u "gh-releases-zsync|Amariless|Kalky|latest|Kalky-*-x86_64.AppImage.zsync" \
    "$B/AppDir" "$OUT" >"$B/appimagetool.log" 2>&1 || { tail "$B/appimagetool.log"; exit 1; }
[ -f "Kalky-$V-x86_64.AppImage.zsync" ] && mv "Kalky-$V-x86_64.AppImage.zsync" "$B/../dist/"
du -sh "$B/AppDir/usr/"* | sort -h | tail -5; du -ah "$B/AppDir/usr/lib" | sort -h | tail -9; ls -l "$B/../dist"
