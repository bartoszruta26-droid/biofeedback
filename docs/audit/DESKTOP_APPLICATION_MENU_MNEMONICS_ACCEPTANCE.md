# Desktop: litery poleceń menu Aplikacja

Próba dotyczy liter używanych **wewnątrz rozwiniętego menu**, a nie
skrótu otwierającego pasek menu ani systemowego skrótu zamknięcia okna.
Użyj polskiego interfejsu, pustego profilu testowego, bez aktywnej sesji,
danych rzeczywistych i podłączonego czujnika.

1. Otwórz menu **Aplikacja** klawiaturą. Odczytaj literę wyróżnioną
   w **Ustawienia programu…** i **Zakończ**. Dla polskich etykiet w kodzie
   są to odpowiednio **U** i **Z**. Jeśli system ukrywa podkreślenia albo
   tłumaczenie zmienia literę, odnotuj to oddzielnie.
2. Przy otwartym menu użyj litery **U**. Okno ustawień powinno otworzyć
   się raz, a główne okno pozostać otwarte. Zamknij ustawienia przez
   **Anuluj** i sprawdź, czy można ponownie otworzyć menu klawiaturą.
3. Dopiero na końcu, w tym samym pustym profilu, ponownie otwórz menu
   i użyj litery **Z**. Oczekiwany wynik to zamknięcie programu bez
   otwierania ustawień. Ten wariant nie sprawdza potwierdzenia przy trwającej sesji.

Jeżeli litera nie działa, sprawdź wybór tej samej pozycji strzałkami i
Enterem. Zanotuj oba wyniki: działający Enter przy niedziałającej literze
różni się od braku reakcji samego polecenia. Zapisz system i wersję Qt.

[Kod głównego okna](../../src/gui/MainWindow.cpp) potwierdza etykiety i
powiązania. Nie wykonano tej próby w uruchomionym Qt.
