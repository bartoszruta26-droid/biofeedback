# WebUI: przewijanie nawigacji klawiaturą w niskim oknie

Wykonaj próbę w lokalnej instancji testowej z fikcyjnymi danymi, po zalogowaniu do niej. Nie używaj produkcji, prawdziwych kartotek ani sprzętu. Zapisz przeglądarkę, rozmiar widoku w pikselach CSS i zastosowane powiększenie. To scenariusz odbioru, nie wynik uruchomienia przeglądarki.

1. Zmniejsz zarówno szerokość, jak i wysokość widoku, np. zacznij od 320 × 250 pikseli CSS. Jeśli wszystkie pozycje mieszczą się od razu, zmniejsz wysokość do chwili, gdy **Ustawienia** znajdą się poniżej widocznej części nawigacji. Sam procent powiększenia nie oznacza, że rzeczywiście testujesz przewijanie.
2. Otwórz **Menu nawigacji** klawiaturą. Przejdź Tabem po odsyłaczach do **Diagnostyki** i **Ustawień**, bez aktywowania ich. Pasek powinien przewinąć się na tyle, by widzieć nazwę i obrys aktualnego odsyłacza. Adres i aktywna strona mają pozostać bez zmian, dopóki tylko przemieszczasz fokus.
3. Przejdź Shift+Tabem w stronę początku listy. Sprawdź, czy fokus da się równie dobrze śledzić przy przewijaniu w górę i czy nie trzeba przewijać widoku poziomo, by przeczytać pozycję. Powtórz w szerszym, ale równie niskim oknie z widocznym stałym paskiem. Osobno zanotuj wynik obu wariantów.
4. Jeżeli fokusu nie widać, zanotuj, czy odsyłacz pozostaje poza widokiem, czy widoczna jest nazwa, ale obrys jest ucięty. To dwa różne błędy. Nie zaliczaj tej próby na podstawie samego wyniku testu CSS.

[HTML](../../platforms/webui/index.html) określa kolejność pozycji. [Arkusz CSS](../../platforms/webui/styles.css) ogranicza wysokość nawigacji i pozwala jej przewijać się w pionie; w widoku kompaktowym ogranicza też szerokość. [Regresja statyczna](../../platforms/webui/app-navigation.test.js) nie sprawdza rzeczywistej geometrii ani kolejności fokusu egzekwowanej przez przeglądarkę.
