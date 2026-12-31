#pragma once
#include "games/GameEngine.hpp"

namespace games {

// All coordinates and velocities are normalized game units, independent of
// the widget size. Force is the shared 0–100 percent game input.
class SpaceDockingGame final : public GameEngine {
public:
    explicit SpaceDockingGame(QWidget* parent = nullptr);
    QString gameName() const override;
    enum class Axis { Alignment, Approach };
    Axis activeAxis() const { return m_axis; }
    int docked() const { return m_docked; }
    int lives() const { return m_lives; }
    bool hasFreshSignal() const;
    double distance() const { return m_distance; }
    double offset() const { return m_offset; }
    double approachSpeed() const { return m_approachSpeed; }

protected:
    void initialize() override;
    void update(double dt) override;
    bool handleInput(double value) override;
    void render(QPainter& painter) override;
    void renderInterpolated(QPainter& painter, double alpha) override;
    void paintEvent(QPaintEvent* event) override;

private:
    friend struct SpaceDockingGameTestAccess;
    void resetApproach();
    void invalidateInput();
    void drawScene(QPainter& painter, double distance, double offset);
    double tolerance() const;
    double speedLimit() const;
    QElapsedTimer m_inputClock;
    Axis m_axis{Axis::Alignment};
    int m_docked{0};
    int m_lives{3};
    bool m_armed{false};
    bool m_hold{false};
    bool m_interrupted{false};
    double m_holdSeconds{0.0};
    double m_releaseStart{-1.0};
    double m_force{0.0};
    double m_distance{0.92}, m_previousDistance{0.92};
    double m_offset{-0.24}, m_previousOffset{-0.24};
    double m_approachSpeed{0.0}, m_alignmentSpeed{0.0};
    QString m_feedback;
};

} // namespace games
