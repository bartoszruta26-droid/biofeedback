# Diagnostyka: znak Unicode na granicy długości wpisu

Limit dziennika to 64 jednostki UTF-16 dla typu oraz 4096 dla treści.
Część znaków, np. 🚲, zajmuje w UTF-16 dwie jednostki. Jeśli granica
wypada między nimi, nie należy zostawiać połowy znaku w treści widoku ani
w eksporcie tekstowym.

## Wynik sprawdzenia

Kod naliczania wpisów w [DebugTab.cpp](../../src/tab/DebugTab.cpp)
obecnie skraca wartość przez `QString::left(limit)`, bez wyrównania granicy
do pary UTF-16. Izolowana próba Qt 5.15.15 (`QLineEdit` z równym
limitem, sprawdzony też wynik cięcia jednostek) odtworzyła następujące
zachowanie dla obu limitów. Każdy tekst testowy zawiera wyłącznie litery
`A`, znak 🚲 i znacznik `X`.

| Liczba liter przed 🚲 | Wynik izolowanej próby | Oczekiwanie po poprawce |
| --- | --- | --- |
| Limit minus 2 | Cały znak mieści się na końcu. | Zachować cały znak. |
| Limit minus 1 | Zostaje pierwsza jednostka pary; ścisłe kodowanie do UTF-8 ją odrzuca. | Pominąć cały znak, zachować wszystkie poprzednie litery. |
| Limit | Znak nie mieści się. | Pominąć znak; nie zmieniać liter. |

W pełnej próbie akceptacyjnej wstrzyknij po jednym fikcyjnym wpisie dla
każdego przypadku, bez czujnika i bez rzeczywistych logów. Sprawdź treść
w widoku i w eksporcie. Eksport ma być poprawnym UTF-8, bez zastępczego
znaku na granicy cięcia, a każdy wpis ma pozostać jednym rekordem.
Oddzielnie sprawdź, że CR/LF i separatory Unicode nadal zamieniają się
na spacje.

Nie uruchamiano pełnej karty ani jej eksportu. Wynik sześciu prób dotyczy
odrębnego komponentu Qt i zachowania granicy UTF-16; ten dokument nie
wprowadza zmiany w aplikacji.
