# CTest: potwierdź, że filtr wybrał właściwy test

Komunikat o braku błędów nie potwierdza wykonania testu. Przy literówce w `-R` lub sprawdzaniu innego katalogu niż katalog kompilacji CTest może nie wybrać żadnego testu.

Po udanej kompilacji Desktop w katalogu `build-desktop-check` sprawdź nazwę i wybór przed weryfikacją jednej regresji:

```sh
cd build-desktop-check
ctest -N -R '^debug_tab_menu_regression$'
ctest -R '^debug_tab_menu_regression$' --output-on-failure --timeout 120
```

- Pierwsze polecenie tylko wyświetla wybór. Jeśli nie widać dokładnie oczekiwanego testu albo jego pliku wykonywalnego nie znaleziono, nie uznawaj próby za zaliczoną. Sprawdź nazwę w [CMakeLists.txt](../../CMakeLists.txt) oraz konfigurację i kompilację tego samego katalogu.
- W raporcie po drugim poleceniu zapisz nazwę i wynik faktycznie wykonanego testu. „Zero testów”, pominięcie albo „Not Run” to brak wyniku, nie `Passed`.
- W CTest 3.26 lub nowszym do polecenia uruchamiającego można dodać `--no-tests=error`, aby pusty wybór zwracał błąd. W starszej wersji sprawdź listę i wynik jawnie.

[Dokumentacja CTest](https://cmake.org/cmake/help/latest/manual/ctest.1.html) opisuje `-R`, `-N` i obsługę pustego wyboru. Nazwę zweryfikowano w źródle Biofeedbacku; tego scenariusza nie uruchamiano w CTest podczas przygotowania instrukcji.
