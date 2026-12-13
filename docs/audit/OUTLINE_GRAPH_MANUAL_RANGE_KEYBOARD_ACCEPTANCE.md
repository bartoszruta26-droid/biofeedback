# Konspekty: klawiaturowe przejście do ręcznego zakresu Y

Otwórz **Konspekty → Wykres** w pustym profilu testowym. Nie podłączaj
czujnika, nie rozpoczynaj sesji, nie wczytuj danych i nie zmieniaj
wartości zakresu. Ta próba sprawdza dostępność pól, nie przeliczenia wykresu.

| Stan | Próba i oczekiwany wynik |
| --- | --- |
| **Autoskalowanie Y** włączone | Ustaw fokus na tym polu i naciśnij Tab. Pola **Y min [N]** i **Y max [N]** są nieaktywne; Tab powinien je pominąć. |
| **Autoskalowanie Y** wyłączone klawiszem Spacja | Po dwóch kolejnych naciśnięciach Tab fokus powinien przejść kolejno na minimum i maksimum. Shift+Tab powinien wrócić na minimum. Nie wpisuj nowych wartości. |
| Po aktywowaniu przycisku **Domyślna prezentacja** | Autoskalowanie wraca. Ponów pierwszą próbę: oba pola ręcznego zakresu znów mają być pomijane. |

Zapisz wersję Qt i kolejność faktycznie podświetlanych kontrolek. Zaznacz
oddzielnie, czy pole jest wyszarzone, czy przyjmuje fokus. Przy teście
z czytnikiem zapisz także odczytane nazwy, bez oczekiwania konkretnej
wymowy jednostki w każdym środowisku.

[Kod karty](../../src/tab/OutlineTab.cpp) potwierdza kolejność kontrolek,
włączanie pól i powrót autoskalowania. Nawigacja wymaga wykonania próby
w uruchomionym Qt; ten dokument nie odnotowuje jej zaliczenia.
