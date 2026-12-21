# Biofeedback: odróżnianie awarii CI od niezaliczonego testu

Przy czerwonym CI zapisz **ostatni ukończony etap i pierwszy błąd**, a nie tylko nazwę zadania. Poniższe przypadki są historycznymi odczytami logów, nie nowymi uruchomieniami.

| PR i zadanie | Co pokazuje log | Jak raportować |
| --- | --- | --- |
| [#1710 · ASan/UBSan](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50700949117/job/156449439836), checkout `a3387c4584f8f8abcf2198b342ed2afc3ca86783` | Checkout zakończony; pobieranie indeksu APT zakończyło się HTTP 403 przed budowaniem. | **Sanitizery nie zostały uruchomione.** To nie zgłoszenie problemu przez ASan ani UBSan. |
| [#1646 · ARM64](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/49905741313/job/153804909457) | Pobranie obrazu Debiana zwróciło `unauthorized` także po dwóch ponowieniach. Brak checkoutu w tym zadaniu. | **Testów ARM64 nie wykonano**; nie przypisuj temu zadaniu commitu pobranego przez inny job ani nie wnioskuj, czy obraz działa. |
| [#1622 · core-regressions](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/49804442157/job/153444715115), checkout `07ba734288ebfb9cbc0ea401c6f0e752dc1ac533` | CTest wykonał 52 testy. Jeden nie przeszedł: `game_factory_regression`, asercja `PrecisionCraneGame::VerticalAxis`. | **51/52 testów zaliczonych.** Istnieje konkretna niezgodność, ale sam log nie dowodzi, że spowodowała ją zmiana eksportu w tym PR. |

Po błędzie infrastruktury nie zmieniaj kodu ani warunków zaliczenia na podstawie samego czerwonego wyniku. Przy ponowieniu, jeśli jest dozwolone, sprawdź dokładny checkout i czy testy doszły do końca. Przy niezaliczonej asercji zachowaj nazwę scenariusza i porównaj z bazową rewizją w tym samym środowisku, zanim przypiszesz przyczynę zmianie. Zielone zadanie z innego commitu nie zastępuje wymaganego wyniku.

Nie ponawiano żadnego zadania, nie uruchamiano urządzeń i nie zmieniano repozytoriów pakietów, dostępu do obrazów ani reguł CI.
