# Odbiór pakietu Biofeedback dla Raspberry Pi: ARM64 i Debian Trixie

W przebiegu **Raspberry Pi ARM64 Debian Trixie package** szukaj artefaktu `biofeedback-raspberry-pi-arm64-trixie-deb` z interesującego Cię SHA. To osobny pakiet od DEB i archiwum x86_64 z przebiegu Desktop Linux.

- Workflow sprawdza **arm64** w menedżerze pakietów, **aarch64** w systemie i nazwę wydania **trixie**. Następnie buduje i uruchamia zarejestrowane regresje w Release i Debug. Pakiet jest składany z katalogu Release.
- Kontrola pakietu sprawdza pole `Architecture` oraz obecność programu w `/usr/bin/biofeedback`. Możesz powtórzyć odczyt pakietu przez `dpkg-deb -f plik.deb Architecture` bez instalacji.
- Przed użyciem na Raspberry Pi sprawdź architekturę **zainstalowanego systemu**, nie tylko model płytki: `dpkg --print-architecture` ma zwrócić `arm64`, a `/etc/os-release` ma wskazać Trixie. Dla innego wydania lub 32-bitowego systemu nie traktuj tego pakietu jako zweryfikowanego.

W raporcie rozdziel wynik CI od instalacji i uruchomienia na konkretnej płytce. Ani zielone CTest, ani kontrola architektury pliku nie potwierdzają uruchomienia okna Qt, połączenia z urządzeniem ani pomiaru. [Definicja przebiegu ARM64](../../.github/workflows/raspberry-pi-trixie-arm64.yml). Nie kompilowano, nie instalowano i nie łączono się ze sprzętem w trakcie przygotowania tej instrukcji.
