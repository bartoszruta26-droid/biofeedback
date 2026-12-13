# Desktop: gdzie działa ustawienie rozmiaru menu i kart

Przygotuj pusty profil testowy bez czujnika i otwartych sesji. Ustaw stały
motyw, aby podczas porównania nie zmieniać równocześnie kolorów.

1. W **Ustawienia programu → Wygląd i nawigacja** wybierz **Kompaktowy**
   i **Zastosuj**. Porównaj wysokość i odstępy menu, głównego paska
   zakładek oraz wewnętrznego paska w **Konspektach**.
2. Zastosuj **Wygodny**. Menu i główny pasek mają zyskać większe odstępy.
   Sprawdź, czy rozmiar kontrolek na wewnętrznym pasku nie zmienia się
   w taki sam sposób. Nie uznawaj przesunięcia całego panelu za zmianę
   rozmiaru samych wewnętrznych zakładek.
3. Sprawdź, czy podczas przełączenia pozostają otwarte ta sama karta i
   ten sam panel Konspektów. Nie uruchamiaj pomiaru ani ćwiczenia.
   Zapisz rozmiar okna, skalowanie pulpitu i wersję Qt.

[Arkusz stylów](../../include/gui/NavigationStyle.hpp) używa osobnego
selektora dla głównego paska `mainNavigationBar` i stałego stylu
pozostałych pasków. To scenariusz odbioru, nie wynik próby w Qt.
