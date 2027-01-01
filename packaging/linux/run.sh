#!/usr/bin/env bash
# Do not change the caller's options or replace its process if sourced.
if [[ ${BASH_SOURCE[0]} != "$0" ]]; then
  printf '%s\n' 'Biofeedback: uruchom run.sh jako polecenie, nie przez source.' >&2
  return 2
fi
set -euo pipefail
script=${BASH_SOURCE[0]}
if [[ -L "$script" ]]; then
  # A shortcut may live outside the bundle. Keep the referenced script's directory.
  if ! IFS= read -r -d '' script < <(readlink -ez -- "$script"); then
    printf '%s\n' 'Biofeedback: nie można odnaleźć pliku launchera wskazanego przez dowiązanie.' >&2
    exit 127
  fi
fi
case "$script" in
  */*) script_dir=${script%/*}; script_dir=${script_dir:-/} ;;
  *) script_dir=. ;;
esac
CDPATH= cd -P -- "$script_dir"
if [[ ! -e ./biofeedback ]]; then
  printf '%s\n' 'Biofeedback: nie znaleziono programu w katalogu pakietu.' >&2
  exit 127
fi
if [[ ! -f ./biofeedback || ! -x ./biofeedback ]]; then
  printf '%s\n' 'Biofeedback: programu w katalogu pakietu nie można uruchomić.' >&2
  exit 126
fi
# A regular executable may still fail to start (for example, its loader is absent).
shopt -s execfail
exec ./biofeedback "$@" || {
  launch_status=$?
  printf '%s\n' 'Biofeedback: programu w katalogu pakietu nie można uruchomić.' >&2
  exit "$launch_status"
}
