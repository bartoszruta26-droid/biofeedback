# Diagnostyka: szybkość portu to nie częstotliwość próbkowania

Etykieta **Szybkość portu** opisuje ustawienie transmisji portu szeregowego
w bodach, nie częstotliwość próbkowania w hercach. Nie można z niej
wyznaczyć liczby pomiarów na sekundę. Po rozłączeniu w miejscu liczby
pojawia się `---` zamiast poprzedniej wartości.

## Odbiór bez podłączania sprzętu

1. W testowej karcie z atrapą portu ustaw zadeklarowaną prędkość 115200.
   Po fikcyjnym połączeniu oczekuj `Szybkość portu: 115200 baud`.
2. Sprawdź podpowiedź i opis dostępności etykiety: oba mają wyraźnie
   odróżniać bod od częstotliwości próbkowania. Faktyczny odczyt przez
   czytnik ekranu odnotuj osobno.
3. Po fikcyjnym rozłączeniu oczekuj `Szybkość portu: ---` i niezmienionego
   opisu jednostki. Po ponownym połączeniu z inną zadeklarowaną wartością
   oczekuj nowej liczby, nie poprzedniej.

Oczekiwania wynikają z [kodu karty](../../src/tab/DebugTab.cpp).
W odizolowanej próbie Qt sprawdzono właściwości etykiety dla wartości
115200, stanu rozłączenia i wartości 9600. Kontrpróba wykryła brak opisu
dostępności mimo obecnej podpowiedzi. Nie uruchomiono całej karty,
czytnika ekranu ani portu szeregowego.
