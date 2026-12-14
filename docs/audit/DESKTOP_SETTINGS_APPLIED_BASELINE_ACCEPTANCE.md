# Ustawienia programu: Anuluj wraca do ostatnio zastosowanego wyglądu

**Zastosuj** zapisuje wybrany wygląd i zamyka okno. **Anuluj** odrzuca tylko niezapisane zmiany z bieżącego otwarcia. Nie cofa wcześniejszego zastosowania, nawet jeśli dokonano go chwilę wcześniej.

1. W pustym profilu testowym ustaw **Jasny** oraz **Kompaktowy** i zastosuj. Użyj tego jako punktu wyjścia.
2. Otwórz ustawienia, wybierz **Ciemny / Wygodny**, kliknij **Zastosuj** i sprawdź, że okno się zamknęło, a wygląd menu i kart się zmienił.
3. Otwórz ustawienia ponownie. Wybierz **Jasny / Kompaktowy**, ale kliknij **Anuluj**. Po zamknięciu i kolejnym otwarciu wygląd oraz wartości pól powinny pozostać **Ciemny / Wygodny**. Osobno sprawdź po restarcie, czy ta para została zapisana, zamiast polegać na wyglądzie przed zamknięciem programu.

Nie zmieniaj opcji urządzeń, nie rozpoczynaj pomiaru i nie używaj prawdziwej kartoteki. [Kod okna](../../src/gui/MainWindow.cpp) rozdziela zatwierdzenie i zapis od odrzucenia; oczekiwań nie sprawdzano w uruchomionym Qt.
