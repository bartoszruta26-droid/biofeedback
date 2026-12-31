#pragma once
#include "games/GameEngine.hpp"

namespace games {

// A single force sample controls depth; neutral force slows forward travel.
// Geometry is normalized, independent of widget dimensions.
class SubmarinePilotGame final : public GameEngine {
public:
    explicit SubmarinePilotGame(QWidget* parent = nullptr);
    QString gameName() const override;
    bool hasFreshSignal() const;
    int passedGates() const { return m_passed; }
    int treasures() const { return m_treasures; }
    int lives() const { return m_lives; }
    double depth() const { return m_depth; }
    double progress() const { return m_progress; }
    int sector() const;
    double nextGateDepth() const;
    double nextGateForce() const;

protected:
    void initialize() override;
    void update(double dt) override;
    bool handleInput(double value) override;
    void render(QPainter& painter) override;
    void renderInterpolated(QPainter& painter, double alpha) override;
    void paintEvent(QPaintEvent* event) override;

private:
    friend struct SubmarinePilotGameTestAccess;
    void invalidateInput();
    void drawScene(QPainter& painter, double progress, double depth);
    static double gateDepth(int gate);
    static double gateHalfGap(int gate);
    QElapsedTimer m_inputClock;
    bool m_armed{false};
    int m_passed{0}, m_treasures{0}, m_lives{3};
    double m_force{0.0};
    double m_progress{0.0}, m_previousProgress{0.0};
    double m_depth{0.5}, m_previousDepth{0.5};
    QString m_feedback;
};

} // namespace games
