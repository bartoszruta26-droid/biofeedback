# Diagnostyka: jak czytać czas w eksporcie tekstowym

- **Date** w nagłówku to lokalny czas utworzenia eksportu w aplikacji,
  do pełnych sekund. Nie oznacza czasu pierwszego ani ostatniego wpisu.
- Wiersz dziennika zaczyna się od lokalnej godziny nadanej wpisowi przez
  aplikację (`HH:mm:ss.zzz`). Nie zawiera daty ani strefy i nie jest
  znacznikiem czasu urządzenia. Eksport kopiuje widoczny tekst bez
  dopisywania brakujących informacji o czasie.
- Gdy widok obejmuje północ lub porównujesz eksporty z różnych komputerów,
  nie przypisuj wszystkim wpisom daty nagłówka i nie porównuj samych godzin
  jako UTC. Zanotuj strefę komputera i znany zakres czasu osobno.

**Próba odbioru:** w pustym profilu dodaj dwa fikcyjne wpisy i zapisz
eksport chwilę po drugim. Porównaj nagłówek z zegarem systemowym w chwili
zapisu, a godziny wierszy z logiem widocznym na ekranie. Drugi eksport,
bez nowych wpisów, powinien mieć inny nagłówek po upływie sekundy, ale
te same godziny obu wierszy. Użyj wyłącznie fikcyjnych komunikatów,
bez urządzenia i bez rzeczywistych dzienników.

[Kod dodawania wpisów i eksportu](../../src/tab/DebugTab.cpp). Opis
sprawdzono z kodem; próby nie wykonano w uruchomionym Qt.
