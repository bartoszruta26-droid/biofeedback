# Diagnostyka: odróżnij wpis ukryty od wypchniętego z historii

Filtr zmienia tylko to, co widać. Jeśli bieżący bufor zapełni się, nowy wpis zastępuje jednak najstarszy zachowany wpis, nawet wtedy, gdy żaden z nich nie pasuje do filtra. Licznik po ukośniku opisuje rozmiar tego bufora, nie liczbę komunikatów od uruchomienia programu. Wyłączenie filtrów nie odzyskuje wpisu, który wypadł z bufora.

## Próba odbiorowa w izolowanej instancji

Użyj testowej instancji karty `DebugTab` z limitem trzech wpisów ustawionym w kodzie próby przez `setMaxLines(3)`, bez sprzętu i rzeczywistych logów.

1. Dodaj kolejno `PROBA-A` (INFO), `PROBA-B` (ERROR) i `PROBA-C` (INFO). Wybierz kategorię **ERROR** i pozostaw puste pole wyszukiwania. Oczekuj **Widoczne: 1 / 3** i tylko `PROBA-B`.
2. Dodaj `PROBA-D` (INFO). Licznik i widoczny wpis powinny pozostać bez zmian. Po przełączeniu na **Wszystkie** oczekuj B, C i D, ale nie A.
3. Znów wybierz **ERROR** i dodaj `PROBA-E` (INFO). Oczekuj **Widoczne: 0 / 3**. Po przełączeniu na **Wszystkie** oczekuj C, D i E. Brak B po usunięciu filtra oznacza wypchnięcie z bufora, a nie ukrycie przez kategorię.

[Kod bufora](../../src/tab/DebugTab.cpp) oraz [istniejący test karty](../../tests/debug_tab_menu_regression.cpp) obejmują usuwanie najstarszych wpisów widocznych i ukrytych. Kroki wyżej opisują oczekiwany wynik; nie są raportem z uruchomienia Qt.
