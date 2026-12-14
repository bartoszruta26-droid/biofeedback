# Diagnostyka: kopiowanie z menu dziennika

Użyj profilu testowego bez sprzętu i rzeczywistych danych. Wprowadź w
środowisku testowym dwa fikcyjne wpisy, np. **PROBA-ALFA** i **PROBA-BETA**.
Nie kopiuj rzeczywistego dziennika ani nie używaj synchronizowanego schowka.

1. Ustaw filtr treści tak, aby był widoczny tylko **PROBA-ALFA**. Klawiszem
   Tab przejdź do dziennika. Zaznacz widoczny tekst z klawiatury.
2. Otwórz menu kontekstowe klawiszem Menu lub inną kombinacją dostępną na
   tym pulpicie. Wybierz **Kopiuj**, jeśli menu udostępnia tę akcję.
   Wklej wynik wyłącznie do lokalnego, tymczasowego edytora. Oczekiwany
   wynik: zaznaczony tekst z **PROBA-ALFA**, bez **PROBA-BETA**.
3. Ponów próbę bez zaznaczenia i sprawdź, czy nie da się skopiować
   niewidocznych wpisów. Sprawdź, że wklejanie i wycinanie nie modyfikują
   dziennika tylko do odczytu.
4. Wyczyść pole filtra, nie dziennik. Oba wpisy powinny wrócić, a stan
   historii nie powinien się zmienić. Zapisz użyty klawisz i stan fokusu
   po zamknięciu menu. Jeśli brak wywołania klawiaturą, odnotuj to osobno.

To próba kopiowania zaznaczonego tekstu, nie eksportu do pliku ani
czyszczenia historii. [Kod karty](../../src/tab/DebugTab.cpp) potwierdza
pole tylko do odczytu i odbudowę widoku po filtrze. Menu i schowka nie
sprawdzano w uruchomionym Qt.
