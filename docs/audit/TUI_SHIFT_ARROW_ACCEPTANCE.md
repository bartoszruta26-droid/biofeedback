# TUI: zwykłe strzałki a strzałki z Shift

Próba odbiorowa w testowym terminalu co najmniej 72 × 25, bez czujnika,
sesji treningowej i dostępu do kartotek. Nie używaj skrótów zapisu ani
połączenia. Nie wykonuj próby, gdy jest otwarte ostrzeżenie o niezapisanej
sesji: inne klawisze mogą skasować to ostrzeżenie.

1. Otwórz **Pulpit** klawiszami **Home**, **Enter**. Naciśnij **↓** bez Enter,
   aby zaznaczyć następną pozycję. Pulpit powinien pozostać otwarty.
2. Użyj kolejno **Shift+↑**, **Shift+↓**, **Shift+←** i **Shift+→**.
   Jeśli terminal przekazuje te kombinacje jako osobne klawisze, żadna
   nie powinna zmienić zaznaczenia ani otwartego panelu.
3. Naciśnij zwykłą **↑**, a potem **↓**: zaznaczenie ma się przesunąć
   i wrócić, bez otwierania modułu. To próba kontrolna.

**Zweryfikowano:** ncurses w prywatnym pseudoterminalu `TERM=xterm` odczytał
osiem różnych kodów. Zwykłe strzałki to `KEY_UP`, `KEY_DOWN`, `KEY_LEFT`
i `KEY_RIGHT`. Warianty z Shift dały `KEY_SR`, `KEY_SF`, `KEY_SLEFT`
i `KEY_SRIGHT`. [Kod obsługi](../../src/tui/main.cpp) nie przypisuje tym
czterem kodom akcji w menu. Nie uruchomiono pełnego TUI ani nie testowano
innych emulatorów. Jeśli emulator przechwytuje kombinację (np. do
przewijania), nie zapisuj tego jako wynik działania Biofeedbacku.
