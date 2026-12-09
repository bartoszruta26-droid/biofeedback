#ifndef GAMES_FUNCTIONTRACKGAME_HPP
#define GAMES_FUNCTIONTRACKGAME_HPP

#include "games/GameEngine.hpp"
#include <QString>
#include <QElapsedTimer>

namespace games {

class FunctionTrackGame final : public GameEngine
{
    Q_OBJECT
public:
    enum class Mode { Cotangent, Trapezoid, Mixed };
    explicit FunctionTrackGame(Mode mode, QWidget* parent = nullptr);
    QString gameName() const override;
    void setDifficultyLevel(int level);
    int difficultyLevel() const;
    // Set all three wave amplitudes; subsequent per-wave setters override individually.
    void setTrackWidth(double normalizedWidth);
    // Last uniform amplitude requested (not the instantaneous mixed-mode amplitude).
    double trackWidth() const;
    void setSinusWidth(double normalizedWidth);
    void setTangentWidth(double normalizedWidth);
    void setTrapezoidWidth(double normalizedWidth);
    void update(double deltaTime) override;

protected:
    void initialize() override;
    void render(QPainter& painter) override;
    void renderInterpolated(QPainter& painter, double alpha) override;
    void resizeEvent(QResizeEvent* event) override;
    bool handleInput(double value) override;

private:
    friend struct FunctionTrackGameTestAccess;
    bool inputStale() const;
    double toleranceFraction() const;
    double targetAt(double x) const;
    void updateTarget();
    void synchronizePresentationGeometry();
    Mode m_mode;
    int m_difficulty{1};
    double m_trackWidth{0.30};
    double m_sinusWidth{0.25};
    double m_tangentWidth{0.32};
    double m_trapezoidWidth{0.38};
    double m_phase{0.0};
    double m_previousPhase{0.0};
    double m_cursorY{0.0};
    double m_previousCursorY{0.0};
    double m_targetY{0.0};
    double m_previousTargetY{0.0};
    double m_force{0.0};
    QElapsedTimer m_lastValidInputClock;
    double m_elapsed{0.0};
    double m_hitTime{0.0};
    double m_scoreFraction{0.0};
    double m_smoothingSeconds{0.055};
    QString m_feedback{QStringLiteral("Oczekiwanie na sygnał z tensometru")};
};

} // namespace games
#endif
