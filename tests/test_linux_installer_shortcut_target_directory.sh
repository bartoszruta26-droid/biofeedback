#!/usr/bin/env bash
# Isolated installer receipt check: no actual app or user home.
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf -- "$work"' EXIT
bundle="$work/bundle"
export HOME="$work/home"
export BIOFEEDBACK_INSTALL_DIR="$HOME/.local/opt/biofeedback"
desktop="$HOME/.local/share/applications/biofeedback.desktop"
mkdir -p -- "$bundle" "$desktop"
cp -- "$root"/packaging/linux/{install.sh,run.sh,uninstall.sh,biofeedback.desktop.in} "$bundle/"
printf '%s\n' 'Synthetic program, not executed' > "$bundle/biofeedback"
printf '%s\n' 'Existing synthetic data' > "$desktop/marker"
if LC_ALL=C bash "$bundle/install.sh" > "$work/failure.out" 2> "$work/failure.err"; then
  echo 'Installer reported success without a writable shortcut file' >&2
  exit 1
fi
grep -Fq -- "$desktop" "$work/failure.err"
if grep -Fq 'Zainstalowano Biofeedback' "$work/failure.out"; then exit 1; fi
grep -Fxq 'Existing synthetic data' "$desktop/marker"
cmp -- "$bundle/biofeedback" "$BIOFEEDBACK_INSTALL_DIR/biofeedback"
mv -- "$desktop" "$work/saved-directory"
LC_ALL=C bash "$bundle/install.sh" > "$work/success.out"
test -f "$desktop"
grep -Fq -- "$BIOFEEDBACK_INSTALL_DIR/run.sh" "$desktop"
grep -Fxq 'Existing synthetic data' "$work/saved-directory/marker"
grep -Fq 'Zainstalowano Biofeedback' "$work/success.out"
