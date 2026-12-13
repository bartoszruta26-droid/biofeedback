# Desktop: zamknięcie okna a niezastosowane ustawienia

Próba używa odizolowanego profilu Qt Desktop, w zwykłym oknie, bez aktywnej
sesji, kartotek i podłączonych urządzeń. Oddziela zapis geometrii okna od
zatwierdzenia ustawień wyglądu.

1. Otwórz **Aplikacja → Ustawienia programu**, zapisz aktualny motyw i
   rozmiar menu i kart, a następnie zamknij okno ustawień bez zmian.
2. Zmień rozmiar głównego okna na łatwy do rozpoznania. Otwórz ustawienia
   ponownie, wybierz inny motyw i rozmiar menu, ale nie klikaj **Zastosuj**.
   Zostaw okno ustawień otwarte.
3. Wróć do głównego okna i zamknij aplikację. Jeśli nie zakończyła się,
   odnotuj stan zamiast zakładać, że nastąpił zapis. Po ponownym
   uruchomieniu sprawdź oddzielnie rozmiar okna i oba pola ustawień.
   Rozmiar okna ma się odtworzyć, a pola mają pokazywać ostatnie
   zastosowane wartości, nie niezapisany szkic.
4. Jeśli menedżer okien wymusza położenie lub ogranicza rozmiar, zapisz
   tę obserwację niezależnie. Scenariusz nie wymaga zgodności położenia
   co do piksela ani nie dotyczy trybu pełnoekranowego.

W [kodzie](../../src/gui/MainWindow.cpp) `saveSettings` zapisuje
`window/size` i `window/position`; wybory wyglądu zapisuje osobno
obsługa **Zastosuj**. Potwierdzono rozdzielenie w kodzie; aplikacji Qt
nie uruchomiono.
