#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

namespace games {

struct GameCatalogEntry {
    QString id;
    QString label;
    QStringList aliases;
};

// Canonical IDs intentionally match the existing TrainingTab persisted IDs.
// Outline and older training plans may continue using any listed alias.
inline const QVector<GameCatalogEntry>& gameCatalog()
{
    static const QVector<GameCatalogEntry> entries{
        {QStringLiteral("pong"), QStringLiteral("Pong"), {}},
        {QStringLiteral("arkanoid"), QStringLiteral("Arkanoid"), {}},
        {QStringLiteral("flappy"), QStringLiteral("Flappy Bird"), {QStringLiteral("flappy_bird")}},
        {QStringLiteral("mario"), QStringLiteral("Mario"), {QStringLiteral("mario_run")}},
        {QStringLiteral("sin"), QStringLiteral("Sinusoidalna"), {QStringLiteral("sin_game"), QStringLiteral("sinusoidal"), QStringLiteral("sinusoidalna")}},
        {QStringLiteral("tan"), QStringLiteral("Tangensoidalna"), {QStringLiteral("tan_game")}},
        {QStringLiteral("cotangent"), QStringLiteral("Kotangensoidalna"), {QStringLiteral("cot"), QStringLiteral("cotangens"), QStringLiteral("kotangens")}},
        {QStringLiteral("trapezoid"), QStringLiteral("Trapez"), {QStringLiteral("trapez")}},
        {QStringLiteral("mixed_functions"), QStringLiteral("Funkcje mieszane (sin/cos → tan/cot → trapez)"), {QStringLiteral("mixed-functions"), QStringLiteral("funkcje_mieszane"), QStringLiteral("funkcje mieszane")}},
        {QStringLiteral("galaga"), QStringLiteral("Galaga"), {QStringLiteral("galaga_force")}},
        {QStringLiteral("archer"), QStringLiteral("Archer"), {QStringLiteral("archer_force")}},
        {QStringLiteral("scorched_earth"), QStringLiteral("Scorched Earth"), {QStringLiteral("scored_earth"), QStringLiteral("scorched-earth"), QStringLiteral("scorchedearth")}},
        {QStringLiteral("car_race"), QStringLiteral("Car Race"), {QStringLiteral("carrace"), QStringLiteral("car-race")}},
        {QStringLiteral("precision_crane"), QStringLiteral("Precision Crane"), {QStringLiteral("precision-crane"), QStringLiteral("precision crane")}},
        {QStringLiteral("rhythm_force"), QStringLiteral("Rhythm Force — Rytm siły"), {QStringLiteral("rhythm-force"), QStringLiteral("rhythm force")}},
        {QStringLiteral("force_maze"), QStringLiteral("Force Maze — Labirynt siły"), {QStringLiteral("force-maze"), QStringLiteral("force maze")}},
        {QStringLiteral("balance_tower"), QStringLiteral("Balance Tower — Wieża równowagi"), {QStringLiteral("balance-tower"), QStringLiteral("balance tower")}},
        {QStringLiteral("reaction_force"), QStringLiteral("Reaction Force — Refleks siły"), {QStringLiteral("reaction-force"), QStringLiteral("reaction force")}},
        {QStringLiteral("space_docking"), QStringLiteral("Space Docking — Dokowanie statku"), {QStringLiteral("space-docking"), QStringLiteral("space docking")}},
        {QStringLiteral("submarine_pilot"), QStringLiteral("Submarine Pilot — Łódź podwodna"), {QStringLiteral("submarine-pilot"), QStringLiteral("submarine pilot")}},
        {QStringLiteral("memory_force"), QStringLiteral("Memory Force — Pamięć sekwencji"), {QStringLiteral("memory-force"), QStringLiteral("memory force")}}
    };
    return entries;
}

inline QString canonicalGameId(const QString& input)
{
    const QString id = input.trimmed().toLower();
    for (const auto& game : gameCatalog()) {
        if (game.id == id || game.aliases.contains(id)) return game.id;
    }
    return {};
}

inline QString controlHint(const QString& id)
{
    if (id == QStringLiteral("pong")) return QStringLiteral("Ustaw lewą paletkę na wysokości piłki. Większy nacisk podnosi paletkę.");
    if (id == QStringLiteral("arkanoid")) return QStringLiteral("Zmieniaj nacisk, aby przesuwać paletkę pod piłkę. Rozbij wszystkie klocki.");
    if (id == QStringLiteral("flappy")) return QStringLiteral("Zwolnij nacisk, a potem wykonuj krótkie impulsy. Przed kolejnym skokiem zwolnij.");
    if (id == QStringLiteral("mario")) return QStringLiteral("Przytrzymaj nacisk i zwolnij, aby skoczyć. Kolejny impuls w powietrzu pozwala skoczyć drugi raz.");
    if (id == QStringLiteral("galaga")) return QStringLiteral("Ustawiaj statek pod przeciwnikami. Strzela samoczynnie. Unikaj pocisków.");
    if (id == QStringLiteral("archer")) return QStringLiteral("Ustaw tor strzały tak, aby przecięła środek ruchomej tarczy. Strzał co 2,4 s.");
    if (id == QStringLiteral("scorched_earth")) return QStringLiteral("Reguluj kąt działa i obserwuj wiatr. Strzał następuje po odliczeniu.");
    if (id == QStringLiteral("car_race")) return QStringLiteral("Wybieraj pas siłą nacisku. Omijaj pojazdy i zbieraj złote żetony.");
    if (id == QStringLiteral("precision_crane")) return QStringLiteral("Krótki gest chwyta lub zwalnia ładunek. Dłuższy gest zmienia oś ruchu dźwigu.");
    if (id == QStringLiteral("rhythm_force")) return QStringLiteral("Zwolnij nacisk. Dopasuj początek i siłę krótkiego impulsu do nadchodzącego taktu.");
    if (id == QStringLiteral("force_maze")) return QStringLiteral("Zacznij w strefie 10–30%. Prowadź znacznik środkiem przejścia, aby zbierać kryształy.");
    if (id == QStringLiteral("balance_tower")) return QStringLiteral("Zacznij w strefie 10–30%. Krótki gest kładzie klocek, długi zmienia oś. Pilnuj podparcia.");
    if (id == QStringLiteral("reaction_force")) return QStringLiteral("Zwolnij nacisk i poczekaj na sygnał TERAZ. Wykonaj krótki impuls w paśmie celu.");
    if (id == QStringLiteral("space_docking")) return QStringLiteral("Wyrównaj statek z portem. Dłuższy gest zmienia oś. Zwolnij przed kontaktem.");
    if (id == QStringLiteral("memory_force")) return QStringLiteral("Zwolnij nacisk. Zapamiętaj siłę i długość impulsów. Po pokazie odtwórz je, zwalniając do 18% po każdym.");
    if (id == QStringLiteral("submarine_pilot")) return QStringLiteral("Zwolnij nacisk przed startem. Większy nacisk zwiększa głębokość. Celuj w złote romby.");
    if (id == QStringLiteral("sin")) return QStringLiteral("Prowadź kursor po fali przy pionowej linii. Utrzymuj go w paśmie tolerancji.");
    if (id == QStringLiteral("tan")) return QStringLiteral("Śledź punkt na pionowej linii. Przerwy w wykresie są zamierzone.");
    if (id == QStringLiteral("cotangent")) return QStringLiteral("Śledź wygładzony tor w miejscu pionowej linii. Większy nacisk podnosi kursor.");
    if (id == QStringLiteral("trapezoid")) return QStringLiteral("Utrzymuj stały nacisk na płaskich odcinkach i zmieniaj go płynnie na zboczach.");
    if (id == QStringLiteral("mixed_functions")) return QStringLiteral("Obserwuj zmianę kształtu fali i prowadź kursor przez zaznaczoną bramkę.");
    return {};
}

} // namespace games
