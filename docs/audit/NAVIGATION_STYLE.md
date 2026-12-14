# MENU-016 — Shared desktop navigation style

Baseline 0c300eafcc156403c63606a97ac29deea7ce5e0f. Extract existing Qt Widgets presentation into a reusable, header-only helper compatible with Qt5 APIs and Qt6 equivalents. Replace emoji-dependent tab icons with theme icons and Qt native fallback. Add one persisted preference for light/dark/system navigation, applied only on confirmation and reloaded on startup; system follows application palette updates. Keep clinical panels and plots on their original styles until contrast review. Dashboard uses semantic color roles rather than inline fixed text colors. Add secondary button role and use for manual port scan. No game, measurement, repository or clinical changes.

Scope intentionally restricted to menus, main tabs and dashboard; it is not a full dark application theme. A visual/contrast and accessibility review, full card palette conversion, additional semantic button roles, and Qt6 build matrix remain pending. Existing static desktop regression is extended; rendering on real displays remains unverified.

## Brak albo nierozpoznana wartość motywu

Po uruchomieniu programu brak zapisanej wartości motywu lub wartość spoza obsługiwanego zestawu daje motyw **Jasny**. Nie oznacza to zmiany rozmiaru menu i kart: rozmiar jest odczytywany z osobnego ustawienia.

Aby to sprawdzić, użyj wyłącznie odizolowanego profilu testowego. Przygotuj w nim nieobsługiwaną wartość motywu i zapisany rozmiar **Wygodny**. Po otwarciu okna **Wygląd i nawigacja** spodziewaj się pary **Jasny / Wygodny**. Samo otwarcie i anulowanie okna nie zapisuje nowego wyboru motywu. Użyj przycisku **Zastosuj**, jeśli chcesz zapisać prawidłową wartość w profilu testowym.

Zachowanie wynika z [odczytu ustawień](../../src/gui/MainWindow.cpp) i [wyboru motywu](../../include/gui/NavigationStyle.hpp); próba w działającej aplikacji nie została tu wykonana.

## Sprawdzenie trybu „Systemowy”

Użyj profilu testowego Qt bez urządzeń i kartotek. W **Ustawienia programu → Wygląd i nawigacja → Motyw menu i pulpitu** wybierz **Systemowy** i kliknij **Zastosuj**.

1. Przy otwartym programie zmień motyw pulpitu na ciemny, a następnie na jasny. Jeżeli platforma przekazuje zmianę palety do Qt, menu, główne zakładki oraz pulpit programu powinny zareagować bez restartu. Zanotuj oddzielnie odbiór zmiany palety i zmianę wyglądu; nie uznawaj braku reakcji pulpitu za błąd programu, dopóki nie potwierdzisz zmiany palety Qt.
2. Powtórz zmianę motywu pulpitu po wybraniu na stałe **Ciemny**, a potem **Jasny**. Menu, zakładki i pulpit powinny zachować wybrany wygląd. Powtórz z **Systemowy** po ponownym uruchomieniu programu, aby potwierdzić zapis tego trybu, a nie zapamiętanie jednego koloru.
3. W każdym wariancie sprawdź czytelność zaznaczenia w menu i aktywnej zakładki. Wykresy i panele pomiarowe nie są częścią tej preferencji. Zapisz system, wersję Qt, styl aplikacji i wynik; przywróć ustawienia profilu wejściowego.

[Kod okna](../../src/gui/MainWindow.cpp) aktualizuje styl po zdarzeniu `ApplicationPaletteChange` tylko w trybie systemowym. [Wybór palety](../../include/gui/NavigationStyle.hpp) zależy od jasności koloru tła okna Qt. To scenariusz do wykonania, nie wynik próby na pulpicie.

## Sprawdzenie zapisu dwóch ustawień wyglądu

W pustym profilu testowym, bez czujnika i bez kartotek, otwórz **Aplikacja → Ustawienia programu → Wygląd i nawigacja**. Zapisz parę ustawień wejściowych: **Rozmiar menu i kart** oraz **Motyw menu i pulpitu**. W tej próbie użyj motywu **Jasny** albo **Ciemny**, żeby wynik nie zależał od motywu systemu.

1. Zmień oba pola i wybierz **Anuluj**. Otwórz okno ponownie: oba pola powinny pokazywać wartości wejściowe.
2. Zmień tylko rozmiar, wybierz **Zastosuj** i ponownie uruchom aplikację. Rozmiar powinien odpowiadać nowemu wyborowi, a motyw pozostać bez zmian.
3. Zmień tylko motyw, ponownie wybierz **Zastosuj** i uruchom aplikację jeszcze raz. Sprawdź, czy motyw się zapisał i czy rozmiar z kroku 2 nadal obowiązuje.
4. Zapisz wartości obu pól po każdym kroku, zamiast oceniać jedynie wygląd okna. Na koniec przywróć ustawienia wejściowe w profilu testowym.

Kod zapisuje obie preferencje pod osobnymi kluczami przy **Zastosuj** i wczytuje je przy starcie. To oczekiwanie zweryfikowane w źródle, nie zapis próby na pulpicie.

## Rozmiar okna to nie rozmiar menu i kart

W osobnym profilu testowym ustaw znany rozmiar menu i znany motyw.
Zmień oba pola w oknie ustawień i wybierz **Anuluj**. Zmień fizycznie
rozmiar głównego okna, zakończ aplikację zwykłym poleceniem i uruchom ją
ponownie w tym samym profilu. Oczekuj zapamiętania rozmiaru okna bez
zapisania odrzuconych wyborów rozmiaru menu ani motywu. Położenie okna
zanotuj osobno: menedżer okien może ograniczać jego przywracanie.

W [kodzie okna](../../src/gui/MainWindow.cpp) zwykłe zamknięcie zapisuje
`window/size` i `window/position`; `navigation/comfortable` i
`navigation/theme` zapisuje ścieżka **Zastosuj**. To oddzielne zapisy
w tym samym magazynie. Próby na pulpicie nie wykonano.
