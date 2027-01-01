# Pomiary: widoczność trendów a ponowne uruchomienie

**Pokaż trendy** przełącza widok w karcie **Pomiary**. Nie jest zapisywaną preferencją wyglądu programu i nie usuwa zapisanych sesji. Po uruchomieniu nowej instancji panel trendów zaczyna ukryty.

1. W pustym profilu testowym włącz **Pokaż trendy**. Sprawdź, czy panel jest widoczny, nawet jeśli pokazuje informację o braku danych. Do tej próby nie trzeba wybierać rzeczywistej kartoteki.
2. Przełącz kartę aplikacji i wróć bez zamykania programu. Jeśli karta nadal stanowi tę samą instancję, pole i panel powinny zachować stan. Odznacz pole i sprawdź, czy znika tylko panel.
3. Znów włącz panel, zamknij aplikację i uruchom ją ponownie w tym samym profilu. Oczekuj ukrytego panelu i gotowego do użycia pola **Pokaż trendy**. Ukryty panel nie oznacza skasowanych sesji.

[Implementacja pola i panelu](../../src/tab/MeasurementTab.cpp) potwierdza stan początkowy oraz to, że zmiana widoczności nie ma funkcji usuwania. To próba do wykonania, nie wynik uruchomienia Qt.
