# Wykres Qt: co potwierdza próba offscreen

W [konfiguracji CMake](../../CMakeLists.txt) test `graph_widget_regression` ma ustawione `QT_QPA_PLATFORM=offscreen`. W osobnej sesji QA, po zbudowaniu odpowiedniego celu, można uruchomić `ctest --test-dir <katalog-budowania> -R '^graph_widget_regression$' --output-on-failure`. W raporcie zapisz SHA, wersję Qt, wybrany test i jego rzeczywisty wynik. Pusta lista, brak zbudowanego celu i nieudana inicjalizacja Qt nie są zaliczeniem.

W [próbie etykiet wykresu](../../tests/graph_widget_regression.cpp) kod rysuje do obrazu o rozmiarze widgetu przy długim tytule i próbce na brzegu zakresu. Sprawdza m.in. nieprzezroczysty piksel tła oraz to, że rysowanie nie zmieniło rewizji, liczby próbek ani wartości. Nie porównuje obrazu z wzorcem, nie mierzy położenia liter i nie sprawdza, czy etykiety pozostają czytelne przy konkretnej skali ekranu.

Jeżeli zmiana dotyczy czytelności, oddzielnie sprawdź w lokalnym oknie Qt długi tytuł i etykiety przy brzegu wykresu na syntetycznych próbkach. Zapisz rozmiar okna, skalę i wynik. Bez tej próby odnotuj „czytelność w oknie: nie sprawdzono”, nawet jeśli CTest przeszedł. Nie używaj fizycznego sprzętu ani rzeczywistych archiwów. Ta instrukcja nie jest wynikiem uruchomienia CTest.
