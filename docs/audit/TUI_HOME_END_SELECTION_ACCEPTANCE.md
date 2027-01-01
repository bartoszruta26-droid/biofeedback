# TUI: Home i End wybierają moduł, Enter go otwiera

To próba odbioru klawiatury, nie miara gotowości urządzenia ani API.
Użyj lokalnej instancji testowej z atrapą API, bez czujnika i bez
rzeczywistych danych. Terminal powinien mieć co najmniej 72 × 25.
Nie rozpoczynaj pomiaru ani treningu.

1. Wskaż **Diagnostykę** i otwórz ją przez **Enter**.
2. Naciśnij **Home**. Zaznaczenie ma przejść na **Pulpit**, ale nagłówek
   i treść otwartego modułu mają pozostać w **Diagnostyce**.
3. Naciśnij **End**. Zaznaczenie ma przejść na **Ustawienia**, nadal bez
   zmiany otwartego modułu. Dopiero **Enter** ma otworzyć **Ustawienia**.
4. Naciśnij **Home**, następnie **Enter**. Między tymi naciśnięciami
   powinny pozostać otwarte **Ustawienia**; po Enter ma otworzyć się **Pulpit**.

Zanotuj osobno zmianę zaznaczenia i zmianę treści. Jeżeli klawiatura
lub emulator nie przekazuje Home albo End, odnotuj to oddzielnie i
sprawdź, czy strzałki oraz Enter pozwalają wykonać tę samą nawigację.
Nie zastępuj nieudanej próby wynikiem z innego terminala.

[Kod klawiszy](../../src/tui/main.cpp) rozdziela `selected` i `active`;
[spis modułów](../../src/tui/TuiModel.cpp) potwierdza krańce nawigacji.
Sprawdzono kontrakt w źródłach, nie wykonano próby w curses.
