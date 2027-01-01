# CTest: upewnij się, że wybrano właściwy test

Użyj katalogu istniejącej kompilacji odpowiadającej badanemu commitowi.
Przykład dla testu menu karty **Diagnostyka** Desktop, w katalogu
repozytorium:

```sh
(cd build && ctest -N -R '^debug_tab_menu_regression$')
```

Opcja `-N` tylko pokazuje wybrane testy. W tym przykładzie oczekuj
jednego testu o dokładnej nazwie `debug_tab_menu_regression`. Wynik
`Total Tests: 0` oznacza, że filtr niczego nie wybrał, a nie że test
przeszedł. Sprawdź nazwę, katalog oraz to, czy konfiguracja kompilacji
obejmuje testy Desktop. Jeżeli narzędzie nie może znaleźć pliku
wykonywalnego, również nie masz wyniku próby.

Jeśli właściwy test istnieje i ma plik wykonywalny, uruchom go osobno:

```sh
(cd build && ctest -R '^debug_tab_menu_regression$' --output-on-failure)
```

W raporcie zapisz nazwę, wynik i SHA badanej kompilacji. Zaliczenie w trybie
`offscreen` nie zastępuje ręcznej próby klawiatury na rzeczywistym ekranie.

Podstawa: [CTest w dokumentacji Kitware](https://github.com/kitware/cmake/blob/v3.18.6/Help/manual/ctest.1.rst),
[rejestracja testu](../../CMakeLists.txt) i [strategia odbioru](GUI_TEST_STRATEGY.md).
Polecenia porównano ze źródłami; w tym przebiegu nie uruchomiono CTest.
