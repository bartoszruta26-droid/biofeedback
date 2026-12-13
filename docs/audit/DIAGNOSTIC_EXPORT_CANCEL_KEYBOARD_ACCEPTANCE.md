# Diagnostyka: anulowanie eksportu klawiaturą

Próbę wykonaj na pustym profilu testowym z fikcyjnymi wpisami, bez
rzeczywistych logów i bez podłączania sprzętu. Użyj pustego katalogu
tymczasowego jako celu; nie zatwierdzaj zapisu.

1. Włącz filtr dający widoczne wpisy. Zanotuj filtr, widoczne wiersze
   oraz wartości licznika przed próbą.
2. Przejdź klawiszem Tab do **Eksportuj widok…**, otwórz dialog
   klawiszem Enter lub Spacja i wskaż w nim nazwę `proba-logow.txt`.
   Anuluj klawiszem Esc lub aktywuj przycisk **Anuluj** klawiaturą.
3. Po zamknięciu dialogu sprawdź, czy katalog nadal jest pusty i czy
   filtr, widoczne wiersze oraz licznik się nie zmieniły. Zanotuj,
   gdzie wrócił fokus i czy da się bez myszy wrócić do przycisku eksportu.
   Nie używaj **Wyczyść logi**; to odrębne polecenie zmieniające historię.
4. W raporcie rozdziel wynik anulowania zapisu od wyniku powrotu fokusu.
   Podaj system, wersję Qt i to, czy dialog był natywny.

[Kod karty](../../src/tab/DebugTab.cpp) wywołuje zapis tylko wtedy,
gdy dialog zwróci niepustą ścieżkę. Ta instrukcja nie potwierdza
zachowania klawiatury w uruchomionym Qt.
