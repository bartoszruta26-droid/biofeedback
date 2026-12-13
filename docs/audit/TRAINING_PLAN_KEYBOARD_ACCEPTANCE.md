# Trening: klawiaturowa edycja fikcyjnego planu

Wykonaj próbę w testowym profilu Qt Desktop, bez czujnika, kartoteki ani
uruchamiania treningu. Sprawdzasz edytor planu, a nie przebieg ćwiczeń.

1. W karcie **Trening** przejdź klawiszem **Tab** do przycisku **Dodaj**.
   Sprawdź widoczność fokusu. Czytnik powinien przekazać nazwę
   **Dodaj ćwiczenie do planu**. Dodaj trzy pozycje, każdorazowo ustawiając
   inną wartość pola **Odpoczynek [s]** przed naciśnięciem spacji na
   przycisku **Dodaj**. Dzięki temu odróżnisz zapisane pozycje.
2. Wybierz środkową pozycję z listy klawiaturą. Zapisz nazwy i wartości
   odpoczynku widoczne przy każdej pozycji. Przejdź Tabem do przycisku
   **Usuń**, sprawdź fokus i nazwę **Usuń wybrane ćwiczenie z planu**,
   a następnie naciśnij spację.
3. Na liście powinny pozostać dwie pozycje w tej samej kolejności. Porównaj
   **Odpoczynek [s]** z zapisaną wartością pozycji wskazanej teraz na liście.
   Pole nie może nadal pokazywać wartości usuniętej pozycji, nawet jeśli
   jej następnik widnieje pod tym samym numerem wiersza.
4. Usuń pozostałe fikcyjne pozycje. Przy pustej liście nie powinno być
   ćwiczenia do usunięcia; nie traktuj widocznych wartości pól edytora
   jako dowodu istnienia pozycji w planie.

Zapisz system, wersję Qt, czytnik i wynik kroków oddzielnie. [Kod karty Trening](../../src/tab/TrainingTab.cpp)
odświeża pola z bieżącego zaznaczenia także po usunięciu wiersza.
[Test widżetu](../../tests/training_tab_process_restart_regression.cpp)
sprawdza m.in. nazwy dostępności. Nie zastępuje próby fokusu i odczytu nazw
w rzeczywistym oknie.
