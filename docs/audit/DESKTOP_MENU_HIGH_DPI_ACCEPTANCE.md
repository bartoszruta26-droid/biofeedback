# Desktop: czytelność menu w wąskim oknie i przy wysokim skalowaniu

Użyj pustego profilu testowego, bez sprzętu, pomiaru i kartotek. Osobno
zapisuj skalowanie systemowe i rozmiar okna, ponieważ zmiana jednego
parametru nie dowodzi, że problem występuje też przy zmianie drugiego.

| Przebieg | Skalowanie systemowe | Okno |
| --- | --- | --- |
| Punkt odniesienia | 100% lub domyślne | Zwykłe, niezmaksymalizowane |
| Wąskie okno | Bez zmiany skali | Zwęż do najmniejszej szerokości, na jaką pozwala aplikacja |
| Większa skala | Np. 150% lub 200%, jeśli dostępne | Powtórz próbę szerokiego i wąskiego okna |

W każdej konfiguracji otwórz kolejno **Aplikacja**, **Widok** i **Pomoc**
klawiaturą dostępną na danej platformie. Bez uruchamiania akcji sprawdź,
czy nazwa aktualnie zaznaczonego polecenia jest możliwa do odczytania oraz
czy podświetlenie i tekst nie zlewają się ani nie są zasłonięte. Zamykaj
każde menu klawiszem Esc. Nie wybieraj **Zakończ** ani nie włączaj pełnego
ekranu. Na platformie z systemowym paskiem menu oceniaj rzeczywiste
położenie i stan menu, a nie to, czy znajduje się wewnątrz okna.

Zanotuj system, wersję Qt, procent skalowania, rozmiar obszaru okna
i nazwę polecenia. Oddziel ucięty tekst, niewidoczny fokus i przypadek,
gdy system nie pozwala ustawić danej skali lub szerokości. Jeśli problem
występuje, ponów tę samą kontrolę w szerokim oknie przy tej samej skali:
to pozwoli odróżnić ograniczenie szerokości od samego skalowania.

[Konfiguracja menu](../../src/gui/MainWindow.cpp) potwierdza badane grupy.
[Audyt Desktop](DESKTOP_MENU_MODERNIZATION.md#inventory-and-next-acceptance-gates)
wskazuje wysokie DPI jako otwarty etap odbioru. To scenariusz do wykonania,
nie wynik próby.
