# Odbiór CI WebUI: częściowa lista, kolejność i zdarzenia motywu

21.12.2026. Ocena dotyczy istniejących przebiegów pull requestów, nie nowej kompilacji. Dla każdej próby log po `git log -1 --format=%H` wykazał checkout próbnego scalenia. Pierwszy rodzic to `f9c6ce1c7d7c441cb0970ab9d2108ca211ff3855`, drugi to dokładny commit PR. Drzewo scalenia jest identyczne z drzewem commitu PR w każdym z trzech przypadków.

| PR | Commit PR | Checkout CI | Log WebUI | Wyniki | Zakres |
| --- | --- | --- | --- | --- | --- |
| [#1791](https://github.com/bartoszruta26-droid/biofeedback/pull/1791) | `0d804f64567c62861ddd4220e5eab4f2543483cb` | `0cc69f3b5e686a3040906c132364b3392e71fa67` | [50847494523](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50847494523/job/156935457936) | 295/295 | Trzy nowe próby wykonane: dwie częściowe listy (pusta i z jednym wpisem) oraz celowy odczyt techniczny. |
| [#1793](https://github.com/bartoszruta26-droid/biofeedback/pull/1793) | `449f7491b0ad5935c6c3685f77e09464f0e90872` | `76ec6511ec78688ecd253875fda4fa0922c42851` | [50850072923](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50850072923/job/156944435056) | 293/293 | Nowa próba sortowania po polskim tytule z remisami wykonana. |
| [#1794](https://github.com/bartoszruta26-droid/biofeedback/pull/1794) | `f4f90b74d58cc047aa1bfda2738122d607241dc6` | `aab2cd145073627a4ed49c375c736af775451cd9` | [50851803219](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50851803219/job/156950507531) | 292/292 | Trzy nowe próby w osobnym pliku pominięte przez jawne wywołanie testów w tym zadaniu. |

W każdym PR zakończyły się powodzeniem trzy osobne zadania: WebUI API client, patient-log-privacy-regression i security-regression. Nie oznacza to automatycznie wykonania nowo dodanego pliku. Dla #1794 polecenie Node wymienia wyłącznie `api-client.test.js`, `app-history.test.js` i `app-navigation.test.js`. Nie obejmuje `theme-storage-event-scope.test.js`. Lokalny pełny zestaw, zgłoszony osobno w #1794, nie jest dowodem wykonania w CI.

Nie uruchamiano przeglądarki, czytnika ekranu ani pomiarów wydajności tej instalacji. W raporcie nie ma wyniku wdrożenia ani scalenia.
