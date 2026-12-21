#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail

root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd -P)"
work="$(mktemp -d)"
trap 'rm -rf -- "$work"' EXIT
export HOME="$work/home"
unset BIOFEEDBACK_INSTALL_DIR BIOFEEDBACK_DATA_DIR BIOFEEDBACK_REMOVE_DATA
install_dir="$HOME/.local/opt/biofeedback"
shortcut="$HOME/.local/share/applications/biofeedback.desktop"
data="$HOME/.local/share/biofeedback/data/fixture.txt"
mkdir -p "$install_dir" "$(dirname -- "$shortcut")" "$(dirname -- "$data")" "$work/caller"
printf 'fixture app' > "$install_dir/biofeedback"
printf 'fixture shortcut' > "$shortcut"
printf 'fixture data' > "$data"
script="$root/packaging/linux/uninstall.sh"

status=0
(
  cd -- "$work/caller"
  bash -c '
    set +e +u
    set +o pipefail
    INSTALL_DIR=caller-owned
    status=0
    source "$1" || status=$?
    [[ "$status" == 2 && "$INSTALL_DIR" == caller-owned && "$PWD" == "$2" ]] || exit 91
    [[ "$-" != *e* && "$-" != *u* ]] || exit 92
    if shopt -qo pipefail; then exit 93; fi
    printf "caller still running\n"
  ' fixture "$script" "$work/caller" > "$work/out" 2> "$work/err"
) || status=$?
printf 'fixture app' | cmp - "$install_dir/biofeedback"
printf 'fixture shortcut' | cmp - "$shortcut"
printf 'fixture data' | cmp - "$data"
[[ "$status" == 0 ]]
printf 'caller still running\n' | cmp - "$work/out"
printf '%s\n' 'Biofeedback: uruchom uninstall.sh jako polecenie, nie przez source.' | cmp - "$work/err"

bash "$script" > "$work/out" 2> "$work/err"
test ! -s "$work/err"
test ! -e "$install_dir"
test ! -e "$shortcut"
printf 'fixture data' | cmp - "$data"
echo 'Sourcing made no changes; direct uninstallation preserved the synthetic data.'
