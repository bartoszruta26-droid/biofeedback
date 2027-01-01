# Odbiór pakietu ARM64: suma kontrolna po pobraniu

W artefakcie `biofeedback-raspberry-pi-arm64-trixie-deb` z przebiegu **Raspberry Pi ARM64 Debian Trixie package** pobierz plik DEB i `SHA256SUMS` z tego samego przebiegu. Zapisz SHA commitu osobno: identyfikuje kod, a suma w pliku dotyczy zawartości wynikowego pakietu.

Jeżeli po rozpakowaniu oba pliki leżą obok siebie, wykonaj w ich katalogu:

```sh
expected=$(awk '$2 == "dist/biofeedback-raspberry-pi-arm64-trixie.deb" {print $1}' SHA256SUMS)
actual=$(sha256sum -- biofeedback-raspberry-pi-arm64-trixie.deb) &&
test -n "$expected" &&
test "$expected" = "${actual%% *}"
```

Oczekiwany jest kod wyjścia 0. Manifest zapisuje ścieżkę z prefiksem `dist/`, więc polecenie porównuje sumę po nazwie wpisu bez założenia, że po pobraniu dalej istnieje katalog `dist/`. Przy braku wpisu lub różnicy nie raportuj zaliczenia: sprawdź nazwę artefaktu, przebieg i wybór pliku, a w razie potrzeby pobierz oba pliki ponownie.

Zgodność sprawdza pakiet względem manifestu z tego samego przebiegu. Nie jest podpisem ani dowodem instalacji czy uruchomienia na Raspberry Pi. [Definicja przebiegu](../../.github/workflows/raspberry-pi-trixie-arm64.yml). Polecenie sprawdzono na fikcyjnych plikach, bez pobierania lub instalowania pakietu aplikacji.
