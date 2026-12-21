# Odbiór pakietu DEB: deklaracja a nagłówek programu

Pole `Architecture` opisuje pakiet, ale nie potwierdza architektury pliku
`usr/bin/biofeedback`. Na Linuksie można zweryfikować oba osobno, bez
`sudo`, instalowania i uruchamiania programu.

Uruchom poniższy blok w osobnym Bashu z katalogu repozytorium po ustawieniu
`deb` na ścieżkę do zaufanego, wcześniej pobranego pakietu oraz `arch` na
`amd64` lub `arm64`. Potrzebne są Python 3, `dpkg-deb`, GNU `tar`,
`awk` i binutils `readelf`. Sprawdzenie dotyczy jednego pliku i nie
zastępuje potwierdzenia pochodzenia paczki.

```bash
set -euo pipefail
export LC_ALL=C
: "${deb:?Podaj ścieżkę do pobranego pliku DEB}"
case "${arch:-}" in
  amd64) machine='Advanced Micro Devices X86-64' ;;
  arm64) machine='AArch64' ;;
  *) printf 'Oczekiwana architektura: amd64 lub arm64.\n' >&2; exit 2 ;;
esac
python3 tests/linux_deb_desktop_acceptance.py "$deb" --arch "$arch"
work="$(mktemp -d)"
trap 'rm -rf -- "$work"' EXIT
dpkg-deb --fsys-tarfile "$deb" > "$work/data.tar"
tar -tf "$work/data.tar" > "$work/members"
member="$(awk '/^(\.\/)?usr\/bin\/biofeedback$/ { print; hits++ } END { if (hits != 1) exit 1 }' "$work/members")"
tar -xOf "$work/data.tar" "$member" > "$work/biofeedback"
readelf -h "$work/biofeedback" > "$work/header"
awk -v machine="$machine" '
  /^[[:space:]]*Class:/ { elf64 = ($2 == "ELF64") }
  /^[[:space:]]*Data:/ { little = ($0 ~ /little endian$/) }
  /^[[:space:]]*Machine:/ {
    sub(/^[[:space:]]*Machine:[[:space:]]*/, "")
    same = ($0 == machine)
  }
  END { if (!(elf64 && little && same)) exit 1 }
' "$work/header" || { printf 'Nagłówek ELF nie zgadza się z oczekiwaniem: %s.\n' "$arch" >&2; exit 1; }
printf 'Nagłówek ELF64 zgodny z deklaracją %s. Programu nie uruchomiono.\n' "$arch"
```

[Dotychczasowy weryfikator](../../tests/linux_deb_desktop_acceptance.py)
sprawdza metadane DEB oraz układ pulpitu. Następne kroki odczytują nagłówek
jednego pliku z archiwum. Sukces znaczy tylko, że klasa ELF64, kolejność
bajtów i kod architektury pasują do deklaracji. Nie potwierdza zgodności
bibliotek, ABI, uruchomienia ani żadnej funkcji aplikacji.

21 grudnia 2026 wykonano cztery lokalne próby na fikcyjnych paczkach:
dwa zgodne nagłówki ELF64 (amd64 i ARM64), ARM64 pod niezgodną deklaracją
amd64 oraz niepusty plik tekstowy zamiast ELF. Dwie zgodne próbki przeszły;
dwie pozostałe zostały odrzucone. Próbki nie zawierały działającego
programu. Nie pobierano ani nie badano paczki wydania.
