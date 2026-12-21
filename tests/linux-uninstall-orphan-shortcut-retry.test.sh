#!/usr/bin/env bash
# Verify manual recovery from a stale shortcut using a disposable HOME.
set -euo pipefail

root=$(cd -- "$(dirname -- "$0")/.." && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
export HOME="$work/home"
export REAL_RM
REAL_RM=$(command -v rm)
export TEST_SHORTCUT="$HOME/.local/share/applications/biofeedback.desktop"
export FAIL_ONCE="$work/refuse-shortcut"
export REMOVE_TRACE="$work/removals"
export BIOFEEDBACK_INSTALL_DIR="$HOME/.local/opt/biofeedback"
export BIOFEEDBACK_REMOVE_DATA=0
export BIOFEEDBACK_DATA_DIR="$HOME/.local/share/biofeedback/data"

mkdir -p -- "$(dirname -- "$TEST_SHORTCUT")" "$BIOFEEDBACK_DATA_DIR" "$work/bin"
printf 'Fikcyjny, nieużywany skrót\n' >"$TEST_SHORTCUT"
printf 'Nie zmieniać tej próbki.\n' >"$BIOFEEDBACK_DATA_DIR/note.txt"
cp -- "$BIOFEEDBACK_DATA_DIR/note.txt" "$work/original"
touch -- "$FAIL_ONCE"
cat >"$work/bin/rm" <<'STUB'
#!/usr/bin/env bash
set -euo pipefail
last=${!#}
printf '%s\n' "$last" >>"$REMOVE_TRACE"
if [[ "$last" == "$TEST_SHORTCUT" && -e "$FAIL_ONCE" ]]; then
  "$REAL_RM" -f -- "$FAIL_ONCE"
  exit 37
fi
exec "$REAL_RM" "$@"
STUB
chmod +x -- "$work/bin/rm"

run() { PATH="$work/bin:$PATH" bash "$root/packaging/linux/uninstall.sh"; }

if run >"$work/first.out" 2>"$work/first.err"; then exit 9; else result=$?; fi
[[ "$result" == 37 && -e "$TEST_SHORTCUT" && ! -e "$BIOFEEDBACK_INSTALL_DIR" ]]
[[ ! -s "$work/first.out" ]]
grep -Fq 'nie udało się usunąć skrótu Biofeedback (kod 37). Danych nie zmieniono.' "$work/first.err"
cmp -- "$work/original" "$BIOFEEDBACK_DATA_DIR/note.txt"

run >"$work/second.out" 2>"$work/second.err"
[[ ! -s "$work/second.err" && ! -e "$TEST_SHORTCUT" && ! -e "$BIOFEEDBACK_INSTALL_DIR" ]]
grep -Fq 'Dane pacjentów pozostawiono bez zmian.' "$work/second.out"
cmp -- "$work/original" "$BIOFEEDBACK_DATA_DIR/note.txt"
printf '%s\n%s\n' "$TEST_SHORTCUT" "$TEST_SHORTCUT" >"$work/expected-removals"
cmp -- "$work/expected-removals" "$REMOVE_TRACE"
echo 'Retry removed only the orphan shortcut; synthetic data remained untouched.'
