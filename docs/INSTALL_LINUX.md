# 🐧 Instalacja Biofeedback w systemie Linux

> 📘 Dokumentacja projektu • Język: polski • Nazwy techniczne, identyfikatory API i symbole kodu pozostają oryginalne.

## Obsługiwane środowisko

Przed pobraniem sprawdź architekturę **systemu**, nie tylko procesora, i wersję dystrybucji:

```sh
dpkg --print-architecture
( . /etc/os-release; printf '%s\n' "${PRETTY_NAME:-$VERSION_CODENAME}" )
```

| System, na którym chcesz uruchomić Biofeedback | Co pobrać z zakończonego sukcesem przebiegu CI |
| --- | --- |
| Ubuntu 22.04, `amd64` (Intel/AMD) | `biofeedback-linux-deb` z [Linux desktop GUI build](../.github/workflows/desktop-gui-build.yml); w środku jest plik `.deb`. |
| Ubuntu 22.04, `amd64`, bez instalacji systemowej | `biofeedback-linux-x86_64-ubuntu22.04` z tego samego przebiegu; w środku jest `biofeedback-linux-x86_64-ubuntu22.04.tar.gz`. |
| Debian 13 (Trixie), `arm64` (Raspberry Pi) | `biofeedback-raspberry-pi-arm64-trixie.deb` wraz z `SHA256SUMS` z [Raspberry Pi ARM64 Debian Trixie package](../.github/workflows/raspberry-pi-trixie-arm64.yml). |

Dla Raspberry Pi użyj [instrukcji sprawdzenia sumy i architektury](../README.md#-raspberry-pi--instalacja-i-pakiet-deb). Nie używaj paczki `amd64` ani paczki dla Trixie na Raspberry Pi z systemem `armhf` lub wcześniejszym wydaniem Debiana. Dla innych konfiguracji zgodność gotowego pakietu nie jest potwierdzona.

## Instalacja gotowego pakietu

Po pobraniu artefaktu ZIP rozpakuj go do osobnego katalogu. Zanim użyjesz APT, sprawdź architekturę konkretnego pliku:

```sh
dpkg-deb -f ./biofeedback_1.0.0_amd64.deb Architecture
```

Przykład dotyczy `amd64`. W obu poleceniach podstaw faktyczną nazwę rozpakowanego pliku. Zainstaluj pakiet tylko wtedy, gdy architektura pliku zgadza się z wynikiem `dpkg --print-architecture`, i zostały spełnione wymagania systemu z tabeli:

    sudo apt install ./biofeedback_1.0.0_amd64.deb

Przy pierwszym uruchomieniu aplikacja poprosi o utworzenie konta administratora. Wymagane jest hasło o długości co najmniej 12 znaków; repozytorium i pakiet nie zawierają domyślnego konta ani wspólnego hasła.

Konfiguracja i baza kont są przechowywane w katalogu XDG użytkownika, a dane pacjentów w katalogu danych aplikacji użytkownika. Nie są zapisywane w katalogu instalacyjnym /usr/share.

Uruchomienie aplikacji graficznej:

    biofeedback

W menu środowiska graficznego pojawi się pozycja Biofeedback. Pakiet instaluje również ikonę SVG i program terminalowy biofeedback_tui, jeżeli został zbudowany z obsługą ncurses.

## Sprawdzenie przenośnego archiwum z CI

Archiwum `.tar.gz` z przebiegu **Linux desktop GUI build** to osobny
wariant, nie plik DEB. Pobierz artefakt z zaufanego przebiegu dla
wybranego commitu. Jeśli pobrany artefakt jest opakowany w ZIP, wypakuj
zewnętrzny ZIP do pustego katalogu, ale nie rozpakowuj samego `.tar.gz`.

Z lokalnej kopii repozytorium dla tego commitu uruchom, podając faktyczną
ścieżkę do pobranego archiwum:

    python3 tests/linux_bundle_acceptance.py "/ścieżka/do/biofeedback-linux-x86_64-ubuntu22.04.tar.gz"

Kod 0 potwierdza wymagane pliki, katalogi i uprawnienia uruchamiania.
Kod 1 oznacza, że archiwum jest nieczytelne lub nie spełnia tych wymagań.
Narzędzie niczego nie wypakowuje ani nie uruchamia. Nie potwierdza
pochodzenia samych bajtów, bibliotek systemowych, instalacji ani pomiarów.
Pakiet DEB nie jest wejściem tego narzędzia.

## Budowanie ze źródeł

Zależności kompilacyjne:

    sudo apt update
    sudo apt install build-essential cmake pkg-config git \
      qtbase5-dev qtbase5-dev-tools libqt5charts5-dev \
      libserialport-dev nlohmann-json3-dev libssl-dev libncurses-dev

Konfiguracja, kompilacja i testy:

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --parallel 2
    ctest --test-dir build --output-on-failure

Utworzenie pakietu DEB:

    cpack --config build/CPackConfig.cmake -G DEB -B dist

Instalacja:

    sudo apt install ./dist/biofeedback_*.deb

## Dostęp do urządzenia

Dla portów szeregowych użytkownik zwykle musi należeć do grupy dialout:

    sudo usermod -aG dialout "$USER"

Po zmianie grupy należy wylogować się i zalogować ponownie. Port można sprawdzić poleceniem:

    ls -l /dev/ttyACM* /dev/ttyUSB* 2>/dev/null

## Ważne przed pomiarem

- Wybierz właściwy port urządzenia w aplikacji.
- Sprawdź, czy firmware raportuje skalibrowaną masę równoważną w gramach.
- Wykonaj zerowanie i kalibrację na znanym obciążeniu.
- Zweryfikuj wskazania względem wzorca; konwersja do niutonów zakłada poprawną kalibrację masy.
- Testy CI nie zastępują odbioru fizycznego czujnika, kontroli liniowości, powtarzalności i dryftu.

Dane syntetyczne służą do testowania algorytmów i nie mogą być przedstawiane jako rzeczywiste wyniki pacjenta.
