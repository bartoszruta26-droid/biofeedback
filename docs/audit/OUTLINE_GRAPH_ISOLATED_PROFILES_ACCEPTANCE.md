# Konspekty: próba siatki i etykiet w dwóch profilach testowych

Użyj dwóch odrębnych, tymczasowych profili systemowych z osobnymi
ustawieniami użytkownika, A i B. Nie używaj konta roboczego ani
rzeczywistej kartoteki. Nie podłączaj czujnika.

1. W świeżym profilu A otwórz **Konspekty → Wykres**. Sprawdź wartości
   początkowe: **Siatka** włączona, **Etykiety wartości** wyłączone.
   Zmień obie wartości na przeciwne i zamknij program.
2. W świeżym profilu B sprawdź ten sam panel. Oczekuj domyślnych wartości,
   nie ustawień A. Zapisz, czy profile rzeczywiście używają odrębnych
   lokalizacji ustawień.
3. Uruchom program ponownie w profilu A. Sprawdź, czy obie zmiany są
   nadal widoczne. Nie zmieniaj skali ani okna bufora podczas tej próby.

Próba ocenia izolację dwóch preferencji wyglądu, nie zapis danych wykresu.
[Źródło](../../src/tab/OutlineTab.cpp) używa zakresu użytkownika,
wyłącza odczyt ustawień zastępczych i określa obie wartości domyślne.
Wykonanie próby w Qt pozostaje otwarte.
