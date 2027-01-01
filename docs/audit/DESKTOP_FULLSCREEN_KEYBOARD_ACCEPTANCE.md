# Desktop: odbiór klawiaturowej zmiany pełnego ekranu

Zakres: główne okno Qt, bez uruchamiania gier, sprzętu ani pomiaru. Zacznij
w zwykłym oknie, z otwartą kartą **Diagnostyka** i bez aktywnego okna dialogowego.
Zapisz system, wersję Qt i sposób przełączania okien, jeśli ma znaczenie.

| Próba | Oczekiwany wynik |
| --- | --- |
| Bez otwierania menu naciśnij **F11**. Potem otwórz menu **Widok**. | Okno jest pełnoekranowe, **Pełny ekran** jest zaznaczony, a wybrana karta pozostaje otwarta. |
| Zamknij menu bez wyboru i naciśnij **F11** ponownie. | Wraca zwykłe okno. Pozycja **Widok → Pełny ekran** jest odznaczona. |
| Wejdź w tryb pełnoekranowy z menu, a wyjdź przez **F11**. | Oba sposoby zmieniają stan tego samego polecenia, również jeśli po wejściu nie otwarto ponownie menu. |
| Jeżeli menedżer okien udostępnia własny przełącznik pełnego ekranu, użyj go, a potem obejrzyj **Widok**. | Znacznik odzwierciedla rzeczywisty stan okna. Pierwsze kolejne **F11** odwraca ten stan. Jeśli system nie udostępnia przełącznika, oznacz tylko tę próbę jako nieobowiązującą. |

Jeżeli wynik nie pasuje, zapisz oddzielnie stan okna i stan znacznika menu,
przed i po naciśnięciu klawisza. Maksymalizacja nie jest pełnym ekranem.

**Próba kontrolna z maksymalizacją:** przed F11 zmaksymalizuj okno
standardowym poleceniem pulpitu. Otwórz **Widok** i sprawdź, że **Pełny
ekran** nadal nie jest zaznaczony. Zamknij menu bez wyboru, użyj **F11**
i sprawdź, czy pozycja jest teraz zaznaczona. Po ponownym **F11** sprawdź
odznaczenie osobno od tego, czy pulpit przywrócił zmaksymalizowany rozmiar.
Nie zaliczaj tej próby na podstawie samego odczytu kodu.

Podstawa: [MainWindow.cpp](../../src/gui/MainWindow.cpp), metody
`setupMenuBar` i `changeEvent` oraz istniejąca
[regresja statyczna](../../tests/desktop_presentation_regression.py).
Sprawdzono zgodność scenariusza z kodem, nie uruchomiono Qt.

## Gdy fokus jest w osobnym oknie ustawień

Próbę F11 zacznij od aktywnego **głównego okna**. Następnie, w zwykłym
trybie okna, otwórz **Ustawienia programu** i przenieś fokus na jedno
z jego pól, niczego nie zmieniając. Sprawdź F11 i zapisz, które okno
było aktywne oraz czy zmienił się stan głównego okna. Zamknij
ustawienia przez **Anuluj**, wróć fokusem do głównego okna i powtórz F11.

Brak reakcji przy aktywnym oknie ustawień nie jest sam w sobie błędem
przełączania pełnego ekranu. Akcja nie ustawia skrótu ogólnoaplikacyjnego;
sprawdź też, czy środowisko pulpitu nie przechwytuje F11 w obu próbach.
[Dokumentacja Qt](https://doc.qt.io/qt-6/qaction.html#shortcutContext-prop)
objaśnia domyślny zakres skrótu. Nie sprawdzano rzeczywistego fokusu.
