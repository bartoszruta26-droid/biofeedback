#ifndef GAMES_GAMEFACTORY_HPP
#define GAMES_GAMEFACTORY_HPP

#include "games/GameCatalog.hpp"
#include <QVariant>
#include "games/ArcherGame.hpp"
#include "games/CarRaceGame.hpp"
#include "games/ScorchedEarthGame.hpp"
#include "games/PrecisionCraneGame.hpp"
#include "games/RhythmForceGame.hpp"
#include "games/ForceMazeGame.hpp"
#include "games/BalanceTowerGame.hpp"
#include "games/ReactionForceGame.hpp"
#include "games/SpaceDockingGame.hpp"
#include "games/SubmarinePilotGame.hpp"
#include "games/MemoryForceGame.hpp"
#include "games/ArkanoidGame.hpp"
#include "games/FlappyBirdGame.hpp"
#include "games/GalagaGame.hpp"
#include "games/MarioGame.hpp"
#include "games/PongGame.hpp"
#include "games/SinGame.hpp"
#include "games/TanGame.hpp"
#include "games/FunctionTrackGame.hpp"

namespace games {

// Zwraca nowy widget gry dla identyfikatora używanego przez TrainingTab
// lub OutlineTab. Własność obiektu przejmuje wywołujący.
namespace detail {
inline GameEngine* constructScene(const QString& id, QWidget* parent)
{

    if (id == QStringLiteral("pong"))
        return new PongGame(parent);

    if (id == QStringLiteral("arkanoid"))
        return new ArkanoidGame(parent);

    if (id == QStringLiteral("flappy"))
        return new FlappyBirdGame(parent);

    if (id == QStringLiteral("mario"))
        return new MarioGame(parent);

    if (id == QStringLiteral("sin"))
        return new SinGame(parent);

    if (id == QStringLiteral("tan"))
        return new TanGame(parent);

    if (id == QStringLiteral("cotangent"))
        return new FunctionTrackGame(FunctionTrackGame::Mode::Cotangent, parent);

    if (id == QStringLiteral("trapezoid"))
        return new FunctionTrackGame(FunctionTrackGame::Mode::Trapezoid, parent);

    if (id == QStringLiteral("mixed_functions"))
        return new FunctionTrackGame(FunctionTrackGame::Mode::Mixed, parent);

    if (id == QStringLiteral("galaga"))
        return new GalagaGame(parent);

    if (id == QStringLiteral("archer"))
        return new ArcherGame(parent);

    if (id == QStringLiteral("scorched_earth"))
        return new ScorchedEarthGame(parent);

    if (id == QStringLiteral("car_race"))
        return new CarRaceGame(parent);

    if (id == QStringLiteral("precision_crane"))
        return new PrecisionCraneGame(parent);

    if (id == QStringLiteral("rhythm_force"))
        return new RhythmForceGame(parent);

    if (id == QStringLiteral("force_maze"))
        return new ForceMazeGame(parent);

    if (id == QStringLiteral("balance_tower"))
        return new BalanceTowerGame(parent);

    if (id == QStringLiteral("reaction_force"))
        return new ReactionForceGame(parent);

    if (id == QStringLiteral("space_docking"))
        return new SpaceDockingGame(parent);

    if (id == QStringLiteral("submarine_pilot"))
        return new SubmarinePilotGame(parent);

    if (id == QStringLiteral("memory_force"))
        return new MemoryForceGame(parent);

    return nullptr;
}

} // namespace detail

inline GameEngine* createGame(const QString& gameId, QWidget* parent = nullptr)
{
    const QString id = canonicalGameId(gameId);
    auto* game = detail::constructScene(id, parent);
    if (game) game->setProperty("biofeedbackGameId", QVariant(id));
    return game;
}

} // namespace games

#endif // GAMES_GAMEFACTORY_HPP
