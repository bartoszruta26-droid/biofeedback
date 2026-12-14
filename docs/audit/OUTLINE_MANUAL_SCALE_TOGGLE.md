# Konspekty: przełączenie skali Y a przywrócenie domyślnej prezentacji

W pustym lokalnym profilu testowym otwórz **Konspekty → Wykres**. Nie podłączaj czujnika, nie uruchamiaj sesji i nie zmieniaj **Okna bufora**.

1. Wyłącz **Autoskalowanie Y** i ustaw dowolną poprawną testową parę granic inną niż domyślna. Zatwierdź oba pola i odczytaj wartości.
2. Włącz autoskalowanie. Pola granic mają stać się nieaktywne. Wyłącz autoskalowanie ponownie w tym samym oknie: powinna wrócić ta sama ręczna para, a nie wartości wyliczone automatycznie.
3. Kliknij **Domyślna prezentacja**. Wróci autoskalowanie. Wyłącz je ponownie i sprawdź, czy pola ręczne pokazują **0 i 100**. Te liczby to domyślne granice prezentacji, a nie parametry prowadzenia pomiaru.

Próba porównuje zmianę trybu z resetem ustawień na tej samej karcie. Nie wykazuje zachowania po ponownym uruchomieniu programu. [Kod obsługi przełącznika i resetu](../../src/tab/OutlineTab.cpp) potwierdza rozdzielenie zachowań; nie uruchamiano Qt.
