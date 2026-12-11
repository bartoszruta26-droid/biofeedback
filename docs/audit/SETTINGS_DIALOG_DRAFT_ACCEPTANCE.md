# Ustawienia programu: ponowne otwarcie nie kasuje edycji

Scenariusz odbioru Qt Desktop. Użyj profilu testowego, bez sprzętu i
danych rzeczywistych. Próba dotyczy wyłącznie ustawień wyglądu i nawigacji.

1. Otwórz **Aplikacja → Ustawienia programu**. Zanotuj wybrane wartości
   **Rozmiar menu i kart** i **Motyw menu i pulpitu**. Zmień oba pola,
   ale nie klikaj **Zastosuj**.
2. Wróć do głównego okna bez zamykania ustawień i ponownie wybierz
   **Ustawienia programu**. Powinno uaktywnić się to samo okno, a oba
   niezapisane wybory mają w nim pozostać. Wygląd głównego okna nie
   powinien się jeszcze zmienić.
3. Zamknij okno ustawień jego przyciskiem zamknięcia w ramce, bez
   wybierania **Zastosuj**. Otwórz ustawienia ponownie: oba pola powinny
   pokazać wartości wyjściowe. Zanotuj osobno wynik ponownego wywołania
   i wynik zamknięcia okna; nie zastępuj obu prób testem przycisku
   **Anuluj**.

[Kod okna](../../src/gui/MainWindow.cpp) podnosi już widoczny dialog, zanim
mógłby przeładować jego pola. Odczyt ustawień przy nowym otwarciu jest
osobną ścieżką, a zapis preferencji wyglądu następuje przy **Zastosuj**.
Zapisz system i wersję Qt: sprawdzenie kodu nie potwierdza zachowania
przycisku zamknięcia ani aktywowania okna w danym środowisku graficznym.
