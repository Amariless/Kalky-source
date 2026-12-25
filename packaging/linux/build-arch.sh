#!/usr/bin/env bash
# Builds the Arch package into dist/ from the finished .deb, so it carries the
# same calculating library inside and does not break when Arch updates its own.
# Run it on Arch, after build-packages.sh. To build everything from source, use
# the PKGBUILD in this folder.
set -euo pipefail
cd "$(dirname "$0")/../.."
V=$(grep -oP 'project\(Kalky VERSION \K[0-9.]+' CMakeLists.txt)
DEB="$PWD/dist/kalky_${V}_amd64.deb"
[ -f "$DEB" ] || { echo "Missing $DEB: run build-packages.sh first." >&2; exit 1; }
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
cat > "$T/PKGBUILD" <<P
# Maintainer: Amariless <179225926+Amariless@users.noreply.github.com>
pkgname=kalky
pkgver=$V
pkgrel=1
pkgdesc="Complete calculator that stays calm"
arch=('x86_64')
url="https://github.com/Amariless/Kalky"
license=('GPL-3.0-or-later' 'OFL-1.1')
depends=('qt6-base' 'hicolor-icon-theme')
optdepends=('qt6-wayland: native Wayland windows')
options=('!debug' '!strip')
package() {
    bsdtar -xOf "$DEB" 'data.tar*' | bsdtar -xf - -C "\$pkgdir"
    install -d "\$pkgdir/usr/share/licenses/kalky"
    mv "\$pkgdir/usr/share/doc/kalky/copyright" "\$pkgdir/usr/share/licenses/kalky/LICENSE"
    mv "\$pkgdir/usr/share/doc/kalky/DSEG-LICENSE.txt" "\$pkgdir/usr/share/licenses/kalky/"
    rm -r "\$pkgdir/usr/share/doc"
}
P
(cd "$T" && PKGDEST="$T" PACKAGER="Amariless <179225926+Amariless@users.noreply.github.com>" makepkg -f --nodeps >/dev/null)
mv "$T/kalky-$V-1-x86_64.pkg.tar.zst" dist/
