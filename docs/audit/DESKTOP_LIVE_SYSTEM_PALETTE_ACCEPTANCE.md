# Desktop: reakcja motywu Systemowy na zmianę palety

To próba na pustym profilu Qt bez urządzenia i bez pomiaru. Sprawdzaj
menu, główne zakładki i Pulpit, nie kolory wykresu.

| Wybrany i zastosowany motyw programu | Próba bez ponownego uruchamiania |
| --- | --- |
| **Systemowy** | Przełącz system z jasnej palety na ciemną, a potem odwrotnie. Jeżeli Qt dostarczy aplikacji zmianę palety, nawigacja ma dostosować kolory w obie strony. |
| **Jasny** | Przy zmianie systemowej palety na ciemną menu i Pulpit mają pozostać jasne. |
| **Ciemny** | Przy zmianie systemowej palety na jasną menu i Pulpit mają pozostać ciemne. |

Po każdej próbie wróć do **Ustawienia programu → Wygląd i nawigacja**.
Sprawdź, czy nadal wybrany jest zastosowany tryb, także gdy tryb
**Systemowy** zmienił wygląd. Nie przypisuj mu wartości **Jasny** albo
**Ciemny** tylko na podstawie widocznego koloru.

Zapisz system, wersję Qt i sposób zmiany palety. Jeżeli ustawienie systemu
zmieniło się, ale Qt nie przekazał zmiany działającej aplikacji, zaznacz to
osobno. Nie licz ponownego uruchomienia jako zaliczenia próby na żywo.

### Niezapisany wybór nie steruje reakcją na paletę

1. W pustym profilu zastosuj tryb **Systemowy**. Ponownie otwórz ustawienia
   i wybierz **Jasny**, ale pozostaw okno otwarte bez **Zastosuj**.
2. Zmień paletę pulpitu na ciemną. Jeśli Qt dostarczy zdarzenie zmiany
   palety, menu i Pulpit powinny zareagować zgodnie z nadal zastosowanym
   trybem **Systemowy**. W otwartym dialogu **Jasny** ma pozostać szkicem,
   a nie nową wartością programu.
3. Kliknij **Anuluj** i otwórz ustawienia ponownie. Lista powinna pokazać
   **Systemowy**. Zapisz osobno reakcję głównego okna i wartość na liście;
   jedna obserwacja nie zastępuje drugiej. Przywróć ustawienia systemu.

[Kod okna](../../src/gui/MainWindow.cpp) reaguje na zmianę palety tylko
w trybie systemowym. [Kod stylu](../../include/gui/NavigationStyle.hpp)
wybiera wariant z bieżącej palety Qt. Dokument opisuje oczekiwania
z kodu, nie wynik próby w działającym Qt.
