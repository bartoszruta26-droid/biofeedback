# Ustawienia programu: nieznana zapisana wartość motywu

Próba dla odrębnego profilu testowego, bez rzeczywistych danych i urządzeń.
Nie modyfikuj bieżącego profilu użytkownika.

1. W testowym magazynie ustawień `Biofeedback/MainWindow` wpisz
   `navigation/theme=legacy-demo`. Zapisz niezależną wartość rozmiaru
   nawigacji, np. `navigation/comfortable=true`.
2. Uruchom program w tym profilu i otwórz **Ustawienia programu**.
   Oczekuj pozycji **Jasny**, a nie **Systemowy**, oraz zachowania rozmiaru
   **Wygodny**. Zapisz oddzielnie wybór na liście i wygląd menu.
3. Zamknij ustawienia przyciskiem **Anuluj**. Ponów próbę z poprawną
   wartością `system` w oddzielnym uruchomieniu: lista powinna pokazać
   **Systemowy**, nawet jeśli paleta systemu jest w tym momencie jasna.

Odczyt nieznanej wartości przechodzi w kodzie na tryb jasny. To nie jest
dowód, że program od razu naprawił wartość na dysku. Sprawdzono źródło;
próba w działającym Qt pozostaje do wykonania.
