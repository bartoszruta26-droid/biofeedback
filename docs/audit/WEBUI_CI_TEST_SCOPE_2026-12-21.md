# Zakres prób WebUI w CI — 21 grudnia 2026

Zadanie `webui` uruchamia `api-client.test.js`, `app-history.test.js`
i `app-navigation.test.js`, a nie wszystkie samodzielne pliki testowe.
Poniższe dwa przebiegi porównano po checkout, zawartości obu zmienionych
plików i wyniku poszczególnych prób.

| PR | HEAD / sprawdzone syntetyczne scalenie z `f9c6ce1` | Wynik zadania |
| --- | --- | --- |
| [#1778: typ identyfikatora rekordu](https://github.com/bartoszruta26-droid/biofeedback/pull/1778) | `21eb42fba97e95e963e3d3172b5a7cf8373e04c0` / `761f64f8ef6cddb603c265cf08f10da1cadd74f8` | [293/293](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50823264369/job/156851081978). W logu wprost zaliczono test błędnych typów identyfikatora. |
| [#1779: pominięcie skanu pustego wyboru](https://github.com/bartoszruta26-droid/biofeedback/pull/1779) | `e89fd52aed3fd7d340a61ecd9282b3ce07b502bf` / `5c4977748d1c02f730f38e784d938ea167fb2d1f` | [292/292](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50825827447/job/156860002626). Kod był obecny w testowanym drzewie, ale nowe `patient-selectors-placeholder.test.js` nie było częścią polecenia. |

W obu przypadkach drugi rodzic syntetycznego scalenia to właściwy HEAD;
pliki ze zmianą i testem mają identyczne bloby na HEAD oraz w drzewie
odczytanym w CI. Oba PR-y miały po trzy zielone zadania, ale pozostałe
zadania nie stanowią dowodu wykonania tych prób WebUI.

Zaliczenie `webui` dla #1779 nie potwierdza w CI licznika porównań z dwóch
prób lokalnych ani czasu działania w prawdziwej przeglądarce. Nie uruchamiano
nowego przebiegu, nie łączono PR-ów i nie wykonywano testów na realnych danych.
