#!/bin/sh
# SPDX-License-Identifier: MIT
# Regras do projeto que não dependem de compilar: static.sh <pasta do projeto>
set -u
cd "$1" || exit 1
failures=0
check() { if eval "$2"; then echo "ok: $1"; else echo "FALHA: $1"; failures=$((failures + 1)); fi; }

session=session-perspicio-shell.desktop
check "a sessão não passa à frente do Plasma na lista do SDDM" \
    '[ "$(printf "%s\n" plasma.desktop plasmax11.desktop plasma-x11.desktop '$session' | LC_ALL=C sort | tail -n 1)" = '$session' ]'
check "a sessão aponta para o programa instalado" \
    'grep -qx "Exec=/usr/bin/perspicio-shell-session" session/'$session
check "o KWin reconhece o executável (caminho absoluto e interface declarada)" \
    'grep -qx "Exec=/usr/bin/perspicio-shell" data/org.perspicioos.shell.desktop && grep -qx "X-KDE-Wayland-Interfaces=org_kde_plasma_window_management" data/org.perspicioos.shell.desktop'
check "o plasmashell não é iniciado" \
    '! grep -rnE "^(Wants|Requires|BindsTo|ExecStart).*(plasmashell|plasma-workspace|plasma-core|ksmserver)" session/'
check "nenhum acesso à internet no código" \
    '! grep -rnE "QNetworkAccessManager|QTcpSocket|QSslSocket|XMLHttpRequest|curl|wget" src qml session'
check "nenhum cronômetro repetitivo" \
    '! grep -rnE "setSingleShot\(false\)|repeat: *true|startTimer\(" src qml'
check "cópia da Perspicio.UI não embutida" \
    '! find . -path ./debian -prune -o \( -name Theme.qml -o -name "GlassWindow.qml" -o -name "windowblur.*" \) -print | grep -q .'
check "scripts de instalação não mexem no SDDM nem em outros pacotes" \
    '! grep -rnE "sddm|update-alternatives|systemctl (enable|disable|mask)|rm -" debian --include="*.postinst" --include="*.prerm" --include="*.postrm" --include="*.preinst"'
check "script da sessão tem sintaxe POSIX válida" 'sh -n session/perspicio-shell-session'
check "versões iguais no CMake e no pacote" \
    'grep -q "VERSION $(sed -n "1s/.*(\([0-9.]*\)[^)]*).*/\1/p" debian/changelog) " CMakeLists.txt'
check "tema de bloqueio instalado separado, API nativa" \
    'grep -q "plasma/shells/org.perspicioos.shell.lockscreen" CMakeLists.txt && grep -q "X-Plasma-APIVersion.*2" lockscreen/metadata.json'
check "nenhum comando de autenticação ou liberação manual" \
    '! grep -rnE "pam_authenticate|loginctl.*unlock|UnlockSession|Qt.quit|XMLHttpRequest|QProcess|https?://" lockscreen/contents/lockscreen/LockView.qml'
check "apenas a interface do greeter pode solicitar saída, guardada pelo backend" \
    'grep -q "if (authenticator.unlocked)" lockscreen/contents/lockscreen/LockScreen.qml && grep -q "Qt.quit()" lockscreen/contents/lockscreen/LockScreen.qml'
exit "$failures"
