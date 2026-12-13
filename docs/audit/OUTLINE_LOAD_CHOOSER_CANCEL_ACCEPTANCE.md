# Konspekty: próba anulowania wczytania pliku klawiaturą

Otwórz **Konspekty** w pustym profilu testowym. Nie uruchamiaj sesji,
nie podłączaj czujnika i nie korzystaj z rzeczywistych danych.

1. W zakładce ustawień **Konspekt** zanotuj bieżącą pozycję listy,
   także gdy lista jest pusta. Przejdź Tabem do **Wczytaj…** i otwórz
   okno klawiaturą.
2. Sprawdź nagłówek **Wczytaj Konspekt** i filtr plików JSON. Nie wybieraj
   pliku. Zamknij okno przez Esc albo przyciskiem **Anuluj**.
3. Sprawdź, czy dotychczasowa pozycja listy nie zmieniła się i czy nie
   pojawił się wynik importu. Zapisz rzeczywiste miejsce fokusu.
   Wróć klawiaturą do **Wczytaj…** i sprawdź, czy można ponownie otworzyć
   okno bez przechodzenia do innej karty.

[Źródło](../../src/tab/OutlineTab.cpp) wywołuje importer tylko po wyborze
niepustej ścieżki. Nie wykonano próby klawiaturą w działającym Qt.
