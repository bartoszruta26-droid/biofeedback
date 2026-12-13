# Trening: anulowanie zapisu planu CSV klawiaturą

Użyj pustego profilu Qt i pustego katalogu próbnego. Nie wybieraj
kartoteki, nie podłączaj sprzętu i nie rozpoczynaj treningu.

1. Na karcie **Gry** przejdź klawiaturą do **Plan… → Eksportuj plan CSV…**.
   Oczekiwany tytuł okna to **Eksport planu treningowego**. To nie jest
   eksport wyników ostatniej sesji.
2. Wskaż pusty katalog próbny i wpisz fikcyjną nazwę, np. `proba.csv`.
   Nie zatwierdzaj zapisu. Naciśnij Esc, aby zamknąć okno wyboru pliku.
   Po zamknięciu nie powinno być pliku ani komunikatu o zapisaniu CSV.
3. Sprawdź, czy nadal można odszukać przycisk **Plan…** klawiszem Tab
   lub Shift+Tab. Zanotuj, gdzie fokus faktycznie wrócił. Otwórz menu
   ponownie i zamknij je Esc bez aktywowania pozycji; to osobno
   sprawdza zamknięcie menu, a nie okna wyboru pliku.

[Kod karty](../../src/tab/TrainingTab.cpp) wywołuje zapis dopiero przy
niepustej ścieżce z okna. To instrukcja odbioru: nie uruchamiano Qt
i nie potwierdzono położenia fokusu na żadnym systemie.
