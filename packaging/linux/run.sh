#!/usr/bin/env bash
set -euo pipefail
script=${BASH_SOURCE[0]}
case "$script" in
  */*) script_dir=${script%/*}; script_dir=${script_dir:-/} ;;
  *) script_dir=. ;;
esac
CDPATH= cd -- "$script_dir"
if [[ ! -e ./biofeedback ]]; then
  printf '%s\n' 'Biofeedback: nie znaleziono programu w katalogu pakietu.' >&2
  exit 127
fi
if [[ ! -f ./biofeedback || ! -x ./biofeedback ]]; then
  printf '%s\n' 'Biofeedback: programu w katalogu pakietu nie można uruchomić.' >&2
  exit 126
fi
exec ./biofeedback "$@"
