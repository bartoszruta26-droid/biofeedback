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
