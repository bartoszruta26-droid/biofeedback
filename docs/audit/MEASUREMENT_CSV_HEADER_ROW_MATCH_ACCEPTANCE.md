# Pomiary: nagłówek CSV musi pasować do wszystkich wierszy

Importer statystyk rozpoznaje dwa układy: 16 kolumn z polami `StartTime_s` i `EndTime_s` albo dawny układ 14-kolumnowy bez obu pól. Nie wystarczy usunąć samych wartości w wierszach albo samych nazw w nagłówku. Wiersz o innym układzie niż nagłówek unieważnia cały plik.

## Próba na danych fikcyjnych

Na potrzeby każdej próby użyj pustej karty **Pomiary** z fikcyjną kartoteką `synthetic-chart`, bez sprzętu. Pierwszą linię bierz z jednego z poniższych przykładów, drugą z tego samego lub drugiego przykładu:

```csv
Pacjent,Seria,Powtorzenie,Szczyt_N,CzasDoSzczytu_s,RiseRate_N_s,FallRate_N_s,Duration_s,StartTime_s,EndTime_s,TimeInTop8_s,TimeInBottom8_s,Impuls_Ns,AvgForce_N,MedianForce_N,ModeForce_N
synthetic-chart,1,1,1,2,3,4,5,6,7,8,9,10,11,12,13
```

```csv
Pacjent,Seria,Powtorzenie,Szczyt_N,CzasDoSzczytu_s,RiseRate_N_s,FallRate_N_s,Duration_s,TimeInTop8_s,TimeInBottom8_s,Impuls_Ns,AvgForce_N,MedianForce_N,ModeForce_N
synthetic-chart,1,1,1,2,3,4,5,8,9,10,11,12,13
```

- Dwa spójne pliki to próby kontrolne. W dawnym wariancie brak obu granic czasu daje zera w polach importu. Nie są to odczytane czasy.
- Zamień tylko wiersze pomiędzy plikami. Oba mieszane warianty powinny być odrzucone. W oddzielnej próbie dopisz do spójnego pliku wiersz z drugiego wariantu i zmień w nim numer powtórzenia na 2, by powtórzony numer nie był drugim powodem odrzucenia. Oczekuj odrzucenia całego pliku bez wczytania pierwszego poprawnego wiersza.

[Warunki parsera](../../include/tab/MeasurementCsv.hpp) i [regresja formatu](../../tests/measurement_csv_regression.cpp). Oczekiwane wyniki sprawdzono w źródle; nie uruchamiano importu w Qt.
