#!/bin/sh
# SPDX-License-Identifier: MIT
set -eu
cd "$(dirname "$0")"
version='0.1.0~teste2'
output="${1:-../perspicio-sddm-theme_${version}_all.deb}"
case "$output" in /*) ;; *) output="$PWD/$output";; esac
pkg=$(mktemp -d)
chmod 0755 "$pkg"
trap 'rm -rf "$pkg"' EXIT HUP INT TERM
install -d -m 0755 "$pkg/DEBIAN" "$pkg/usr/share/sddm/themes/perspicio-login" "$pkg/usr/share/doc/perspicio-sddm-theme"
install -m 0644 perspicio-login/*.qml perspicio-login/metadata.desktop perspicio-login/theme.conf "$pkg/usr/share/sddm/themes/perspicio-login/"
install -m 0644 ../LICENSE "$pkg/usr/share/doc/perspicio-sddm-theme/copyright"
size=$(du -sk --exclude=DEBIAN "$pkg" | cut -f1)
cat > "$pkg/DEBIAN/control" <<CONTROL
Package: perspicio-sddm-theme
Version: $version
Architecture: all
Maintainer: Perspicio OS <contato@perspicio.invalid>
Section: x11
Priority: optional
Installed-Size: $size
Depends: sddm (>= 0.21), qml6-module-qtquick, qml6-module-qtquick-controls, qml6-module-qtquick-layouts, qml6-module-qtquick-templates, qml6-module-qtquick-window, qml6-module-qtqml, qml6-module-qtqml-models, qml6-module-qtqml-workerscript, qml6-module-qt-labs-folderlistmodel
Recommends: perspicio-branding
Description: tema opcional de login Qt6 do Perspicio OS
 Tema visual do SDDM com painel central e seletor de sessao discreto.
 Usa exclusivamente a autenticacao e acoes nativas do SDDM.
 Nao seleciona o tema automaticamente e nao altera configuracoes de sessao.
CONTROL
(cd "$pkg"; find usr -type f -print0 | LC_ALL=C sort -z | xargs -0 md5sum > DEBIAN/md5sums)
dpkg-deb --root-owner-group -Zxz --build "$pkg" "$output"
