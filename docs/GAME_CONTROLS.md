# Instrukcja sterowania grami Biofeedback

> Dokument opisuje sterowanie zaimplementowane w gałęzi main. Jedynym urządzeniem wejściowym podczas rozgrywki jest tensometr/HX711. Klawiatura, mysz, ekran dotykowy i gamepad nie sterują grą. Działania specjalne są wywoływane gestami siły albo automatycznie przez zegar gry.

## Mapa kampanii i nauka sterowania

Na karcie Gry otwórz **Mapę kampanii**. Cztery rozdziały obejmują 20 misji. Zaznaczona jest pierwsza nieukończona misja. Możesz swobodnie zmienić kolejność, wybrać **Graj** albo **Ćwicz sterowanie**. Kolumny pokazują progi brązu, srebra i złota. Aby zdobyć medal, osiągnij próg w jednej rozgrywce. Najwyższy wynik jest lokalny dla gry na tym koncie systemowym, wspólny dla poziomów trudności i użytkowników aplikacji. Nie służy do oceny wyników leczenia.

Każda misja ma trzy cele fabularne i finał. Wybierz **Graj**, aby obejrzeć wprowadzenie trwające 2,6 s. W tym czasie symulacja stoi, a kontrola świeżości sygnału pozostaje aktywna. W profilu wydajności ilustracja pozostaje nieruchoma. Samouczek pomija wprowadzenie.

Etapy wymagają kolejno zdobycia równowartości jednego, dwóch i trzech progów brązu. Utrata punktów zmniejsza postęp bieżącego etapu do minimum zera. Po ukończeniu etapu kolejny zaczyna się od zera, bez przenoszenia nadwyżki. Zapis obejmuje ukończone etapy, niezależnie od medali. Po ponownym uruchomieniu gry nieukończony etap zaczynasz od początku. Postęp jest wspólny dla lokalnego konta aplikacji. Kampania dotyczy treningu swobodnego i nie zmienia czasu ćwiczeń w planach ani konspektach.

### Przeszkody fabularne

W grze swobodnej każdy nieukończony etap zaczyna się próbą sterowania. Po wprowadzeniu lub samouczku prowadź biały znacznik do zielonego pola. Pasek pod torem pokazuje czas utrzymania nacisku. Podczas próby symulacja planszy stoi. Nie tracisz życia i nie zdobywasz punktów. Przejdź ostatnią bramkę neutralną, aby wznowić grę i zdobyć punkty wymagane na danym etapie.

- **Zamek** wymaga stałego nacisku przez 240, 320 lub 400 ms.
- **Slalom** prowadzi przez dwie, trzy lub cztery naprzemienne bramki.
- **Impulsy** wymagają od jednego do trzech cykli nacisku i zwolnienia.
- **Ruchome okno** wymaga podążania za przesuwającym się celem.
- **Czerwona strefa** zeruje postęp próby po przekroczeniu granicy. Pozostawanie poza zielonym polem przerywa bieżące odliczanie.

Każda gra korzysta z trzech różnych prób. W Car Race kolejno pokonujesz slalom, utrzymujesz środkowy pas i śledzisz ruchome okno. W Mario kolejność to impuls, zamek i slalom. W przypadku utraty sygnału nadal obowiązuje wstrzymanie całej gry. Konspekty i planowane ćwiczenia nie otrzymują dodatkowych przeszkód.

**Samouczek z czujnikiem** pokazuje bieżący nacisk i wymagany zakres. Ustaw pozycję początkową, utrzymaj wskazany poziom przez podany czas i wróć do strefy neutralnej. Wyjście z zakresu zeruje czas bieżącego kroku. Po trzecim kroku rozpoczyna się gra. Podczas nauki plansza stoi i nie zdobywasz punktów. Przycisk **Pomiń naukę** pozwala przejść do gry.

W treningu swobodnym można włączyć **Dźwięk**. Krótkie sygnały towarzyszą etapom nauki i medalom. W Rhythm Force dodatkowy impuls jest wyzwalany przez zegar gry na każdym uderzeniu, z akcentem co czwarte. Odtwarzanie wymaga programu aplay z pakietu alsa-utils i działającego wyjścia audio. Opóźnienie zależy od systemu dźwiękowego. Gra nie czeka na zakończenie dźwięku. W razie zajętego odtwarzacza pomija sygnał. Domyślnie dźwięk jest wyłączony.

## Trening swobodny

Na karcie Gry wybierz grę i przycisk **Trening swobodny**. Nie trzeba tworzyć planu. Podłącz skalibrowany czujnik, określ zakres i obserwuj podpowiedź oraz miernik nacisku. Przycisk **Zakończ trening swobodny** zamyka okno bez zaliczenia ćwiczenia. Po utracie sygnału zamknij grę i uruchom ją ponownie po przywróceniu świeżych pomiarów.

Gry z regulacją trudności zapamiętują poziom startowy oddzielnie dla każdej gry w lokalnych ustawieniach aplikacji. Zmiany automatyczne w czasie rundy nie nadpisują wyboru. Długość gestu na wejściu jest liczona z czasu odbioru próbek. Czas reakcji w Reaction Force nadal pochodzi z symulacji i nie uwzględnia opóźnienia ekranu.

## Profile grafiki na Raspberry Pi

Przed uruchomieniem programu ustaw zmienną środowiskową `BIOFEEDBACK_GRAPHICS_PROFILE`.

| Wartość | Limit żądań odświeżenia | Szczegółowość początkowa |
| --- | ---: | --- |
| `performance` | 30 Hz | podstawowa, ograniczone wygładzanie |
| `balanced` | 60 Hz | średnia, wygładzanie włączone |
| `quality` | 120 Hz | pełna, dla 90 Hz ustaw też `BIOFEEDBACK_GAME_FPS=90` |

Profile domyślnie reagują na temperaturę i obciążenie. Zmienna `BIOFEEDBACK_ADAPTIVE_GRAPHICS=0` wyłącza automatyczną redukcję. Bez profilu obowiązują wcześniejsze ustawienia. Podane limity nie gwarantują liczby wyświetlanych klatek.

Porównanie na pulpicie docelowego Pi wykonaj po zbudowaniu testów, z rozmiarem właściwym dla obszaru gry. Przykład dla 1280 × 720, z katalogu repozytorium

```sh
python3 tools/compare_game_gl.py ./build/game_factory_regression --size 1280x720 --repeats 3 > pi4-render.json
export BIOFEEDBACK_GL_PROFILE="$PWD/pi4-render.json"
export BIOFEEDBACK_GAME_GL=auto
```

Powtórz pomiar po zmianie sprzętu lub grafiki. Wybór OpenGL zależy od wyników dla konkretnej gry i dopasowania profilu V3D. Porównanie nie mierzy opóźnienia fizycznego toru HX711.

## Zakres sterowania

W treningu 100% oznacza dodatnią siłę celu ćwiczenia. W konspekcie i przy osobnym uruchomieniu gry wpisz zakres w niutonach przed startem. Wartość początkowa 150 N odtwarza poprzednią skalę programu i nie stanowi zalecenia. Aby zachować identyczną czułość, użyj tej samej wartości w obu miejscach.

W Archer liczy się wysokość strzały przy przecięciu osi tarczy. W Force Maze przejedź przez środek korytarza, by zebrać kryształ. W Balance Tower środek masy fragmentu wieży musi pozostawać nad polem styku na każdym piętrze.

## Zasady wspólne

1. Wybierz grę w module treningowym i uruchom ją przyciskiem **Start**.
2. Jeżeli gra korzysta z tensometru/HX711, podłącz urządzenie i sprawdź, czy aplikacja odbiera aktualne próbki. Wartość siły jest interpretowana zgodnie z mechaniką konkretnej gry — nie każda gra używa jej w ten sam sposób.
3. Wszystkie ruchy, gesty i akcje rozgrywki muszą wynikać z jednego strumienia tensometru. W grach z automatycznym działaniem (np. ogień) świeży sygnał uzbraja automatykę; utrata sygnału ją zatrzymuje.
4. **Pauza**, **wznowienie**, **zatrzymanie** i **reset** są obsługiwane przez wspólny interfejs modułu treningowego/silnika gry, a nie przez uniwersalny skrót klawiszowy.
5. Jeżeli gra pokazuje komunikat o braku połączenia z czujnikiem, sprawdź połączenie urządzenia i strumień pomiarowy. Nie traktuj braku sygnału jako wartości zerowej ani jako polecenia wykonania ruchu.
6. Po zmianie gry lub ponownym uruchomieniu sprawdź, czy gra rozpoczęła nową sesję i czy wynik/życia zostały zresetowane zgodnie z mechaniką gry.
7. Silnik gier ma docelowy krok symulacji 240 Hz i żąda odświeżania w odstępach około 4 ms. Renderowanie używa lekkiej grafiki pikselowej, z adaptacyjnym wygładzaniem krawędzi. Rzeczywista liczba wyświetlonych klatek zależy od odświeżania monitora, kompozytora pulpitu i obciążenia Raspberry Pi 4; 90 Hz wymaga również odpowiedniego trybu wyświetlacza.
8. Automatyczne strzały w Archer i Scorched Earth wymagają świeżych próbek tensometru. Po utracie sygnału odliczanie jest wstrzymywane i rozpoczyna się ponownie po odzyskaniu pomiaru.

## Sterowanie poszczególnymi grami

### 1. Sinus Force Trainer

W trybach sinus, tangens, kotangens, trapez i funkcje mieszane strzałka wskazuje korektę bieżącego nacisku po kalibracji. Podany zakres dotyczy aktualnego położenia bramki. Gdy zobaczysz „Utrzymaj”, pozostaw nacisk w tym zakresie i poczekaj na kursor. Punkty zależą od położenia kursora.

**Cel:** prowadź kursor położenia siły do ruchomego punktu celu, w miejscu pionowej linii przerywanej.

- **Tensometr/HX711:** jedyny kontroler. Skalibrowana siła 0–100% płynnie ustawia pionowe położenie kursora; brak świeżej próbki przez ponad 350 ms zatrzymuje naliczanie wyniku i zeruje serię.
- **Przebieg celu:** pięć ustawianych przed sesją trybów: sinusoidalny, trójkątny, łagodne plateau, piłokształtny i impulsowy. Obszar tolerancji podąża za wybranym przebiegiem.
- **Punktacja:** wynik rośnie za utrzymanie kursora w paśmie celu; dokładność zwiększa liczbę punktów, seria rośnie wraz z czasem trafienia, a utrzymanie dokładności co najmniej 90% przez 3 i 5 sekund uruchamia premie precyzji.
- **Rekord serii:** HUD pokazuje bieżącą oraz najlepszą serię w sesji.
- **Panel przed sesją:** wybór przebiegu celu, poziom trudności 1–5 oraz automatyczna zmiana trudności. Kalibracja zakresu siły jest odrębną procedurą pomiarową i nie jest częścią tego panelu. Podczas rozgrywki wejściem pozostaje wyłącznie tensometr.

### 2. Tan Force Trainer (Tangens)

**Cel:** dopasuj pionowe położenie kursora do punktu celu na wykresie tangensa, w miejscu pionowej linii przerywanej.

- **Tensometr:** reguluje położenie kursora w pionie. Koryguj nacisk, aby turkusowy kursor pokrywał się z punktem celu.
- **Asymptoty:** wykres tangensa zawiera nieciągłości. Przerwy na wykresie są zamierzone — nie oznaczają błędu renderowania. Nie próbuj „przeskakiwać” przez asymptotę gwałtownym ruchem siły.
- **Wskaźniki:** siła, poziom, tolerancja, wynik i oznaczenie trafienia.
- **Ustawienia:** poziom trudności, ostrość przebiegu, kalibrację i automatyczną trudność zmienia się w panelu ustawień. Podczas rozgrywki wejściem pozostaje wyłącznie tensometr.

### 3. Pong Force Trainer

Przed serwisem strzałka pokazuje kierunek lotu. Na poziomach trudności 1 i 2 znacznik przy lewej paletce uwzględnia odbicia od ścian i prąd pionowy. Złota kreska wskazuje miejsce dojazdu, a zielona kropka oznacza, że paletka jest na przewidywanym torze piłki. Przy włączonych utrudnieniach prognoza obejmuje ostatnie dwie sekundy przed kontaktem.

**Cel:** odbijaj piłkę lewą paletką i zdobywaj punkty przeciwko paletce sterowanej przez komputer.

- **Tensometr:** zmienia pionowe położenie lewej paletki. Reguluj nacisk, aby ustawić paletkę na torze piłki.
- **Skalowanie:** wymiary paletek i piłki oraz prędkości są odniesione do logicznego pola gry 640×480. Rozdzielczość HD nie zmniejsza względnej szerokości paletki ani nie zwiększa względnej prędkości piłki.
- **Wskaźniki:** wynik gracza i przeciwnika, siła wejściowa oraz poziom trudności.
- **Sterowanie:** położenie lewej paletki wyznacza wyłącznie tensometr.
- **Punktacja:** punkt gracza jest naliczany po tym, gdy piłka minie stronę przeciwnika; odbicia od paletek i ścian nie są punktami.

### 4. Arkanoid

Po utracie życia masz sekundę na ustawienie paletki z piłką. Brak świeżego sygnału zatrzymuje odliczanie. Przesuń paletkę na lewo od środka, aby serwować w prawo, lub na prawo, aby serwować w lewo. W środkowych 10% planszy kierunek pozostaje bez zmian. Strzałka pokazuje aktualny wybór.

Na poziomach trudności 1 i 2 po minięciu ostatniego aktywnego rzędu klocków złota kreska wskazuje przewidywane miejsce powrotu piłki. Gdy paletka znajdzie się na jej torze, zobaczysz zieloną kropkę. Prognoza uwzględnia boczny dryf i przy włączonych utrudnieniach obejmuje ostatnie dwie sekundy lotu.

**Cel:** odbijaj piłkę paletką i rozbijaj wszystkie klocki.

- **Tensometr:** steruje poziomym położeniem paletki. Zmieniaj nacisk, aby przesuwać paletkę pod piłkę.
- **Wskaźniki:** wynik, poziom, liczba żyć i trudność.
- **Skalowanie:** paletka, piłka i klocki zachowują proporcje przy zmianie rozdzielczości.
- **Trudność:** prędkość piłki rośnie łagodnie, a paletka pozostaje szeroka również na ekranach HD.
- **Punktacja:** trafienie w klocek daje punkty; klocki wymagające kilku trafień mogą pozostać aktywne po pierwszym uderzeniu.
- **Sterowanie:** paletka jest sterowana wyłącznie tensometrem.

### 5. Flappy Bird

Żółte kreski wyznaczają dopuszczalną wysokość środka ptaka przy wejściu w szczelinę. Zielona klamra oznacza, że wysokość jest teraz dobra. Utrzymaj ją do minięcia przeszkody. Przed kolejnym skokiem zwolnij nacisk do 8% lub mniej.

Przed startem zwolnij nacisk do 8% lub mniej. Lot rozpocznie się dopiero po pierwszym impulsie co najmniej 12%. Po pauzie lub przerwie w sygnale powyżej 350 ms wróć do 8% lub mniej. Lot zostanie wznowiony bez wymuszonego skoku.

**Cel:** przeprowadź ptaka przez szczeliny między przeszkodami, unikając zderzeń.

- **Tensometr:** krótki nacisk wywołuje skok ptaka. Skok jest wyzwalany przejściem z braku nacisku do nacisku, a nie samym ciągłym utrzymywaniem sygnału.
- **Praktyka:** naciskaj krótko i rytmicznie. Długie przytrzymanie nie powinno być traktowane jako seria niezależnych skoków.
- **Wskaźniki:** wynik, siła, poziom, prędkość gry i liczba miniętych przeszkód.
- **Sterowanie:** skok jest wywoływany wyłącznie impulsem tensometru. Każdy nowy skok wymaga zwolnienia nacisku i ponownego przekroczenia progu aktywacji. Klawiatura i mysz nie wywołują skoku.

### 6. Mario Run

Na starcie, po pauzie i po przerwie w sygnale powyżej 350 ms zwolnij nacisk do 20% lub mniej. Do tego czasu trasa oraz przeszkody pozostają nieruchome. Przerwane ładowanie skoku zostaje anulowane.

<!-- Aktualizacja dokumentacji po wyrównaniu bazowej regresji silnika 240 Hz. -->

**Cel:** przebiegaj kolejne poziomy, omijaj przeszkody, pokonuj przeciwników, zbieraj monety i premie. Sceneria przewija się wielowarstwowo, a tempo oraz częstotliwość przeciwników rosną wraz z poziomem.

- **Tensometr/HX711:** jedyny kontroler. Nacisk co najmniej 30% rozpoczyna ładowanie skoku, spadek poniżej 20% wykonuje skok; ponowne przekroczenie progu w powietrzu wykonuje pojedynczy podwójny skok. Histereza chroni przed drganiami progu.
- **Goombasy:** chodzą po podłożu. Lądowanie na nich od góry podczas opadania eliminuje przeciwnika i daje 200 punktów; kontakt z boku odbiera życie.
- **Rośliny piranie:** okresowo wysuwają się z rur. Aktywna roślina odbiera życie przy kontakcie.
- **Życia i ochrona:** trzy życia na start; trafienie odbiera jedno życie i uruchamia 1,6 s ochrony. Po utracie ostatniego życia rozgrywka kończy się.
- **Monety:** złote monety nad trasą dają 50 punktów, a seria zbiorów zwiększa premię do 150 punktów.
- **Gwiazda:** rzadka premia daje 5 s nietykalności i dodatkowe punkty.
- **Otoczenie:** parallax gór, wzgórz, drzew i podłoża; animowane chmury, ptaki, słońce, monety i gwiazda.
- **Wskaźniki:** wynik, życia, monety, poziom, postęp do kolejnego poziomu, pasek ładowania i czas ochrony.
- **Sterowanie:** tylko tensometr/HX711; klawiatura, mysz i ekran dotykowy nie sterują rozgrywką.

### 7. Car Race

**Cel:** prowadź samochód przez trzy pasy, omijaj ruch uliczny, utrzymuj serię bezkolizyjnych minięć i rozsądnie wykorzystuj dopalacz.

- **Tensometr:** wybiera pas na podstawie wartości siły: niska wartość — lewy pas, środkowa — pas środkowy, wysoka — prawy pas. Sygnał jest filtrowany, a progi histerezy ograniczają przypadkowe przełączanie przy wahaniach pomiaru.
- **Dopalacz gestem:** przytrzymaj siłę na poziomie co najmniej 95% przez 0,25–1,2 s, a następnie zwolnij do 60% lub mniej. Samochód zachowuje dotychczasowy pas w trakcie gestu; po jego zakończeniu zwykłe mapowanie siły ponownie wybiera pas. Dopalacz działa przez 1,8 s i ma 5 s odnowienia. W trakcie odnowienia nacisk od 95% służy do skrętu w prawo.
- **Płynność kierowania:** samochód wizualnie dojeżdża do wybranego pasa z krótką animacją. Kolizje i zbieranie żetonów podążają za ruchem samochodu.
- **Dopalacz:** przez 1,8 s zwiększa prędkość ruchu planszy. Po użyciu obowiązuje 5 s odnowienia; pasek HUD pokazuje stopień gotowości. Animowany płomień za samochodem sygnalizuje aktywne przyspieszenie.
- **Punktacja:** punkty są przyznawane za pokonany dystans oraz za bezpieczne minięcie pojazdu. Kolejne bezkolizyjne minięcia budują serię i zwiększają premię punktową. Kolizja zeruje serię.
- **Żetony dopalacza:** co kilka pojazdów pojawia się złoty żeton. Zebranie go daje 25 punktów i skraca czas odnowienia dopalacza o 2 sekundy. Żetony trzeba zebrać, przejeżdżając przez ich pas.
- **Kolizje:** zderzenie odbiera jedno życie. Po uderzeniu działa ochrona przez 1,1 s; licznik pokazuje pozostały czas ochrony. Kontakt w tym czasie nie odbiera życia, nie przerywa serii i nie daje punktów za minięcie.
- **Animacja i perspektywa:** tło ma kilka warstw przesuwających się z różną prędkością. Odległe pasma krajobrazu poruszają się wolniej niż drzewa przy drodze; znaczniki pobocza i przerywane linie pasa przesuwają się w rytmie prędkości, a ich rozmiar rośnie ku dolnej krawędzi ekranu. Koła, zawieszenie, światła pojazdów i płomień dopalacza są animowane.
- **Wskaźniki:** wynik, dystans, prędkość, liczba żyć, poziom trudności, liczba zebranych żetonów, seria minięć i pasek gotowości dopalacza. Po utracie wszystkich żyć pojawia się ekran końca gry.
- **Wskazówka:** planuj zmianę pasa z wyprzedzeniem. Nie zmieniaj pasa w ostatniej chwili, gdy pojazd jest już blisko dolnej części ekranu.

### 8. Archer Force Trainer

Żółty pierścień pokazuje wysokość, na której strzała przy obecnym kącie przetnie pionową oś tarczy. Tarcza może się do tego czasu przesunąć.

**Cel:** ćwicz precyzję celowania, przewidywanie toru balistycznego i synchronizację strzału z ruchem celu.

- **Tensometr/HX711:** jest jedynym kontrolerem celowania. Wartość siły 0–100% ustawia kąt łuku; nie ma alternatywnego sterowania klawiaturą ani myszą.
- **Automatyczny strzał:** po uzyskaniu świeżego sygnału pierwszy strzał następuje po 2,4 s, a następne co 2,4 s. Po utracie sygnału odliczanie zostaje wyzerowane; klawisz spacji nie wyzwala strzału.
- **Tor lotu:** kropkowana linia pokazuje przewidywany tor strzały z uwzględnieniem grawitacji i bieżącego kąta. Jest wskazówką, a poruszający się cel może zmienić położenie przed trafieniem.
- **Strefy celu:** zewnętrzna część tarczy daje 10 punktów, środkowa 20, a środek 30. Trafienie zwiększa prędkość celu, maksymalnie do 150 jednostek na sekundę.
- **Statystyki:** wynik, kąt celowania, łączna liczba oddanych strzałów, trafień, pudeł i strzał w locie.
- **Ograniczenia:** jednocześnie może istnieć maksymalnie 8 aktywnych strzał. Strzała, która opuści planszę, jest liczona jako pudło.
- **Praktyka:** obserwuj kropkowany tor lotu i ruch celu. Utrzymuj tensometr na wartości odpowiadającej potrzebnemu kątowi; strzał zostanie oddany automatycznie po upływie czasu.

### 9. Galaga

**Cel:** steruj statkiem, niszcz kolejne formacje przeciwników, zbieraj ulepszenia i unikaj wrogiego ostrzału.

- **Tensometr:** ustawia poziome położenie statku w obrębie planszy. Wartość 0–100% odpowiada położeniu od lewej do prawej krawędzi.
- **Automatyczny ogień:** przy świeżym sygnale tensometru statek oddaje strzał co 0,30 s. Po utracie sygnału ogień zostaje zatrzymany.
- **Impuls EMP gestem:** przytrzymaj co najmniej 95% siły przez 0,35–1,2 s, a następnie zwolnij do 30% lub mniej. Gest zużywa jeden ładunek EMP. Na początku sesji dostępne są 2 ładunki; po ukończeniu fali przywracany jest 1, maksymalnie do 4.
- Podczas gestu licznik podpowiada, kiedy zwolnić nacisk. Bez ładunków EMP nacisk od 95% nadal steruje statkiem i nie przerywa automatycznego ognia.
- **Efekt EMP:** usuwa aktywne pociski przeciwników i zadaje jedno uszkodzenie każdemu aktywnemu przeciwnikowi. Ładunki są ograniczone; ich stan jest widoczny w HUD.
- **Ulepszenia:** co piąty pokonany przeciwnik może pozostawić premię. Niebieska premia daje potrójny strzał, zielona uruchamia osłonę, a żółta zwiększa szybkostrzelność. Premie zbiera się przez zetknięcie statku z opadającym symbolem.
- **Punktacja i seria:** kolejne eliminacje w krótkim odstępie zwiększają premię punktową. Seria wygasa po przerwie.
- **Trudność:** następne fale zwiększają liczebność i wytrzymałość części przeciwników oraz tempo ostrzału. Ukończenie fali daje premię punktową i dodatkowy ładunek EMP.
- **Ochrona:** po trafieniu statek otrzymuje krótką ochronę przed kolejnym uszkodzeniem. Zebrana osłona pochłania następne trafienie.
- **Wskaźniki:** wynik, numer fali, życia, ładunki EMP, seria eliminacji i aktywne ulepszenie.

### 10. Scorched Earth

Żółte punkty pokazują pierwsze 0,9 s lotu przy obecnym kącie i wietrze. Podmuch może się zmienić. Odliczanie widać tylko podczas celowania. Po strzale sprawdź poprzedni kąt i wynik. Przy zmianie kąta pamiętaj, że większy kąt nie zawsze wydłuża lot w poziomie.

**Cel:** w turowej rozgrywce artyleryjskiej traf przeciwnika, ustawiając kąt działa tensometrem i uwzględniając wiatr.

- **Tensometr:** jest jedynym kontrolerem kąta działa. Siła strzału jest stała i zbalansowana; żadna klawiatura, mysz ani ekran dotykowy nie sterują rozgrywką.
- **Automatyczny strzał:** świeży sygnał tensometru uzbraja odliczanie 2 s w turze gracza; po utracie sygnału odliczanie jest zerowane. Siła i kąt pocisku zależą od ustawionej mechaniki gry i aktualnej próbki siły.
- **Wskaźniki:** zdrowie obu czołgów, runda, wynik i aktualny wiatr.
- **Wskazówka:** wiatr wpływa na tor pocisku. Po strzale poczekaj na zakończenie lotu i ruch przeciwnika; następna tura gracza rozpoczyna nowe dwusekundowe odliczanie.

## Skrócona tabela sterowania

| Gra | Tensometr | Automatyka / dodatkowe sterowanie |
|---|---|---|
| Sinus | pionowe położenie kursora względem celu | brak skrótów gry |
| Tangens | pionowe położenie kursora względem celu | brak skrótów gry |
| Pong | pionowe położenie lewej paletki | brak skrótów gry |
| Arkanoid | poziome położenie paletki | brak skrótów gry |
| Flappy Bird | impuls skoku po przekroczeniu progu | brak dodatkowego wejścia |
| Mario Run | przytrzymanie ładuje skok, zwolnienie wykonuje skok | brak skrótów skoku |
| Car Race | wybór jednego z trzech pasów | gest 95% i zwolnienie — dopalacz |
| Archer | kąt celowania 0–100% | automatyczny strzał co 2,4 s |
| Galaga | pozioma pozycja statku | automatyczny ogień, gest 95% i zwolnienie — EMP |
| Scorched Earth | kąt działa | automatyczny strzał po 2 s |
| Precision Crane | aktualna oś: pozycja wózka lub wysokość haka | gesty chwytu/zwolnienia i zmiany osi |
| Reaction Force | impuls siły w paśmie celu | czas reakcji, automatyczny harmonogram bodźców |

## Uwaga o wersjach i rozszerzeniach

Wszystkie parametry konfiguracyjne (np. trudność, kalibracja, tryb fali i preferowana ręka) należy zmieniać w interfejsie ustawień poza samą rozgrywką. Żadna gra nie może wymagać klawiatury ani myszy do wykonania ruchu lub akcji.

Przy zmianie sterowania w kodzie należy zaktualizować ten plik oraz teksty instruktażowe wyświetlane bezpośrednio w grze. Każdy skrót powinien mieć test regresyjny, a opis powinien odpowiadać faktycznej implementacji.


### 11. Precision Crane — Precyzyjny dźwig

**Cel:** przenieś ładunek z miejsca odbioru do oznaczonej strefy i odłóż go precyzyjnie.

- **Jedyny kontroler:** jeden tensometr/HX711, skalibrowany do zakresu siły 0–100%.
- **Ruch poziomy i pionowy:** roboczy zakres 0–70% siły steruje płynnie aktualnie wybraną osią. Oś pozioma przesuwa wózek suwnicy, a pionowa reguluje wysokość haka.
- **Zmiana osi:** przytrzymaj siłę co najmniej 82% przez minimum 0,85 s i zwolnij do 18% lub mniej. Zmienia się aktywna oś.
- **Chwyt i zwolnienie:** impuls siły co najmniej 82% trwający od 0,15 do 0,85 s, zakończony zwolnieniem do 18% lub mniej, przełącza chwyt/zwolnienie. Hak musi znajdować się w pobliżu ładunku, aby go podnieść.
- **Punktacja:** poprawna dostawa daje punkty i zwiększa serię. Zwolnienie poza strefą celu zużywa jedną z trzech prób. Co cztery dostawy wzrasta trudność.
- **Brak sygnału:** po 350 ms bez świeżej próbki sterowanie jest wstrzymywane. Klawiatura, mysz, dotyk i gamepad nie sterują rozgrywką.

### 12. Reaction Force — Refleks siły

**Cel:** reaguj na sygnał wizualny, rozpoczynając krótki impuls i osiągając wyświetlony zakres siły.

- **Jedyny kontroler:** jeden tensometr/HX711, przekazujący skalibrowaną siłę 0–100% przez wspólny potok pomiarowy. Gra nie otwiera portu szeregowego.
- **Uzbrojenie:** po rozpoczęciu gry zwolnij nacisk do 18% lub mniej. Po pierwszej próbce neutralnej pojawia się faza przygotowania.
- **Reakcja:** rozpocznij impuls po wyświetleniu komunikatu „TERAZ!”. Przekroczenie 22% rozpoczyna impuls; powrót do 18% lub mniej kończy go.
- **Siła docelowa:** przed próbą widoczna jest wartość celu i dopuszczalne pasmo. Szczyt impulsu musi znaleźć się w tym zakresie.
- **Czas impulsu:** prawidłowy impuls trwa od 70 do 600 ms. Zbyt krótki lub zbyt długi nacisk jest pudłem.
- **Czas reakcji:** do 250 ms — „Perfekt”; do 450 ms — „Dobrze”; późniejsza reakcja w oknie próby — „Trafienie”. Po upływie okna próba jest zaliczana jako pudło.
- **Falstart:** impuls przed sygnałem „TERAZ!” przerywa serię i wymaga ponownego zwolnienia tensometru do strefy neutralnej.
- **Runda:** 20 prób. Pięć poziomów trudności zawęża pasmo siły i skraca okno reakcji.
- **Wskaźniki:** wynik, numer próby, bieżąca seria, trafienia, pudła, aktualna siła, siła docelowa i czas reakcji.
- **Brak sygnału:** po 350 ms bez świeżej próbki aktywny gest jest anulowany, a runda wstrzymana. Po odzyskaniu sygnału wymagane jest ponowne uzbrojenie neutralną próbką.
- **Ograniczenie interpretacji:** wynik gry nie jest klinicznym pomiarem czasu reakcji ani diagnozą.


- **Odświeżanie i skalowanie:** symulacja korzysta ze stałego kroku 240 Hz, a precyzyjny zegar interfejsu pracuje z interwałem 4 ms (do około 250 aktualizacji na sekundę). Grafika jest rysowana w układzie proporcjonalnym, z perspektywą 2,5D i skalowaniem elementów dla małych, szerokich, wysokich, HD i 4K okien. Monitor 90 Hz lub szybszy może prezentować ponad 90 klatek/s, jeśli pozwalają na to tryb ekranu, kompozytor i wydajność urządzenia; sam monitor nie zmienia tempa symulacji ani pomiaru wejścia.
- **Osiągnięcia i statystyki:** oprócz osiągnięć za pierwsze trafienie, perfekcyjną reakcję i serie, gra przyznaje odznaki za celność 80/90/100%, 10/15 reakcji perfekcyjnych, bezbłędną rundę, brak falstartów, poziom 5, wynik 2500 pkt i nowy rekord. Zapisuje rekord wyniku, serii, reakcji i celności oraz sumaryczne statystyki rund, trafień i pudeł.

### Space Docking — Dokowanie statku

Na osi wyrównania korzystaj z zakresu nacisku przy strzałce. Punkt równowagi zmienia się z prądem. Na osi podejścia górny próg nacisku wynika z limitu prędkości portu. Jeśli statek już płynie za szybko, zwolnij do 18% lub mniej i poczekaj na wyhamowanie.

- Jedyny kontroler: wspólny strumień skalibrowanej siły 0–100%. Po starcie, pauzie lub utracie sygnału wymagane jest zwolnienie do 18% lub mniej.
- Wyrównanie: siła w zakresie 18–85% reguluje kierunek i prędkość poprzeczną; około 50% oznacza środek, a strefa spoczynku hamuje.
- Podejście: siła reguluje prędkość zbliżania się. Zwolnienie nacisku hamuje z bezwładnością; przed kontaktem należy zmniejszyć prędkość.
- Zmiana osi: przytrzymanie ≥85% przez 0,65–2 s i zwolnienie do ≤18%; w trakcie gestu statek hamuje. Po prawidłowym przytrzymaniu masz 0,25 s od zejścia poniżej 85% na powrót do 18% lub mniej. Ponowne przekroczenie progu 85% w trakcie zwalniania anuluje gest.
- Pięć dokowań, trzy próby, 100–150 punktów za udane dokowanie, rosnąca trudność przez zwężenie tolerancji położenia i prędkości. Brak świeżej próbki przez 350 ms zamraża ruch i anuluje gest.
- Gra rozrywkowa; wartości prędkości to jednostki symulacji, nie parametry kliniczne. Korzysta ze wspólnej symulacji 240 Hz i interpolacji renderowania.

### Submarine Pilot — Łódź podwodna

Cel uwzględnia bieżący prąd. Zakres „Brama” pokazuje nacisk, przy którym po ustabilizowaniu głębokości cała łódź zmieści się w przejściu, jeśli prąd się nie zmieni. Strzałka w dół oznacza zanurzenie, a w górę wynurzenie. Zmień nacisk z wyprzedzeniem, bo łódź stopniowo osiąga wybraną głębokość.

- Jedyny kontroler: skalibrowana siła 0–100% przekazywana przez wspólny silnik gry. Większa siła zwiększa głębokość, a strefa spoczynku (≤18%) spowalnia ruch do przodu.
- Przepłyń przez 15 skalnych bram w pięciu sektorach. Szczeliny zwężają się, a prędkość rośnie wraz z sektorem.
- Przejście bez kolizji daje 100 punktów; przejście środkiem i zebranie skarbu daje dodatkowe 50. Kolizja zużywa jedno z trzech żyć i wymaga neutralnej próbki przed dalszym ruchem.
- Po starcie, pauzie lub 350 ms bez świeżej próbki wymagane jest ponowne uzbrojenie przez zwolnienie nacisku. Utrata sygnału nie przesuwa łodzi ani trasy. Gra wykorzystuje wspólny krok symulacji 240 Hz i interpolację obrazu.
- Wynik jest wynikiem rozrywkowym, a nie oceną kliniczną.

### Memory Force — Pamięć sekwencji

- Jedyny kontroler: wspólny strumień skalibrowanej siły 0–100%. Zapamiętaj kolejność symboli prezentowanych na trzech polach.
- Każdy symbol łączy pasmo szczytowej siły (25–40%, 45–60% lub 65–80%) z krótkim (0,12–0,45 s) albo długim impulsem (0,65–1,10 s). Nacisk kończy się zwolnieniem do ≤18%; pasma rozdziela strefa niejednoznaczna.
- Pięć rund od dwóch do sześciu symboli, coraz szybszy pokaz, trzy życia. Błąd powtarza rundę; 100 punktów za symbol przyznaje się dopiero po poprawnym odtworzeniu całej sekwencji.
- Po pauzie lub 350 ms bez świeżej próbki aktywny impuls jest anulowany, bez utraty życia. Neutralna próbka uruchamia ponowny pokaz bieżącej sekwencji.
- Wynik jest rozrywkowy; nie stanowi pomiaru pamięci, diagnozy ani zalecenia dotyczącego obciążenia fizycznego.

### Obraz i dźwięk

W zakładce Trening wybierz „Obraz i dźwięk”. Profil oszczędny ogranicza odświeżanie do 30 kl./s, zrównoważony do 60, a wysoka jakość do 120. Profile dostosowują szczegółowość do obciążenia i temperatury. Zmiany dotyczą nowo otwieranych gier. Ustawienia środowiska mają pierwszeństwo, a testy BIOFEEDBACK_TEST_SCENES pomijają zapisany profil.

Opcjonalne sygnały dźwiękowe wymagają aplay. W Rhythm Force złoty pas pulsuje w takcie również przy wyłączonym dźwięku. Car Race używa cyklu 24 zdarzeń, po osiem na pas.

### Przeszkody w trakcie treningu swobodnego

Po próbie wprowadzającej dolny pasek ostrzega przez sekundę. Następnie przez trzy sekundy działa przeszkoda. Ruch i punktacja trwają. Kolejne etapy powtarzają cykl co 10, 9 i 8 sekund. Po kampanii zostaje trzeci wariant. Próba stabilizacji daje stałe obciążenie, slalom dwie fale, impuls trzy, dryf narasta, a mina słabnie. Pauza zatrzymuje zegar. W Rhythm Force i Reaction Force ostrzeżenie jest wyłącznie wizualne.

W Car Race zostaw miejsce na zjazd auta w prawo (z prawego pasa w lewo). W platformówce obserwuj wysokość skoku przeciwnika. W Galadze własne strzały lecą prosto. W Scorched Earth wskaźnik wiatru uwzględnia podmuch. W Reaction Force nadal czekaj na sygnał startu.

### Próby przed etapami kampanii

Dolny wiersz pokazuje kolejny zakres nacisku. Na ostatnim kroku wróć do wskazanej pozycji i utrzymaj ją przez 160 ms. Krótkie wyjście do 2 punktów procentowych poza cel wstrzymuje pasek. Jeśli wrócisz w ciągu 120 ms od ostatniej poprawnej próbki, zachowasz dotychczasowy czas. Dłuższe lub większe wychylenie zeruje pasek bieżącego kroku. Wejście w czerwoną strefę lub przerwa w próbkach wynosząca co najmniej 250 ms zeruje całą próbę.


### Podpowiedzi podczas gestów

W Balance Tower 0% i 80% wyznaczają skrajne położenia na aktywnej osi. Zakres 10–30% zachowuje ostatni cel. Od 80% do niecałych 82% element pozostaje na końcu zakresu. Przy 82% zaczyna się gest.

Precision Crane rozpoznaje naciśnięcie i zwolnienie również wtedy, gdy obie próbki dotrą przed kolejną aktualizacją fizyki.

W Balance Tower i Precision Crane przed zwolnieniem nacisku sprawdź dolny komunikat. Pokazuje, jaką czynność wykona gra. W wieży krótki gest (0,12–0,85 s) upuszcza element, a dłuższy zmienia oś. Zwolnij do 30% lub mniej. Pośrednie wartości podczas zwalniania nie przesuwają celu. W dźwigu zwolnij do 18% lub mniej. Od 0,15 s możesz chwycić lub odłożyć ładunek, a od 0,85 s zmieniasz oś.

### Informacja po impulsie

W Reaction Force po próbie sprawdź wynik przed kolejnym sygnałem „TERAZ!”. Przy błędzie siły gra podaje szczyt nacisku i zakres poprzedniej próby. Po zbyt długim przytrzymaniu zwolnij nacisk do 18% lub mniej, aby rozpocząć oczekiwanie na kolejny sygnał. Dalsze trzymanie nie powoduje kolejnego falstartu.

W Reaction Force impuls trwa 70–600 ms. Podczas impulsu gra podpowiada, czy zwiększyć nacisk, przytrzymać go czy zwolnić do 18% lub mniej. Liczy się najwyższa wartość w próbie, więc po przekroczeniu celu zmniejszenie nacisku nie cofnie błędu.

W Rhythm Force prawidłowy impuls trwa 60–750 ms. Zacznij powyżej 18%. Licznik szacuje czas do najkrótszego prawidłowego impulsu według zegara gry. Po sygnale zwolnij do 18% lub mniej. Wyświetlany szczyt pomaga dopasować siłę kolejnego impulsu. Po pominięciu taktu gra wyświetla jego numer i wygasza błysk poprzedniego trafienia.

### Powrót do gry w Force Maze i korekta strzału w Archer

W Force Maze czerwony pas wokół kolca oznacza zakres kolizji środka kulki. Przerywana linia prowadzi do wybranego położenia. Po powrocie do strefy neutralnej kulka nadal zmierza do tego celu.

Każdy z pięciu poziomów labiryntu ma własny układ zakrętów. Po kolizji wracasz do ostatniego zaliczonego punktu kontrolnego lub na start. Ustaw nacisk w zakresie 10–30%, by wznowić ruch. Samo zderzenie w rzędzie punktu kontrolnego nie odblokowuje go.

W Archer dolny pasek pokazuje czas do kolejnego strzału oraz wynik poprzedniego. Jeśli strzała przeleciała za wysoko, zmniejsz nacisk. Gdy przeleciała za nisko, zwiększ go. Uwzględnij też ruch tarczy.

### Pauza i odliczanie przy przeszkodach

Pauza zachowuje zaliczone kroki i położenie ruchomego celu. Po wznowieniu utrzymaj nacisk przez pełny czas bieżącego kroku. Przerwa w sygnale poza pauzą nadal zeruje próbę po 250 ms.

Obok wskazówki zobaczysz aktualny nacisk, a przy celu pozostały czas w milisekundach. Zakres podaje całe wartości procentowe mieszczące się w oknie. Podczas gry „Za” odlicza czas do rozpoczęcia utrudnienia, a „Jeszcze” do jego końca.

### Przygotowanie ruchu i ostrzeżenia

- Mario — po wykorzystaniu drugiego skoku możesz ponownie nacisnąć czujnik w ostatnich 160 ms opadania. Przytrzymaj go do lądowania. Ładowanie zaczyna się na ziemi, a zwolnienie przed lądowaniem anuluje zamiar skoku.
- Car Race — żółte linie przy aucie sygnalizują, że przy obecnej prędkości i torze jazdy do kontaktu pozostała najwyżej sekunda. Przy 0,45 s zmieniają się w czerwone strzałki. Zmiana toru może usunąć ostrzeżenie. Ogniwa dopalacza nie wywołują alarmu.
- Przeszkody we wszystkich grach — biały znacznik pod skalą zapowiada następny cel. Gdy wychylisz się nieznacznie poza okno w trakcie przytrzymania, strzałka wskazuje kierunek poprawki, a licznik pokazuje pozostały czas na powrót według ostatniej próbki.

### Sterowanie przy krawędzi i po długim geście

W Mario możesz zwolnić ładowany skok przez krótki czas po zejściu z krawędzi (około 120 ms). Pomarańczowa ramka oznacza ostatni moment na skok. Zachowujesz dodatkowy skok w powietrzu.

W Car Race po przekroczeniu 1,2 s przytrzymania dopalacz zostaje anulowany i możesz znów zmieniać pas. Przed kolejną próbą zwolnij do 60% lub mniej. Przytrzymanie rozpoczęte w czasie regeneracji nie włącza dopalacza po jej zakończeniu.

W przeszkodach segmenty pod podpowiedzią pokazują ukończone kroki i krok bieżący. Po utracie postępu wskutek przerwy w próbkach pojawia się komunikat o powtórzeniu sekwencji.

### Ćwiczenia sterowania i powrót po przerwie

W samouczkach wszystkich gier odchylenie do 2 punktów procentowych od celu wstrzymuje postęp. Wróć do zakresu w ciągu 120 ms od ostatniej poprawnej próbki, aby zachować postęp. Czas poza celem nie jest zaliczany.

W Mario możesz też rozpocząć skok do 120 ms po zejściu z krawędzi. Krótkie naciśnięcie wywołuje natychmiastowy skok i pozostawia jeszcze jeden skok w powietrzu.

W Car Race odliczanie pokazuje czas na zwolnienie dopalacza. Po pauzie lub przerwie w sygnale zwolnij nacisk do 60% lub mniej przed nową próbą. Nadal możesz zmieniać pas.
