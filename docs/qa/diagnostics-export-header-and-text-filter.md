# Diagnostyka: nagłówek eksportu a filtr treści

`Filter:` to identyfikator filtra **typu** wiadomości, np. `INFO` lub `ALL`. Nie pokazuje frazy z pola wyszukiwania. `ALL` nie oznacza więc, że wyeksportowano całą historię: tekst eksportu nadal obejmuje tylko wpisy widoczne po zastosowaniu obu filtrów. `Visible messages:` podaje liczbę wyeksportowanych wpisów, a `Retained messages:` liczbę wszystkich wpisów przechowywanych wtedy w karcie.

## Próba odbiorowa w izolowanej instancji

1. Bez urządzenia wyczyść testową historię i dodaj trzy fikcyjne wpisy: `INFO: ALFA`, `INFO: BETA`, `WARNING: ALFA`. Ustaw typ **INFO** i frazę **ALFA**.
2. Zapisz widok do nowego pliku w katalogu testowym. Nagłówek powinien zawierać `Filter: INFO`, `Visible messages: 1` i `Retained messages: 3`. W części z wpisami powinien wystąpić tylko pierwszy wpis, bez osobnego pola z frazą wyszukiwania.
3. Zostaw frazę **ALFA**, zmień typ na **Wszystkie** i zapisz do drugiego pliku. Oczekuj `Filter: ALL`, `Visible messages: 2` i `Retained messages: 3`. Nadal nie powinno być wpisu `INFO: BETA`.

Źródło: [`DebugTab::exportLogsToFile`](../../src/tab/DebugTab.cpp). To instrukcja do próby w aplikacji, nie wynik uruchomienia Qt.
