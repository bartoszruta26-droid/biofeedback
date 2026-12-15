#!/usr/bin/env bash
set -euo pipefail
script=${BASH_SOURCE[0]}
case "$script" in
  */*) script_dir=${script%/*}; script_dir=${script_dir:-/} ;;
  *) script_dir=. ;;
esac
CDPATH= cd -- "$script_dir"
exec ./biofeedback "$@"
