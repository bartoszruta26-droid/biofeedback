# Desktop: przejście między menu bez wyboru polecenia

Użyj pustego profilu i głównego okna bez aktywnej sesji ani sprzętu.
Wybierz kartę **Diagnostyka** i zacznij w zwykłym oknie, bez dialogów.

1. Przenieś klawiaturą fokus na pasek menu zgodnie z konwencją
   używanego pulpitu. Wskaż **Aplikacja**.
2. Użyj strzałki w prawo na pasku menu. Sprawdź przejścia
   **Aplikacja → Widok → Pomoc**. Strzałką w lewo wróć do **Widok**.
   Zapisz, czy pulpit tylko przesuwa fokus, czy również otwiera listę.
3. Nie naciskaj Enter ani spacji na pozycjach z listy. Zakończ próbę
   klawiszem Esc. Nie powinno otworzyć się okno ustawień ani informacji,
   zmienić się tryb pełnoekranowy ani aktywna karta. Zanotuj fokus po Esc.

Jeżeli system przejął strzałki lub przeniósł pasek menu poza okno, zapisz
platformę i wersję Qt oraz rzeczywiste zachowanie. Próba dotyczy ruchu
między nadrzędnymi menu, nie pionowego przeglądania ich poleceń.
[Kod okna](../../src/gui/MainWindow.cpp) potwierdza kolejność menu;
zachowanie klawiatury w Qt pozostaje do sprawdzenia.
