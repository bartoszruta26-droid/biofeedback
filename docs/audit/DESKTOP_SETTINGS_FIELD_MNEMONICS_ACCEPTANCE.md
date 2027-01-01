# Desktop: klawiaturowy dostęp do pól wyglądu w ustawieniach

Ta próba dotyczy skrótów **etykiet pól w otwartym oknie Ustawienia programu**.
Nie sprawdza skrótu otwierającego okno ani liter w rozwiniętym menu Aplikacja.
Użyj pustego profilu testowego, polskiego interfejsu i odłączonego czujnika.

1. Otwórz **Aplikacja → Ustawienia programu**. Zanotuj zapisane wartości
   rozmiaru menu i motywu oraz użyty system i wersję Qt. Upewnij się,
   że fokus jest w oknie ustawień i obie listy są zwinięte.
2. Użyj klawiaturowego skrótu etykiety **Rozmiar menu i kart**. W polskiej
   etykiecie kod wskazuje literę **R**; użyj modyfikatora właściwego dla
   pulpitu. Fokus ma trafić na listę rozmiaru. Samo przeniesienie fokusu
   nie powinno zmieniać wybranej wartości ani wyglądu programu.
3. Analogicznie sprawdź etykietę **Motyw menu i pulpitu** (litera **M**).
   Upewnij się, że fokus trafia na listę motywu, a nie z powrotem na
   rozmiar. Dla kontroli użyj Tab, aby potwierdzić, że oba pola są
   osiągalne także bez skrótów etykiet.
4. Zamknij okno przez **Anuluj**, bez użycia **Zastosuj**. Po ponownym
   otwarciu lista rozmiaru i lista motywu mają pokazywać wartości z kroku 1.
   Jeżeli interfejs ukrywa podkreślenia lub przechwytuje skrót, zapisz osobno
   wynik skrótu i wynik nawigacji Tabem.

[Kod okna ustawień](../../src/gui/MainWindow.cpp) przypisuje obie etykiety
do właściwych list. Próby fokusu i skrótów nie wykonano w uruchomionym Qt.
