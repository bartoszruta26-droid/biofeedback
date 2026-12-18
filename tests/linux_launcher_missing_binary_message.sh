#!/usr/bin/env bash
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd -P)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
mkdir -p "$tmp/fikcyjny pakiet"
cp "$root/packaging/linux/run.sh" "$tmp/fikcyjny pakiet/run.sh"
launch="$tmp/fikcyjny pakiet/run.sh"
bin="$tmp/fikcyjny pakiet/biofeedback"
check_failure() {
  local expected="$1" message="$2" status=0
  LC_ALL=C bash "$launch" >"$tmp/out" 2>"$tmp/err" || status=$?
  test "$status" -eq "$expected"
  test ! -s "$tmp/out"
  printf '%s\n' "$message" | cmp - "$tmp/err"
}
check_failure 127 'Biofeedback: nie znaleziono programu w katalogu pakietu.'
mkdir -- "$bin"
check_failure 126 'Biofeedback: programu w katalogu pakietu nie można uruchomić.'
rmdir -- "$bin"
printf '#!/bin/sh\nprintf "%%s\\n" "$1"\nexit 17\n' > "$bin"
chmod 0644 -- "$bin"
check_failure 126 'Biofeedback: programu w katalogu pakietu nie można uruchomić.'
chmod 0755 -- "$bin"
status=0
bash "$launch" 'fikcyjny argument' >"$tmp/out" 2>"$tmp/err" || status=$?
test "$status" -eq 17
test ! -s "$tmp/err"
printf '%s\n' 'fikcyjny argument' | cmp - "$tmp/out"
