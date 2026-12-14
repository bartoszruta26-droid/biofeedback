# Konspekty: anulowanie eksportu wykresu do CSV

Scenariusz odbioru w lokalnym profilu testowym. Użyj wyłącznie fikcyjnego
przebiegu w testowej instancji, bez sprzętu, kartotek i rzeczywistych plików.
Jeśli nie masz jak podać fikcyjnej serii bez sprzętu, oznacz odpowiednie
kroki jako niewykonane.

1. Przy pustym wykresie sprawdź stan polecenia eksportu. Jeśli da się je
   wywołać, oczekuj informacji o braku próbek, bez okna zapisu.
2. Przygotuj kilka fikcyjnych punktów w wykresie. Otwórz okno **Eksportuj
   próbki biofeedback** i anuluj. Sprawdź, czy w wybranym pustym katalogu
   testowym nie powstał plik CSV oraz czy nie było komunikatu sukcesu.
   Anulowanie nie powinno zmieniać widocznego przebiegu.
3. Powtórz z nową nazwą pliku i potwierdź zapis. Oczekuj komunikatu z liczbą
   próbek i pliku z nagłówkiem `timestamp_iso8601;force_n`. Liczba wierszy
   danych ma odpowiadać liczbie próbek w komunikacie, bez wiersza nagłówka.
   Zachowaj osobne wyniki dla anulowania i udanego zapisu.

[Kod eksportu wykresu](../../src/tab/OutlineTab.cpp) pobiera kopię danych
przed wyświetleniem okna zapisu i otwiera plik dopiero po wybraniu nazwy.
Powyższy scenariusz sprawdzono z kodem, ale nie wykonano go w Qt.
