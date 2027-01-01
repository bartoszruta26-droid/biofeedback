# Diagnostyka: dosłowny tekst wpisu w widoku i eksporcie

Próba odbiorowa używa wyłącznie fikcyjnego wpisu. Nie wymaga portu, czujnika
ani istniejącego pliku z logami. Sprawdza, czy dziennik nie traktuje
znaczników i encji jako poleceń formatowania.

1. W odizolowanej karcie Diagnostyka opróżnij testową historię i wybierz
   kategorię **Wszystkie**. Dodaj jeden wpis `INFO` o treści
   `PRÓBA <b>Żółć</b> &amp; 50%`.
2. W jednej linii za prefiksem czasu i typu mają być widoczne dosłownie
   `<b>`, `</b>`, `&amp;` i `50%`. Napis „Żółć” nie powinien się sam
   pogrubić. Wyszukanie `<b>` powinno pozostawić wpis widoczny (1 / 1).
3. Wybierz **Eksportuj widok…** i zapisz nowy plik w tymczasowym katalogu.
   W części po nagłówku porównaj ten sam wiersz z widokiem. Opisane znaki
   mają pozostać dosłowne; licznik widocznych i zachowanych wpisów ma wynosić 1.

Zależności w kodzie: `DebugTab::appendVisibleEntry` wstawia treść przez
`QTextCursor::insertText`, filtr szuka w treści wpisu, a eksport odczytuje
widok przez `toPlainText()`. Próba nie wymaga analizy zawartości
prawdziwego dziennika i nie jest wynikiem uruchomienia aplikacji Desktop.
