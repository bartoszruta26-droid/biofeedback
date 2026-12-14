# Diagnostyka: czego szuka filtr i co zachowuje eksport tekstowy

Karta **Diagnostyka** przechowuje treść pojedynczego wpisu do 4096 jednostek
tekstu Qt (dla znaków ASCII to 4096 znaków), a typ wpisu do 64. Po skróceniu
znaki CR, LF i separatory Unicode U+2028/U+2029 zastępuje spacjami. Para
CRLF daje dwie spacje. Dzięki temu wpis jest jednym rekordem, nawet jeśli
długi tekst zawija się w oknie. Licznik nie liczy wizualnych wierszy.

Filtr szuka w tak zachowanej treści. Fragmentu odciętego na końcu wpisu
nie odnajdzie także filtr **Wszystkie**, a eksport widoku go nie odzyska.
Plik tekstowy odwzorowuje treść widoczną w karcie, nie pełną wiadomość
pierwotną ani wszystkie dane z innych dzienników aplikacji.

## Próba na fikcyjnych wpisach

W pustym, odizolowanym teście karty wprowadź jako **jeden** komunikat
`INFO` tekst `ALFA`, potem CRLF, potem `BETA`. Wpisz do filtra dokładnie
`ALFA  BETA` (dwie spacje); oczekuj wyniku **1 / 1** i obu słów
w wyeksportowanym wpisie. Nie używaj rzeczywistych logów.

Na osobnym pustym buforze dodaj komunikat złożony z 4096 liter ASCII
`A` i końcówki `KONIEC-PROBY`. Szukanie końcówki ma dać **0 / 1**;
po wyczyszczeniu filtra zostaje **1 / 1**. Oczekuj, że eksport z widocznym
wpisem nie zawiera końcówki. To odcięcie tekstu jednego wpisu, a nie
wyparcie całego wpisu z bufora.

[Implementacja](../../src/tab/DebugTab.cpp) i [opis
karty](DIAGNOSTIC_CARD_MENU.md) stanowią podstawę oczekiwań. Scenariusz
sprawdzono źródłowo; nie wykonano go w Qt.
