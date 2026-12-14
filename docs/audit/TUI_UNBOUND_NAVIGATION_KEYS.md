# TUI: klawisze, które nie przełączają modułów

W lokalnym terminalu co najmniej 72 × 25, bez sprzętu, kartotek i aktywnej sesji, otwórz **Pulpit** klawiszami Home i Enter. Użyj strzałki w dół raz, żeby znaki `>` (zaznaczenie) i `*` (otwarty moduł) znalazły się na różnych pozycjach.

1. Naciśnij kolejno **Tab**, **Page Up** i **Page Down**. TUI nie przypisuje tych klawiszy do przełączania modułów. Po każdym naciśnięciu sprawdź oba znaczniki, panel oraz wiersz skrótów. Nie oceniaj samego przesunięcia historii przewijania emulatora terminala jako zmiany modułu.
2. Jako próbę kontrolną naciśnij **strzałkę w dół**: powinno zmienić się tylko zaznaczenie. Użyj **Home** i **Enter**, aby przywrócić początkową pozycję i panel. Nie używaj skrótów łączenia, zapisu ani odrzucania danych.
3. Jeżeli emulator lub multiplekser przechwytuje Page Up, Page Down albo Tab, zanotuj „przechwycone przez terminal” zamiast uznawać próbę dostarczenia klawisza za zaliczoną. Zapisz emulator i typ sesji terminalowej.

[Kod odbioru klawiszy](../../src/tui/main.cpp) nie przypisuje tym klawiszom akcji w menu. To scenariusz do wykonania, nie wynik próby w ncurses.
