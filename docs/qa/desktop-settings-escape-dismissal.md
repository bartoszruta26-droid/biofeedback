# Ustawienia programu: zamknięcie klawiszem Esc

Ta próba sprawdza **Esc w oknie ustawień**, a nie kliknięcie **Anuluj**. Użyj pustego, odizolowanego profilu. Nie podłączaj czujnika i nie zmieniaj ustawień komunikacji.

1. W menu **Aplikacja → Ustawienia programu…** zapisz motyw testowy i zanotuj go jako punkt odniesienia. Otwórz ustawienia ponownie i zaznacz inny motyw oraz inny rozmiar nawigacji, ale nie klikaj **Zastosuj**.
2. Upewnij się, że żadna lista wyboru nie jest rozwinięta, a fokus znajduje się w oknie ustawień. Naciśnij **Esc**. Oczekuj zamknięcia tylko dialogu; wygląd otwartej karty ma pozostać bez zmian. Po ponownym otwarciu oczekuj ostatnio zastosowanych wartości, nie odrzuconego szkicu.
3. Osobno powtórz próbę z rozwiniętą listą motywów. Zanotuj, czy pierwsze **Esc** zamyka samą listę, czy też cały dialog. Jeśli dialog pozostał otwarty, zamknij listę i powtórz właściwą próbę z punktu 2. Nie traktuj zamknięcia listy jako zapisania motywu.

[Kod okna](../../src/gui/MainWindow.cpp) rozdziela zatwierdzenie i odrzucenie, a [dokumentacja Qt](https://doc.qt.io/qt-6/qdialog.html#escape-key) opisuje obsługę Esc przez `QDialog`. Sprawdzenie źródła i dokumentacji nie potwierdza jeszcze zachowania w konkretnym systemie ani tego, gdzie wraca fokus.
