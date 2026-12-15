# TUI: Tab i Spacja nie zastępują Entera w menu

Próba w testowym terminalu co najmniej 72 × 25, bez czujnika, rzeczywistych
danych ani otwartego ostrzeżenia o niezapisanej sesji.

1. Wybierz **Home**, potem **Enter**. Otworzy się **Pulpit**.
2. Naciśnij **↓** bez Entera. Zaznaczenie ma wskazywać **Pomiary**,
   ale otwartym modułem ma być nadal **Pulpit**.
3. Naciśnij **Tab**, potem **Spację**. Zaznaczenie i otwarty moduł nie
   powinny się zmienić. Nie są to klawisze otwierające moduł.
4. Naciśnij **Enter**. Teraz powinny się otworzyć **Pomiary**.
   To próba kontrolna odróżniająca zaznaczenie od aktywacji.

**Zweryfikowano lokalnie:** prywatny pseudoterminal xterm z włączonym
`keypad` zwrócił 9 dla Tab i 32 dla Spacji. Powrót karetki i nowy wiersz
w tej konfiguracji zwróciły 10. [Obsługa menu](../../src/tui/main.cpp) otwiera zaznaczony moduł
dla Entera (`KEY_ENTER`, 10, 13), nie dla Tab (9) ani Spacji (32).
Nie uruchomiono pełnej aplikacji. Jeśli emulator przechwytuje Tab lub
Spację, odnotuj to oddzielnie od zachowania programu.
