# Desktop: upewnij się, że testujesz kompilację z GUI

Zaliczenie zestawu testów rdzenia nie potwierdza, że w danym katalogu budowania jest dostępne i zbudowane Desktop Qt. Domyślna konfiguracja może działać bez kompletu wymaganych składników graficznych Qt. Aby brak GUI zatrzymał konfigurację, przy lokalnym odbiorze Desktop użyj osobnego katalogu:

```sh
cmake -S . -B build-desktop-check -DCMAKE_BUILD_TYPE=Debug -DBIOFEEDBACK_REQUIRE_GUI=ON
cmake --build build-desktop-check
ctest --test-dir build-desktop-check --output-on-failure --timeout 120
```

- Jeśli konfiguracja zgłasza brak składnika Qt, nie traktuj wcześniejszego wyniku CTest z innego katalogu jako testu GUI.
- Jeśli konfiguracja przejdzie, ale kompilacja się nie uda, zanotuj błąd kompilacji, nie wynik wykonania testów. W raporcie dopisz SHA, typ kompilacji, katalog i faktycznie wybrane testy.
- Zaliczenie automatycznych prób Qt nie potwierdza ręcznego odbioru klawiatury, renderowania ani obsługi urządzenia. Te próby mają własne wyniki.

Konfigurację potwierdzają [CMakeLists.txt](../../CMakeLists.txt) oraz [CI Desktop](../../.github/workflows/desktop-gui-build.yml), które używa `BIOFEEDBACK_REQUIRE_GUI=ON` w Release i Debug. Powyższych poleceń nie uruchamiano przy przygotowaniu tej instrukcji.
