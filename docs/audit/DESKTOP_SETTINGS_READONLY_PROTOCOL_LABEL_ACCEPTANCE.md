# Desktop: klawiaturowe kopiowanie stałej prędkości protokołu

Użyj pustego profilu testowego bez czujnika i pomiaru. Nie zmieniaj ustawień
portów. Próba dotyczy odczytu i kopiowania tekstu, nie ustawiania prędkości.

1. Otwórz klawiaturą **Aplikacja → Ustawienia programu**. W sekcji
   **Urządzenia i komunikacja** przejdź Tabem do tekstu **Szybkość protokołu
   urządzenia**. Sprawdź, czy można następnym Tabem opuścić ten element.
2. Wróć do etykiety, spróbuj zaznaczyć fragment klawiaturą (np. Shift ze
   strzałką) i użyj systemowego skrótu kopiowania. Wklej wynik do pustej,
   niezapisywanej notatki testowej. Sprawdź, czy wklejony fragment zgadza
   się z zaznaczeniem i z widoczną wartością opisową.
3. Jeżeli kopiowanie działa myszą, ale nie klawiaturą, zapisz oba wyniki
   oddzielnie. Zanotuj system, wersję Qt i użyte klawisze. Po próbie
   zamknij ustawienia przyciskiem **Anuluj**, bez użycia **Zastosuj**.

[Kod okna](../../src/gui/MainWindow.cpp) tworzy etykietę z wartością stałą,
włącza zaznaczanie klawiaturą i zezwala na fokus. Nie wykonano powyższej
próby w uruchomionym Qt; wynik kopiowania nie jest tu potwierdzony.
