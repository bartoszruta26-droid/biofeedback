#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Keep the caller alive and unchanged after accidentally sourcing the launcher.
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd -P)"
work="$(mktemp -d)"
trap 'rm -rf -- "$work"' EXIT
mkdir -p "$work/bundle" "$work/caller"
cp "$root/packaging/linux/run.sh" "$work/bundle/run.sh"
cat > "$work/bundle/biofeedback" <<'STUB'
#!/usr/bin/env bash
printf 'fixture started\n'
STUB
chmod 700 "$work/bundle/biofeedback"
(
  cd -- "$work/caller"
  export LC_ALL=C
  bash -c '
    set +e +u
    set +o pipefail
    status=0
    source "$1" || status=$?
    [[ "$status" == 2 && "$PWD" == "$2" ]] || exit 90
    [[ "$-" != *e* && "$-" != *u* ]] || exit 91
    if shopt -qo pipefail; then exit 92; fi
    printf "caller still running\n"
  ' fixture "$work/bundle/run.sh" "$work/caller" >"$work/out" 2>"$work/err"
  printf 'caller still running\n' | cmp - "$work/out"
  printf '%s\n' 'Biofeedback: uruchom run.sh jako polecenie, nie przez source.' | cmp - "$work/err"

  bash "$work/bundle/run.sh" >"$work/out" 2>"$work/err"
  printf 'fixture started\n' | cmp - "$work/out"
  test ! -s "$work/err"
)
echo 'Sourced and executed launcher modes both behaved as intended.'
