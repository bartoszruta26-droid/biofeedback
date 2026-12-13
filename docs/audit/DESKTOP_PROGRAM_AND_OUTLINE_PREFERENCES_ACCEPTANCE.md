# Desktop: motyw programu i ustawienia wykresu Konspektów

Użyj pustego profilu Qt. Nie otwieraj kartoteki i nie zaczynaj pomiaru.

1. W **Konspektach → Wykres** wyłącz siatkę i włącz etykiety wartości.
   Zapisz stan obu kontrolek, nawet jeśli wykres nie ma próbek.
2. W **Ustawienia programu → Wygląd i nawigacja** zmień motyw na drugi
   z trybów stałych i wybierz **Zastosuj**. Wróć do **Wykresu**. Siatka
   ma pozostać wyłączona, a etykiety włączone.
3. Uruchom program ponownie w tym samym profilu. Sprawdź osobno motyw
   programu i oba pola wykresu. Na koniec przywróć wartości z profilu
   próbnego. Próba nie sprawdza wyglądu etykiet na rzeczywistych danych.

[Okno główne](../../src/gui/MainWindow.cpp) i [Konspekty](../../src/tab/OutlineTab.cpp)
zapisują te ustawienia w osobnych grupach. Oczekiwania zweryfikowano
w kodzie; nie wykonano próby w Qt.

## Ile zmian cofa „Anuluj”

W pustym profilu testowym ustaw **Jasny** w ustawieniach programu i kliknij
**Zastosuj**. W **Konspektach → Wykres** włącz **Siatkę** i wyłącz
**Etykiety wartości**. W tej próbie nie potrzeba żadnych próbek.

1. Ponownie otwórz **Ustawienia programu** i wybierz **Ciemny**, ale nie
   zatwierdzaj. Pozostaw okno ustawień otwarte i wróć do karty **Konspekty**.
2. Wyłącz **Siatkę** i włącz **Etykiety wartości**. Wróć do okna ustawień
   programu i kliknij **Anuluj**. Okno główne ma pozostać jasne, ale stan
   obu pól w karcie **Konspekty** nie powinien się cofnąć.
3. Uruchom program ponownie w tym samym profilu. Oczekiwany wynik:
   **Jasny**, **Siatka** wyłączona, **Etykiety wartości** włączone.
   Przywróć ustawienia zapisane przed próbą.

**Anuluj** odrzuca niezastosowane zmiany w oknie programu. Pola prezentacji
wykresu zapisują się w chwili przełączenia i nie należą do tego okna.
To scenariusz do wykonania, nie wynik próby w Qt.
