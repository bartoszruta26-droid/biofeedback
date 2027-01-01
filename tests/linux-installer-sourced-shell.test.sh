#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail

root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd -P)"
work="$(mktemp -d)"
trap 'rm -rf -- "$work"' EXIT
home="$work/fixture-home"
install="$home/.local/opt/biofeedback"
shortcut="$home/.local/share/applications/biofeedback.desktop"
data="$home/.local/share/biofeedback/data/probe"
bundle="$work/bundle"
mkdir -p "$install" "$(dirname "$shortcut")" "$(dirname "$data")" "$bundle" "$work/bin" "$work/caller"
cp "$root/packaging/linux/install.sh" "$bundle/install.sh"
printf 'old fixture app' >"$install/biofeedback"
printf 'old fixture shortcut' >"$shortcut"
printf 'local fixture data' >"$data"
printf 'new fixture app' >"$bundle/biofeedback"
printf '# fake run\n' >"$bundle/run.sh"
printf '# fake uninstall\n' >"$bundle/uninstall.sh"
printf '[Desktop Entry]\nExec=@INSTALL_DIR@/run.sh\n' >"$bundle/biofeedback.desktop.in"
printf '#!/usr/bin/env bash\nprintf "dialout\\n"\n' >"$work/bin/id"
chmod +x "$work/bin/id"
isolated=(env -i "HOME=$home" "PATH=$work/bin:/usr/bin:/bin" USER=fixture LC_ALL=C)

status=0
(
  cd -- "$work/caller"
  "${isolated[@]}" bash -c '
    set +e +u
    set +o pipefail
    INSTALL_DIR=caller-owned
    status=0
    source "$1" || status=$?
    [[ "$status" == 2 && "$INSTALL_DIR" == caller-owned && "$PWD" == "$2" ]] || exit 91
    [[ "$-" != *e* && "$-" != *u* ]] || exit 92
    if shopt -qo pipefail; then exit 93; fi
    printf "caller still running\n"
  ' fixture "$bundle/install.sh" "$work/caller"
) >"$work/out" 2>"$work/err" || status=$?
printf 'old fixture app' | cmp - "$install/biofeedback"
printf 'old fixture shortcut' | cmp - "$shortcut"
printf 'local fixture data' | cmp - "$data"
[[ "$status" == 0 ]]
printf 'caller still running\n' | cmp - "$work/out"
printf '%s\n' 'Biofeedback: uruchom install.sh jako polecenie, nie przez source.' | cmp - "$work/err"

"${isolated[@]}" bash "$bundle/install.sh" >"$work/out" 2>"$work/err"
test ! -s "$work/err"
printf 'new fixture app' | cmp - "$install/biofeedback"
printf '[Desktop Entry]\nExec=%s/run.sh\n' "$install" | cmp - "$shortcut"
printf 'local fixture data' | cmp - "$data"
test -x "$install/run.sh"
echo 'Sourcing made no changes; explicit execution copied the synthetic bundle.'
