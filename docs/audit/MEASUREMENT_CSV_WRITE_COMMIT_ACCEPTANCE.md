# Eksport statystyk CSV: odbiór zapisu i zatwierdzenia

**Zakres:** Desktop Qt, **Pomiary → Eksport statystyk do CSV…**.
Plan prób, nie zapis ręcznego odbioru. Użyj wyłącznie osobnego katalogu,
fikcyjnej kartoteki i syntetycznych statystyk; bez czujnika i danych pacjentów.

| Izolowany scenariusz | Oczekiwany komunikat | Oczekiwany wynik |
| --- | --- | --- |
| Błąd strumienia przed zatwierdzeniem | „Nie udało się zapisać danych CSV. Plik nie został zatwierdzony.” | Brak wywołania zatwierdzenia i brak komunikatu sukcesu. |
| Zapis strumienia ukończony, błąd zatwierdzenia | „Nie udało się zatwierdzić pliku CSV.” | Brak sukcesu; poprzedni plik testowy nie zostaje zastąpiony częściowym zapisem. |
| Zapis i zatwierdzenie ukończone | „Zapisano plik CSV ze statystykami pomiaru.” | Nowa kopia zawiera nagłówek i pełne wiersze z fikcyjnego przypadku. |

Dla obu błędów użyj kontrolowanych atrap lub wstrzyknięcia wyniku w izolowanym
harnesie. Zapisz obserwowany komunikat, etap (otwarcie, zapis lub zatwierdzenie)
i porównanie bajtowe małego wcześniejszego pliku kontrolnego. Nie wymuszaj
awarii na używanym katalogu i nie traktuj błędu otwarcia pliku jako dowodu
zaliczenia którejś z dwóch pierwszych prób. Jeśli harness nie pozwala
odrębnie wywołać obu stanów, oznacz odpowiednie próby jako niewykonane.

Punkt odniesienia: [`MeasurementTab::exportToCSV`](../../src/tab/MeasurementTab.cpp),
sprawdzenie stanu strumienia po `flush()`, osobne `commit()` i wyłączony
bezpośredni zapis zastępczy.
