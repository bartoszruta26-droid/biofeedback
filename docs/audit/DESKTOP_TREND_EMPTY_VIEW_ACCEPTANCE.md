# Pomiary: brak wybranej kartoteki a brak zapisanych sesji

Sprawdź pole **Pokaż trendy** na karcie **Pomiary** w odizolowanym
profilu testowym. Odłącz sprzęt i nie importuj danych. To próba
opcji widoku, nie pomiaru ani oceny klinicznej.

1. Bez wybranej kartoteki włącz **Pokaż trendy**. W panelu powinna
   pojawić się instrukcja wyboru kartoteki, a nie informacja o braku
   pomiarów dla konkretnego pacjenta.
2. W osobnym przebiegu wybierz wyłącznie fikcyjną kartotekę, do której
   nie zapisano żadnej sesji. Przy widocznych trendach oczekuj komunikatu
   o braku zapisanych sesji. Nie uznawaj tego komunikatu za informację
   o stanie połączenia ze sprzętem.
3. Wyłącz i ponownie włącz **Pokaż trendy** w każdym stanie. Sprawdź,
   czy znika tylko panel i czy po ponownym otwarciu wraca komunikat
   odpowiadający aktualnemu wyborowi. Nie zatwierdzaj resetu ani usunięcia.

Zapisz oddzielnie widoczność panelu i jego tekst. Jeśli instancja nie ma
fikcyjnej kartoteki bez sesji, oznacz drugi wariant jako niewykonany.

Podstawa: [obsługa widoku trendów](../../src/tab/MeasurementTab.cpp),
metody `onShowTrends`, `loadPatientTrends` i `updateTrendsView`.
Warianty potwierdzono w źródle. Nie uruchamiano Qt ani urządzeń.
