# MENU-017 — Semantic button roles across the desktop

Baseline d8107369ba38088b4d790c8d4e1170160a68589c (PR #617 reconciliation; this change depends on that branch). Share four visual action roles: primary, secondary, session stop, destructive. Stop is distinct from deletion; a destructive label never substitutes for confirmation or actual state validation. Use theme icons with native Qt fallbacks, preserve visible labels on QToolButton menus, and remove redundant symbol glyphs from outline session controls. Replace per-session inline start/stop colors with a role transition and local re-polish only when the role changes. The five core cards use the shared helper; no change to session state transitions, calibration, persistence, shortcuts or clinical algorithms. Extend existing real widget regressions for patient, outline and training roles and source guards.

Qt reference: https://doc.qt.io/qt-6/stylesheet-reference.html and https://doc.qt.io/qt-6/qstyle.html; the code uses Qt5-compatible APIs already present or standard Widgets APIs. Qt6 documentation consulted through Context7; this does not establish a successful Qt6 build. Full themes, real-display contrast, keyboard focus rendering, and comprehensive dialog/button acceptance remain separate work.

## Próba menu z innym motywem ikon

W testowym profilu Desktop, bez sprzętu i kartoteki, sprawdź menu **Zapisz…** i **Wczytaj…** w Pomiarach oraz **Plan…** w Treningu. Najpierw użyj zwykłego motywu, a potem środowiska, które nie udostępnia ikon z wybranego motywu. Nie zmieniaj w tym celu ustawień codziennego profilu.

- Nazwa każdego przycisku ma pozostać czytelna obok ikony zastępczej. **Zapisz…** i **Wczytaj…** mają być rozróżnialne bez rozpoznawania symboli.
- Przejdź klawiszem **Tab** do dostępnego menu. Otwórz je klawiaturą i zamknij **Esc** bez wyboru polecenia. Zanotuj, czy fokus wrócił do danego przycisku i czy nie otworzyło się okno wyboru pliku.

Zapisz wersję Qt, system, motyw ikon oraz wynik obu prób. [Kod przycisków](../../include/gui/NavigationStyle.hpp) ustawia tekst i ikonę obok siebie oraz przewiduje ikonę zastępczą. Sam odczyt kodu nie potwierdza renderowania ani działania klawiatury w uruchomionej aplikacji.
