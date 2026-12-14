# MENU-020 — Outline graph presentation preferences and retention guard

Baseline 7bcd5f7f6af762442518abe46bd2d78454d12fca. The existing "time window" control changes retention: GraphWidget::setTimeRange calls pruneOldData. Reducing the window can discard samples from the trace/export buffer, even though its UI is located with presentation options.

Changes: name it "Okno bufora" and explain the restriction. Permit changes only while no outline session is active and the graph is empty; check in the handler as well as button availability, including the interval before the next status timer. Keep retention default 30 s, not persisted. Persist only grid and value label choices in a dedicated per-user INI settings scope, no patient data. Manual Y range is not persisted. One default-presentation button restores grid, labels, autoscale and dormant manual defaults without changing buffer retention or clearing data. Existing explicit trace-clear confirmation remains. Extend real widget regression with isolated temporary QSettings, restoration, reset, and blocked range change when samples exist.

Limitations: the graph is still a rolling buffer and may expire samples normally. It is not a permanent archive. No change to clinical algorithms, graph data storage, sample-rate settings or new games. CI and real-display acceptance pending. Context7 reference: https://doc.qt.io/qt-6/qsettings.html (served Qt6 documentation, APIs used are Qt5-compatible; no Qt6 build claim).

## Jak sprawdzić ustawienia bez zmiany danych

W testowym profilu otwórz kartę **Konspekty → Wykres**. Użyj pustego wykresu; nie podłączaj czujnika ani nie wczytuj rzeczywistych danych.

1. Wyłącz **Siatkę**, włącz **Etykiety wartości**, ustaw **Okno bufora** na **60 s** i wyłącz **Autoskalowanie Y**. Po ponownym uruchomieniu programu siatka powinna nadal być wyłączona, a etykiety włączone. Okno wraca do **30 s**, autoskalowanie jest znów włączone. Program zapamiętuje tylko siatkę i etykiety, nie ręczny zakres Y ani czas bufora.
2. Ponownie ustaw okno na **60 s** i kliknij **Domyślna prezentacja**. Siatka wraca, etykiety znikają, autoskalowanie się włącza, a okno zostaje na **60 s**. Przywrócenie prezentacji nie jest poleceniem czyszczenia wykresu. Przy kolejnym uruchomieniu powinny pozostać zapisane przywrócone wartości siatki i etykiet.

3. Gdy nie ma aktywnej sesji i wykres jest pusty, ustaw **Okno bufora** na **60 s**. Przewiń kółkiem w obu kierunkach nad wykresem: okno ma pozostać na **60 s**. W karcie **Konspekty** kółko nie zmienia okna bufora. Do zmiany służy wyłącznie pole **Okno bufora** w ustawieniach wykresu; jest zablokowane podczas sesji lub dopóki wykres zawiera próbki.

To instrukcja kontroli, nie wynik próby na pulpicie. [Kod ustawień](../../src/tab/OutlineTab.cpp) określa zakres zapisu; [test regresji](../../tests/outline_session_regression.cpp) sprawdza m.in. odczyt i przywrócenie zapisanych preferencji oraz zachowanie próbek podczas resetu.

## Anulowanie eksportu i czyszczenia przebiegu

Do próby użyj wykresu z fikcyjnymi próbkami w środowisku testowym, bez czujnika i bez kartoteki. Użyj świeżych znaczników czasu i ukończ kontrolę przed naturalnym wygaśnięciem próbek z bufora.

1. Otwórz **Wyczyść przebieg…** i wybierz **Nie** (opcja domyślna). Bez upływu czasu w buforze próbki mają zostać na wykresie. Dopiero **Tak** czyści bufor; operacja nie usuwa zapisanych sesji. Przycisk czyszczenia ma być nieaktywny podczas sesji i przy pustym wykresie.
2. Otwórz **Eksport przebiegu CSV…** i zamknij okno wyboru pliku bez zapisu. W testowym katalogu nie powinien powstać plik. Przy ponownym eksporcie zapisz plik CSV i sprawdź nagłówek `timestamp_iso8601;force_n` oraz liczbę wierszy danych. Eksport korzysta z kopii próbek z chwili otwarcia okna, nie z zawartości wykresu w chwili zatwierdzenia pliku.

To scenariusz wynikający z [procedur obsługi karty](../../src/tab/OutlineTab.cpp), a nie wynik próby w uruchomionej aplikacji.
