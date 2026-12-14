# Diagnostyka: wielowierszowy komunikat pozostaje jednym wpisem

Karta Diagnostyka przechowuje jeden wpis na komunikat. Przed wyświetleniem zamienia znaki końca wiersza na spacje i ogranicza treść wpisu. Licznik zlicza komunikaty, a nie linie tekstu widoczne na ekranie. Poziome zawijanie w wąskim oknie nie tworzy nowego wpisu.

## Próba odbiorowa w izolowanej instancji

1. W testowej karcie zacznij z pustą historią i bez urządzenia. Dodaj jeden fikcyjny komunikat zawierający `ALFA` i `BETA` rozdzielone znakiem LF. Oczekuj `ALFA BETA` w jednym wpisie i licznika **1 / 1**. Powtórz od pustej historii dla CR oraz separatorów Unicode U+2028 i U+2029.
2. Ustaw filtr treści na `BETA`. Komunikat powinien pozostać widoczny jako jeden wpis. Wyłącz filtr i, jeśli sprawdzasz eksport, zapisz go tylko w katalogu testowym. W części z wpisami powinien być jeden wiersz komunikatu; nie wliczaj nagłówka eksportu.
3. Na osobnej próbie przekaż dokładnie 4096 znaków ASCII i dopisz unikatowy znacznik na końcu. Oczekuj wpisu bez znacznika, lecz nadal z licznikiem **1 / 1**. Brak znacznika w widoku i eksporcie jest skutkiem ograniczenia treści, nie działania filtra.

[Kod karty](../../src/tab/DebugTab.cpp). To instrukcja do próby w aplikacji, nie wynik uruchomienia Qt ani opis innych odbiorców logów.
