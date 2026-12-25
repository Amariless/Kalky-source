#!/usr/bin/env bash
# Builds the .deb and the .rpm into dist/, inside the kalky-build image
# (Ubuntu 22.04). One package serves every distribution: the calculating
# library goes inside the program, and Qt 6.2 or newer comes from the system.
#   docker build -t kalky-build packaging/linux
#   packaging/linux/in-container.sh packaging/linux/build-packages.sh
set -euo pipefail
cd "$(dirname "$0")/../.."
V=$(grep -oP 'project\(Kalky VERSION \K[0-9.]+' CMakeLists.txt)
B=build-packages
cmake -S . -B $B -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr -DKALKY_STATIC_ENGINE=ON >/dev/null
cmake --build $B
rm -rf $B/root && DESTDIR="$PWD/$B/root" cmake --install $B --strip >/dev/null
mkdir -p dist
desktop-file-validate $B/root/usr/share/applications/kalky.desktop
DESC="Complete calculator that stays calm"
LONG="Basic and scientific calculator with exact arithmetic, statistics, number
 bases, unit and currency conversion, graphs, equations, matrices, loans and dates."

D=$B/deb; rm -rf $D; cp -a $B/root $D
mkdir -p $D/DEBIAN $D/usr/share/doc/kalky
mv $D/usr/share/licenses/kalky/LICENSE $D/usr/share/doc/kalky/copyright
mv $D/usr/share/licenses/kalky/DSEG-LICENSE.txt $D/usr/share/doc/kalky/; rm -r $D/usr/share/licenses
cat > $D/DEBIAN/control <<C
Package: kalky
Version: $V
Architecture: amd64
Maintainer: Amariless <179225926+Amariless@users.noreply.github.com>
Section: math
Priority: optional
Installed-Size: $(du -sk $D/usr | cut -f1)
Depends: libc6 (>= 2.34), libstdc++6 (>= 11), libqt6widgets6 (>= 6.2), libqt6gui6 (>= 6.2), libqt6network6 (>= 6.2), libqt6dbus6 (>= 6.2), libqt6core6 (>= 6.2), libqt6gui6 (>= 6.4) | qt6-qpa-plugins
Recommends: qt6-wayland, ca-certificates
Homepage: https://github.com/Amariless/Kalky
Description: $DESC
 $LONG
C
dpkg-deb --root-owner-group -Zxz -b $D "dist/kalky_${V}_amd64.deb"

R=$PWD/$B/rpm; rm -rf "$R"; mkdir -p "$R"
cat > "$R/kalky.spec" <<S
Name: kalky
Version: $V
Release: 1
Summary: $DESC
License: GPL-3.0-or-later AND OFL-1.1
URL: https://github.com/Amariless/Kalky
AutoReqProv: no
# Library names, not package names: Fedora and openSUSE call them differently.
Requires: libQt6Widgets.so.6()(64bit), libQt6Gui.so.6()(64bit), libQt6Network.so.6()(64bit), libQt6DBus.so.6()(64bit), libQt6Core.so.6(Qt_6.2)(64bit)
Requires: libstdc++.so.6()(64bit), libc.so.6(GLIBC_2.34)(64bit)
%define _build_id_links none
%define _binary_payload w19.zstdio
%description
$LONG
%install
cp -a $PWD/$B/root/. %{buildroot}/
%files
/usr/bin/kalky
/usr/share/applications/kalky.desktop
/usr/share/metainfo/io.github.amariless.Kalky.metainfo.xml
/usr/share/icons/hicolor/scalable/apps/kalky.svg
/usr/share/icons/hicolor/256x256/apps/kalky.png
%license /usr/share/licenses/kalky
S
rpmbuild -bb --quiet --define "_topdir $R" --define "_rpmdir $R/out" "$R/kalky.spec"
cp "$R"/out/x86_64/*.rpm "dist/kalky-$V-1.x86_64.rpm"
objdump -T $B/root/usr/bin/kalky | grep -oE 'GLIBC_[0-9.]+|GLIBCXX_[0-9.]+' | sort -Vu | awk -F_ '{m[$1]=$2} END {for (k in m) print "needs", k, m[k]}'
ls -l dist
