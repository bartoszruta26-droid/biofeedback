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

} // namespace games
