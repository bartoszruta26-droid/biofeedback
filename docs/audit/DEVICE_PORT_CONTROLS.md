# MENU-018 — Device discovery and command availability

Baseline f7cc3fd87c5dd37b2b6968659136c08567da0528. The old dashboard permitted port selection and scan while connected, enabled Connect without a port, and could silently switch to another port after removal. Automatic scanning had no application preference.

Changes: shared port widget helper, explicit choice, normalized list, selection preserved only while the same port survives, no implicit connection, connect disabled without a choice, disconnect remains available, scan and choice locked during connection. The auto-scan preference lives in program settings and is applied only on confirmation, default on for compatibility. Protocol baud remains a read-only fact; no change to firmware, calibration, acquisition, reconnect, or safety-stop policy. Qt widget regression checks discovery, duplicate/empty entries, selection disappearance, availability and disconnect. Hardware integration and actual settings-dialog persistence still need acceptance. Context7 reference: https://doc.qt.io/qt-6/qcombobox.html and https://doc.qt.io/qt-6/qtimer.html. Qt5 remains build baseline.

## Próba zapisu ustawienia automatycznego odświeżania

W profilu testowym, bez podłączania urządzeń, otwórz **Ustawienia programu → Urządzenia i komunikacja**. Ta próba sprawdza zapis ustawienia, nie listę portów ani połączenie.

1. W świeżym profilu opcja **Automatycznie odświeżaj porty USB** powinna być włączona. Odznacz ją i wybierz **Anuluj**. Otwórz ustawienia ponownie: opcja nadal powinna być włączona.
2. Odznacz ją ponownie, tym razem wybierz **Zastosuj**. Zamknij i uruchom ponownie aplikację w tym samym profilu. Opcja powinna pozostać wyłączona.
3. Włącz opcję, zastosuj zmianę i sprawdź, czy po kolejnym uruchomieniu została zachowana. Nie naciskaj **Połącz**. Zapisz system, wersję Qt i wynik obu prób po restarcie.

Kod używa klucza `devices/autoScanPorts` i zapisuje go przy **Zastosuj**, nie przy **Anuluj**. Kontrola kodu nie jest dowodem wykonania tej próby w Qt.
