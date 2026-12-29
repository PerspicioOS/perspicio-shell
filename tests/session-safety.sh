#!/bin/sh
# SPDX-License-Identifier: MIT
# No calls to the real systemd or activation environment; disposable scripts only.
set -eu
source=$1/session/perspicio-shell-session
if [ "$(id -u)" = 0 ]; then
    echo "SKIP: teste exige usuário comum"
    exit 77
fi
root=$(mktemp -d)
trap 'rm -rf -- "$root"' EXIT
mkdir "$root/bin" "$root/home" "$root/runtime" "$root/config" "$root/config/kdedefaults"
chmod 700 "$root/runtime"
touch "$root/config/kdedefaults/kdeglobals"
export HOME="$root/home" XDG_CONFIG_HOME="$root/config" XDG_RUNTIME_DIR="$root/runtime"
export DBUS_SESSION_BUS_ADDRESS="unix:path=$root/inexistente"
export MOCK_LOG="$root/log"
export PATH="$root/bin:$PATH"
# Replace only the absolute executable in the test copy; mock all system commands.
sed "s|/usr/bin/perspicio-shell|$root/bin/perspicio-shell|g" "$source" > "$root/session"
cat > "$root/bin/systemctl" <<'MOCK'
#!/bin/sh
printf 'systemctl %s\n' "$*" >> "$MOCK_LOG"
case "$*" in
    *"is-active graphical-session.target"*) exit 1 ;;
    *"start perspicio-shell-session.target"*) exit 1 ;;
esac
exit 0
MOCK
cat > "$root/bin/perspicio-shell" <<'MOCK'
#!/bin/sh
printf 'shell %s\n' "$*" >> "$MOCK_LOG"
case "$1" in
    --save-session-env) printf '{}' > "$2"; exit 0 ;;
    --restore-session-env) test -f "$2"; exit $? ;;
esac
exit 0
MOCK
cat > "$root/bin/dbus-update-activation-environment" <<'MOCK'
#!/bin/sh
printf 'activation %s\n' "$*" >> "$MOCK_LOG"
exit "${MOCK_IMPORT_FAIL:-0}"
MOCK
chmod +x "$root/bin/"*
# "! comando" nunca encerra o script com "set -e"; a ausência precisa de um exit explícito.
absent() {
    if grep -q -- "$1" "$MOCK_LOG"; then
        echo "FALHA: não deveria aparecer no registro: $1" >&2
        exit 1
    fi
}
# Insecure runtime or symlink is rejected before systemd is touched.
chmod 775 "$root/runtime"
if sh "$root/session"; then exit 1; fi
test ! -e "$MOCK_LOG"
chmod 700 "$root/runtime"
ln -s "$root/runtime" "$root/alias"
if XDG_RUNTIME_DIR="$root/alias" sh "$root/session"; then exit 1; fi
test ! -e "$MOCK_LOG"
# Concurrent session preparation must not touch systemd.
(
    flock -n 9
    if sh "$root/session"; then exit 1; fi
    test ! -e "$MOCK_LOG"
) 9>>"$root/runtime/perspicio-shell.lock"
# Partial environment import must be rolled back, without stopping another session.
export MOCK_IMPORT_FAIL=1
export UNRELATED_PRIVATE_TOKEN="not-for-the-user-manager"
if sh "$root/session"; then exit 1; fi
grep -q '^shell --save-session-env .*PLASMA_DEFAULT_SHELL' "$MOCK_LOG"
grep -q '^shell --restore-session-env ' "$MOCK_LOG"
absent '^systemctl .*stop '
absent 'UNRELATED_PRIVATE_TOKEN'
test -z "$(find "$root/runtime" -mindepth 1 -type d -print)"
# Failed unit start rolls back after stopping only the session being started.
: > "$MOCK_LOG"
export MOCK_IMPORT_FAIL=0
if sh "$root/session"; then exit 1; fi
grep -q '^systemctl --user stop perspicio-shell-session.target graphical-session.target$' "$MOCK_LOG"
grep -q '^shell --restore-session-env ' "$MOCK_LOG"
test -z "$(find "$root/runtime" -mindepth 1 -type d -print)"
grep -q '^systemctl --user set-environment PLASMA_DEFAULT_SHELL=org.perspicioos.shell.lockscreen$' "$MOCK_LOG"
absent '^activation .*PLASMA_DEFAULT_SHELL'
test ! -e "$root/config/plasmashellrc"
echo "ok: runtime, concorrência, importação parcial e falha de inicialização"
