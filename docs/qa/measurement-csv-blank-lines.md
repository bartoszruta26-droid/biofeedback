# Pomiary: zgodność CSV z pustymi wierszami i zapisem Windows

W pliku statystyk CSV pierwsza linia musi być dokładnym nagłówkiem obsługiwanego formatu, a za nią musi być przynajmniej jeden wiersz danych. Puste wiersze po nagłówku są pomijane. Końce linii CRLF i początkowy znacznik UTF-8 BOM są obsługiwane, ale dodatkowa pusta linia przed nagłówkiem albo dopisana do niego spacja nie są częścią formatu.

## Próba odbiorowa, bez urządzenia i rzeczywistej kartoteki

Użyj fikcyjnej kartoteki `synthetic-empty-lines` i dwóch poniższych linii:

```csv
Pacjent,Seria,Powtorzenie,Szczyt_N,CzasDoSzczytu_s,RiseRate_N_s,FallRate_N_s,Duration_s,StartTime_s,EndTime_s,TimeInTop8_s,TimeInBottom8_s,Impuls_Ns,AvgForce_N,MedianForce_N,ModeForce_N
synthetic-empty-lines,1,1,1,2,3,4,5,6,7,8,9,10,11,12,13
```

1. Plik kontrolny zapisz jako UTF-8. Drugi plik zapisz z BOM, końcami CRLF oraz pustą linią pomiędzy nagłówkiem i danymi. Oba importy powinny dać ten sam pojedynczy wiersz statystyk.
2. Usuń wiersz danych z drugiego pliku, pozostawiając nagłówek i puste linie. Import powinien zgłosić niepowodzenie; nie jest to polecenie wyczyszczenia wcześniej załadowanych statystyk.
3. W osobnej kopii dodaj pustą linię **przed** nagłówkiem albo spację na końcu nagłówka. Oczekuj odrzucenia pliku, mimo że wiersz danych nadal istnieje.

Źródło: [parser statystyk CSV](../../include/tab/MeasurementCsv.hpp). Oczekiwania wynikają z kodu; nie uruchamiano tu Qt.
