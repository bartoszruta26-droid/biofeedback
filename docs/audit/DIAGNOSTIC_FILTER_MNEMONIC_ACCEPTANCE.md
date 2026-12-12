# Desktop: zakres klawiaturowego skrótu filtra logów

Użyj polskiego interfejsu w pustym profilu testowym, bez podłączonego sprzętu,
danych pacjentów ani otwartych okien modalnych. Nie uruchamiaj sesji.

1. Ustaw fokus na kontrolce **Pulpitu**. Naciśnij **Alt+F**. Sprawdź, czy
   **Diagnostyka** nie otworzyła się i fokus nie przeszedł do jej filtra.
   Jeżeli skrót przechwyciło środowisko pulpitu, zapisz to oddzielnie.
2. Otwórz **Diagnostykę** i ustaw fokus poza listą **Filtr wpisów**.
   Naciśnij **Alt+F** ponownie. Oczekuj fokusu na liście, nie otwarcia menu
   ani zmiany kategorii. W pustym, nowym profilu ma pozostać **Wszystkie**.
3. Przejdź do tej samej listy przez **Tab**. Jeśli działa Tab, lecz nie
   **Alt+F**, zapisz problem skrótu, a nie niedostępność samej kontrolki.
   Zanotuj platformę, wersję Qt i nazwę rzeczywiście wskazaną przez czytnik,
   jeśli był włączony.

[Kod karty](../../src/tab/DebugTab.cpp) łączy etykietę `&Filtr wpisów:`
z listą przez `setBuddy`, a nie przez akcję globalnego menu.
To scenariusz odbioru, nie wynik uruchomienia Qt.
