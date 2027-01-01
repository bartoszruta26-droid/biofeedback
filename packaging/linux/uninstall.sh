#!/usr/bin/env bash
# Loading the script into a shell is not a request to uninstall.
if [[ ${BASH_SOURCE[0]} != "$0" ]]; then
  printf '%s\n' 'Biofeedback: uruchom uninstall.sh jako polecenie, nie przez source.' >&2
  return 2
fi
set -euo pipefail

usage='Użycie: uninstall.sh [-h|--help]'
if (( $# > 0 )); then
  if (( $# == 1 )) && [[ "$1" == "-h" || "$1" == "--help" ]]; then
    printf '%s\n' "$usage" 'Bez argumentów usuwa pliki aplikacji i skrót. Domyślnie zachowuje dane.'
    printf '%s\n' 'BIOFEEDBACK_REMOVE_DATA=1 wymaga osobnego potwierdzenia usunięcia danych.'
    exit 0
  fi
  printf '%s\n' 'Nieobsługiwane argumenty; niczego nie usunięto.' "$usage" >&2
  exit 2
fi

INSTALL_DIR="${BIOFEEDBACK_INSTALL_DIR:-$HOME/.local/opt/biofeedback}"
APP_DIR="$HOME/.local/share/applications"
DESKTOP_FILE="$APP_DIR/biofeedback.desktop"
DATA_DIR="${BIOFEEDBACK_DATA_DIR:-$HOME/.local/share/biofeedback/data}"

resolve_parent() {
  local target="$1"
  local parent
  parent="$(dirname -- "$target")"
  mkdir -p -- "$parent"
  (cd -- "$parent" && printf '%s/%s\n' "$PWD" "$(basename -- "$target")")
}

safe_remove_target() {
  local target="$1"
  local canonical
  canonical="$(resolve_parent "$target")"

  case "$canonical" in
    "$HOME/.local/opt/biofeedback"|"$HOME/.local/opt/biofeedback/"*)
      ;;
    *)
      printf 'Odmowa usunięcia ścieżki spoza katalogu instalacji: %s\n' "$canonical" >&2
      return 1
      ;;
  esac

  if [[ -L "$target" ]]; then
    printf 'Odmowa usuwania dowiązania symbolicznego: %s\n' "$target" >&2
    return 1
  fi
}

case "$INSTALL_DIR" in
  ""|"/"|"$HOME"|"$HOME/.local"|"$HOME/.local/opt")
    printf 'Odmowa usunięcia niebezpiecznej ścieżki instalacji: %s\n' "$INSTALL_DIR" >&2
    exit 1
    ;;
esac

safe_remove_target "$INSTALL_DIR"
if [[ -e "$INSTALL_DIR" ]]; then
  if rm -rf -- "$INSTALL_DIR"; then
    :
  else
    removal_status=$?
    printf 'Nie udało się usunąć całego katalogu aplikacji (kod %s). Część plików mogła już zostać usunięta; skrótu i danych nie zmieniono.\n' "$removal_status" >&2
    exit "$removal_status"
  fi
fi

case "$DESKTOP_FILE" in
  "$HOME/.local/share/applications/biofeedback.desktop")
    if rm -f -- "$DESKTOP_FILE"; then
      :
    else
      shortcut_status=$?
      printf 'Katalogu aplikacji już nie ma, ale nie udało się usunąć skrótu Biofeedback (kod %s). Danych nie zmieniono.\n' "$shortcut_status" >&2
      exit "$shortcut_status"
    fi
    ;;
  *) printf 'Odmowa usunięcia nieoczekiwanej ścieżki skrótu.\n' >&2; exit 1 ;;
esac

if [[ "${BIOFEEDBACK_REMOVE_DATA:-0}" == "1" ]]; then
  if [[ -L "$DATA_DIR" ]]; then
    printf 'Dane nie zostały usunięte: katalog danych jest dowiązaniem symbolicznym.\n' >&2
    exit 1
  fi
  if [[ ! -d "$DATA_DIR" ]]; then
    printf 'Dane nie zostały usunięte: katalog danych nie istnieje.\n' >&2
    exit 1
  fi
  canonical_data="$(cd -- "$DATA_DIR" && pwd -P)"
  canonical_allowed="$(mkdir -p -- "$HOME/.local/share/biofeedback" && cd -- "$HOME/.local/share/biofeedback" && pwd -P)/data"
  if [[ "$canonical_data" != "$canonical_allowed" ]]; then
    printf 'Odmowa usunięcia danych spoza katalogu aplikacji: %s\n' "$canonical_data" >&2
    exit 1
  fi
  printf 'Usunąć trwale dane Biofeedback z %s? Wpisz dokładnie USUŃ DANE POMIAROWE: ' "$canonical_data"
  if ! IFS= read -r confirmation; then
    printf '\nAnulowano usuwanie danych.\n' >&2
    exit 1
  fi
  if [[ "$confirmation" != "USUŃ DANE POMIAROWE" ]]; then
    printf 'Anulowano usuwanie danych.\n'
    exit 1
  fi
  if rm -rf -- "$canonical_data"; then
    :
  else
    removal_status=$?
    printf '\nNie udało się usunąć całego katalogu danych (kod %s). Część plików mogła już zostać usunięta.\n' "$removal_status" >&2
    exit "$removal_status"
  fi
  printf '\nUsunięto pliki aplikacji i dane Biofeedback.\n'
  exit 0
fi

printf 'Usunięto pliki aplikacji. Dane pacjentów pozostawiono bez zmian.\n'
