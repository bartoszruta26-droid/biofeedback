#pragma once
#include "games/GameEngine.hpp"

namespace games {

// Memory arcade: each symbol encodes a force band and pulse duration.
class MemoryForceGame final : public GameEngine {
public:
    explicit MemoryForceGame(QWidget* parent = nullptr);
    QString gameName() const override;
    enum class Phase { AwaitNeutral, Preview, Recall, Completed };
    Phase phase() const { return m_phase; }
    bool hasFreshSignal() const;
    int round() const { return m_round; }
    int lives() const { return m_lives; }
    int recalled() const { return m_recalled; }
    int sequenceLength() const { return 2 + m_round; }

protected:
    void initialize() override;
    void update(double dt) override;
    bool handleInput(double value) override;
    void render(QPainter& painter) override;
    void renderInterpolated(QPainter& painter, double alpha) override;
    void paintEvent(QPaintEvent* event) override;

private:
    friend struct MemoryForceGameTestAccess;
    static int symbol(int round, int index);
    double previewBeat() const;
    void invalidateInput();
    void rejectPulse();
    void finishPulse();
    void drawScene(QPainter& painter, double previewTime);
    QElapsedTimer m_inputClock;
    Phase m_phase{Phase::AwaitNeutral};
    int m_round{0}, m_lives{3}, m_recalled{0};
    bool m_ready{false}, m_pulse{false};
    double m_force{0.0}, m_peak{0.0}, m_pulseTime{0.0};
    double m_previewTime{0.0}, m_previousPreviewTime{0.0};
    QString m_feedback;
};

} // namespace games
