# Desktop: zastosowanie wyglądu bez przełączania karty

Użyj pustego profilu Qt, bez kartoteki, pomiaru i czujnika. Przy otwartym
oknie ustawień nie zmieniaj opcji dotyczących urządzeń.

1. Na **Pulpicie** otwórz **Aplikacja → Ustawienia programu**. Wybierz inny
   rozmiar menu i kart, ale jeszcze go nie stosuj.
2. Bez zamykania ustawień wróć do głównego okna i wybierz **Diagnostykę**.
   Zapisz nazwę aktywnej karty. Ustawienia nie powinny blokować przejścia
   między kartami, a wybrany rozmiar nie powinien się jeszcze zmienić.
3. Wróć do tego samego okna ustawień i wybierz **Zastosuj**. Po zamknięciu
   dialogu sprawdź osobno: widoczne karty mają nowy rozmiar, aktywna
   nadal jest **Diagnostyka**, a klawiaturą można przejść do jej kontrolek.
   Zanotuj faktyczne miejsce fokusu zamiast zakładać, gdzie wróci.
4. Przywróć pierwotny rozmiar w profilu testowym. Zapisz system i wersję
   Qt; zmiana koloru lub kształtu zaznaczenia nie wystarcza do ustalenia
   aktywnej karty.

[Kod okna](../../src/gui/MainWindow.cpp) stosuje arkusz stylu bez
wybierania innej karty. Powyżej jest scenariusz do wykonania, nie wynik
próby klawiatury w uruchomionym Qt.
