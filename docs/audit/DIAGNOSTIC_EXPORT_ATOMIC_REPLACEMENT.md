# Diagnostyka: kiedy eksport zastępuje wcześniejszy plik

W [kodzie eksportu](../../src/tab/DebugTab.cpp) dane trafiają do
`QSaveFile`. Sukces wymaga poprawnego zapisu strumienia i zatwierdzenia
pliku przez `commit()`. Sam wybór ścieżki ani rozpoczęcie zapisu nie
potwierdzają eksportu. Ta próba dotyczy zwykłego pliku w katalogu testowym,
nie udziału sieciowego ani trwałości po utracie zasilania.

## Co sprawdziła próba lokalna

Na tymczasowym pliku zawierającym tekst „poprzedni eksport” sprawdzono
mechanizm `QSaveFile` używany przez kartę:

| Krok | Zawartość pliku docelowego |
| --- | --- |
| Zapis nowej treści do otwartego `QSaveFile`, przed `commit()` | Dotychczasowy tekst, bez zmian. |
| Anulowanie zapisu technicznego przed `commit()` | Dotychczasowy tekst, bez zmian. |
| Ponowna próba i udane `commit()` | Dokładnie nowa treść. |

Kontrpróba z bezpośrednim otwarciem pliku do zapisu wykazała, że poprzednią
treść można utracić przed potwierdzeniem całego zapisu. Nie uruchomiono
pełnej karty Diagnostyka ani dialogu wyboru pliku. Test nie symulował
awarii dysku. Anulowanie techniczne `QSaveFile` nie jest kliknięciem
„Anuluj” w oknie wyboru ścieżki.

## Ręczny odbiór karty

Użyj fikcyjnych wpisów w profilu testowym. Wskaż istniejący tymczasowy plik
i potwierdź nadpisanie. Po udanym eksporcie ma zawierać tylko bieżący
eksport widocznych wpisów. W osobnej próbie anuluj wybór ścieżki;
poprzednie bajty pliku muszą pozostać bez zmian. Ten scenariusz ręczny
pozostaje do wykonania.
