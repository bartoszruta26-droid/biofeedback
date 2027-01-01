#!/usr/bin/env bash
# Loading the script into a shell is not a request to install.
if [[ ${BASH_SOURCE[0]} != "$0" ]]; then
  printf '%s\n' 'Biofeedback: uruchom install.sh jako polecenie, nie przez source.' >&2
  return 2
fi
set -euo pipefail
if (( $# > 0 )); then
  usage='Uzycie: bash install.sh [-h|--help]'
  if (( $# == 1 )) && [[ "$1" == "-h" || "$1" == "--help" ]]; then
    printf '%s\n' "$usage"
    printf '%s\n' 'Uruchom bez argumentow, aby skopiowac pakiet do lokalnego katalogu Biofeedback.'
    exit 0
  fi
  printf '%s\n' "$usage" >&2
  exit 2
fi
BUNDLE_DIR="$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)"
INSTALL_DIR="${BIOFEEDBACK_INSTALL_DIR:-$HOME/.local/opt/biofeedback}"
APP_DIR="$HOME/.local/share/applications"
DESKTOP_FILE="$APP_DIR/biofeedback.desktop"

case "$INSTALL_DIR" in
  ""|"/"|"$HOME"|"$HOME/.local"|"$HOME/.local/opt")
    printf 'Niebezpieczna ścieżka instalacji: %s\\n' "$INSTALL_DIR" >&2
    exit 1
    ;;
esac
case "$INSTALL_DIR" in
  "$HOME/.local/opt/biofeedback"|"$HOME/.local/opt/biofeedback/"*) ;;
  *)
    printf 'Instalator może zapisywać wyłącznie w katalogu użytkownika Biofeedback.\\n' >&2
    exit 1
    ;;
esac
if [[ -L "$INSTALL_DIR" ]]; then
  printf 'Odmowa użycia dowiązania symbolicznego jako katalogu instalacji.\\n' >&2
  exit 1
fi
for required in biofeedback run.sh uninstall.sh biofeedback.desktop.in; do
  if [[ ! -f "$BUNDLE_DIR/$required" || ! -r "$BUNDLE_DIR/$required" ]]; then
    printf 'Niekompletny pakiet Biofeedback: brak czytelnego pliku %s.\n' "$required" >&2
    exit 1
  fi
done
mkdir -p -- "$INSTALL_DIR" "$APP_DIR"
INSTALL_DIR="$(cd -- "$INSTALL_DIR" && pwd -P)"
cp -a -- "$BUNDLE_DIR/." "$INSTALL_DIR/" || {
  copy_status=$?
  printf 'Nie ukończono kopiowania pakietu Biofeedback. Instalacja może być niepełna. Skrót nie został zaktualizowany.\n' >&2
  exit "$copy_status"
}
chmod +x -- "$INSTALL_DIR/run.sh" "$INSTALL_DIR/uninstall.sh" || {
  launcher_setup_status=$?
  printf 'Skopiowano pakiet, ale nie ukończono przygotowania launcherów (kod %s). Skrót nie został zaktualizowany.\n' "$launcher_setup_status" >&2
  exit "$launcher_setup_status"
}

escaped_install_dir="$(printf '%s' "$INSTALL_DIR" | sed 's/[&|]/\\&/g')"
sed "s|@INSTALL_DIR@|$escaped_install_dir|g" "$BUNDLE_DIR/biofeedback.desktop.in" > "$DESKTOP_FILE"

if ! id -nG "${USER:-$(id -un)}" | tr ' ' '\n' | grep -qx dialout; then
  printf '\\nUżytkownik nie należy do grupy dialout. Dostęp do USB wymaga dodania do grupy:\\n'
  printf '  sudo usermod -aG dialout %q\\n' "${USER:-$(id -un)}"
  printf 'Następnie wyloguj się i zaloguj ponownie.\\n'
fi

printf '\\nZainstalowano Biofeedback w: %s\\n' "$INSTALL_DIR"
printf 'Dane użytkownika i pacjentów nie są nadpisywane przez instalator.\\n'
