# Odbiór TUI: obcinanie tekstu UTF-8

[PR #1759](https://github.com/bartoszruta26-droid/biofeedback/pull/1759)
ucina tekst na ostatnim pełnym znaku, gdy końcówka zawiera niepełne
kodowanie wielobajtowe. Poniższe wyniki dotyczą wyłącznie tego PR.

- Końcówka gałęzi: `554d6d35f4b3092d753943704fa13cd4f0e9f713`.
  CI pobrało techniczne połączenie `32821a6782266f600d57d2b5cf6b883f758cfef2`
  z bazą `2dc8122a63d91d752ceb02cabb7c41e3304ad57c`. Drugim rodzicem
  jest końcówka PR; oba zmienione pliki mają identyczne bloby w obu rewizjach.
- [Linux x86-64](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50790413687/job/156738949656)
  i [ARM64](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50790413727/job/156738949560)
  zbudowały `biofeedback_tui` z nowym `src/tui/main.cpp`. Na każdej
  architekturze `ctest` zaliczył po 52/52 testów w Release i Debug,
  w tym wcześniejszy `tui_single_line_text_regression`.
- Trzy nowe przypadki w `tests/tui_text_column_acceptance.py` sprawdzono
  lokalnie. Powyższe logi nie pokazują uruchomienia tego skryptu.
  Zielone CI potwierdza kompilację i przebieg zarejestrowanych testów,
  ale nie wykonanie nowych przypadków na obu architekturach.

Nie wykonano instalacji ani próby na urządzeniu użytkownika. To nie jest
dowód scalenia z `main`.
