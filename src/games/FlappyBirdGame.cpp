#include "games/FlightGap.hpp"
#include "games/ArcadeArt.hpp"
#include "games/FlappyBirdGame.hpp"
#include "games/RenderIdentity.hpp"
#include <QPainter>
#include <QPaintEvent>
#include <QResizeEvent>
#include <QtMath>
#include <QDebug>
#include <QPen>
#include <QBrush>
#include <QFont>
#include <QRectF>
#include <QRandomGenerator>
#include <cmath>

namespace games {

FlappyBirdGame::FlappyBirdGame(QWidget *parent)
    : GameEngine(parent)
    , m_birdPos(0.0f, 0.0f)
    , m_birdVelocity(0.0f, 0.0f)
    , m_birdRadius(m_birdBaseRadius)
    , m_gravity(500.0f)
    , m_flapForce(-350.0f)
    , m_obstacleWidth(m_obstacleBaseWidth)
    , m_obstacleSpawnTimer(0.0f)
    , m_obstacleSpawnInterval(2.0f)
    , m_obstacleSpeed(200.0f)
    , m_minGapHeight(120.0f)
    , m_maxGapHeight(180.0f)
    , m_difficultyLevel(1)
    , m_gameSpeed(1.0f)
    , m_serialPort(nullptr)
    , m_ownSerial(false)
    , m_currentForce(0.0)
    , m_wasFlapping(false)
    , m_obstaclesPassed(0)
{
    m_bufferEdges = true;
    enableGlPresentation();
    setFocusPolicy(Qt::NoFocus);
    connect(this, &GameEngine::gamePaused, this, &FlappyBirdGame::cancelStaleFlap);
}

FlappyBirdGame::~FlappyBirdGame() {
    disconnectSerial();
}

QString FlappyBirdGame::gameName() const {
    return "Flappy Bird Force Trainer";
}

void FlappyBirdGame::initialize() {
    m_inputClock.invalidate();
    setDifficultyLevel(m_difficultyLevel);
    m_currentForce = 0.0;
    m_wasFlapping = false;
    m_awaitingNeutral = true;
    m_waitingForTakeoff = true;
    m_flapRequested = false;
    m_requestedFlapForce = 0.0;
    m_obstaclesPassed = 0;
    
    // Zachowaj rozmiar logiczny także wtedy, gdy widget jest jeszcze ukryty.
    m_lastKnownSize = QSize(width(), height());

    // Inicjalizacja ptaka
    resetBird();
    
    // Czyszczenie przeszkód
    m_obstacles.clear();
    m_previousBirdPos = m_birdPos;
    m_previousObstacles.clear();
    m_obstacleSpawnTimer = 0.0f;
    
    // Sensor samples are routed by MainWindow or TrainingTab; games never own callbacks.

}

void FlappyBirdGame::setDifficultyLevel(int level) {
    m_difficultyLevel = qBound(1, level, 5);
    
    // Skalowanie trudności
    // Poziom 1: wolne przeszkody, duże luki, wolne generowanie
    // Poziom 5: szybkie przeszkody, małe luki, szybkie generowanie
    switch (m_difficultyLevel) {
        case 1:
            m_obstacleSpeed = 125.0f;
            m_minGapHeight = 190.0f;
            m_maxGapHeight = 240.0f;
            m_obstacleSpawnInterval = 2.9f;
            m_gravity = 330.0f;
            m_flapForce = -270.0f;
            break;
        case 2:
            m_obstacleSpeed = 145.0f;
            m_minGapHeight = 180.0f;
            m_maxGapHeight = 225.0f;
            m_obstacleSpawnInterval = 2.7f;
            m_gravity = 355.0f;
            m_flapForce = -285.0f;
            break;
        case 3:
            m_obstacleSpeed = 165.0f;
            m_minGapHeight = 170.0f;
            m_maxGapHeight = 215.0f;
            m_obstacleSpawnInterval = 2.5f;
            m_gravity = 380.0f;
            m_flapForce = -300.0f;
            break;
        case 4:
            m_obstacleSpeed = 190.0f;
            m_minGapHeight = 160.0f;
            m_maxGapHeight = 205.0f;
            m_obstacleSpawnInterval = 2.3f;
            m_gravity = 410.0f;
            m_flapForce = -315.0f;
            break;
        case 5:
            m_obstacleSpeed = 215.0f;
            m_minGapHeight = 150.0f;
            m_maxGapHeight = 195.0f;
            m_obstacleSpawnInterval = 2.1f;
            m_gravity = 440.0f;
            m_flapForce = -330.0f;
            break;
    }
    
    const double scaleY = height() > 0 ? height() / 480.0 : 1.0;
    m_minGapHeight = static_cast<float>(m_minGapHeight * scaleY);
    m_maxGapHeight = static_cast<float>(m_maxGapHeight * scaleY);
    // Difficulty changes affect future gaps and physics, not earned score.
}

int FlappyBirdGame::getDifficultyLevel() const {
    return m_difficultyLevel;
}

void FlappyBirdGame::setGameSpeed(float speed) {
    if (std::isfinite(speed))
        m_gameSpeed = qBound(0.5f, speed, 2.0f);
}

float FlappyBirdGame::getGameSpeed() const {
    return m_gameSpeed;
}

void FlappyBirdGame::setSerialConnection(std::shared_ptr<sensor::SerialCommunication> serial) {
    if (m_ownSerial && m_serialPort) {
        m_serialPort->stopAsyncReading();
        m_serialPort->disconnect();
    }
    
    m_serialPort = serial;
    m_ownSerial = false;
    
    if (m_serialPort && m_serialPort->isConnected()) {
        emit serialConnected();
    }
}

void FlappyBirdGame::disconnectSerial() {
    if (m_ownSerial && m_serialPort) {
        m_serialPort->stopAsyncReading();
        m_serialPort->disconnect();
        m_serialPort = nullptr;
        m_ownSerial = false;
        emit serialDisconnected();
    } else if (m_serialPort) {
        m_serialPort = nullptr;
        emit serialDisconnected();
    }
}

bool FlappyBirdGame::isSerialConnected() const {
    return m_serialPort && m_serialPort->isConnected();
}

void FlappyBirdGame::onSensorDataReceived(const sensor::SensorData& data) {
    if (!data.isValid) {
        return;
    }
    
    handleSensorInput(data.calibratedValue);
}

void FlappyBirdGame::onConnectionStatusChanged(bool connected, const std::string& message) {
    if (connected) {
        qDebug() << "FlappyBirdGame: Połączono z sensorem:" << QString::fromStdString(message);
        emit serialConnected();
    } else {
        qDebug() << "FlappyBirdGame: Rozłączono z sensorem:" << QString::fromStdString(message);
        emit serialError(QString::fromStdString("Rozłączono: " + message));
        emit serialDisconnected();
    }
}

void FlappyBirdGame::normalizeForceValue(double rawValue) {
    if (!std::isfinite(rawValue))
        return;
    const double normalizedForce = rawValue / m_maxForce;
    m_currentForce = qBound(0.0, normalizedForce, 1.0);
}

void FlappyBirdGame::cancelStaleFlap() {
    m_inputClock.invalidate();
    m_awaitingNeutral = true;
    m_wasFlapping = false;
    m_flapRequested = false;
    m_requestedFlapForce = 0.0;
}

bool FlappyBirdGame::handleInput(double value) {
    if (!isRunning() || isPaused() || !std::isfinite(value))
        return false;

    if (m_inputClock.isValid() && m_inputClock.elapsed() > 350) cancelStaleFlap();
    m_inputClock.start();
    normalizeForceValue(value);
    if (m_awaitingNeutral) {
        if (m_currentForce <= 0.08) m_awaitingNeutral = false;
        return true;
    }
    // Hysteresis prevents noisy samples around the activation threshold from
    // generating repeated flaps. A new flap requires a real release first.
    const bool isPressing = m_wasFlapping
        ? m_currentForce > 0.08
        : m_currentForce >= 0.12;
    if (isPressing && !m_wasFlapping && !m_flapRequested) {
        // Latch the first accepted edge and its force until the physics tick.
        m_requestedFlapForce = m_currentForce;
        m_flapRequested = true;
    }
    m_wasFlapping = isPressing;
    return true;
}

double FlappyBirdGame::birdVerticalVelocity() const {
    return m_birdVelocity.y();
}

int FlappyBirdGame::activeObstacleCount() const {
    return static_cast<int>(m_obstacles.size());
}

void FlappyBirdGame::resetBird() {
    // Restore the same logical 640x480 proportions on every new session.
    const double scaleX = qMax(0.5, width() / 640.0);
    const double scaleY = qMax(0.5, height() / 480.0);
    m_birdPos = QPointF(width() / 4.0f, height() / 2.0f);
    m_birdVelocity.setX(0.0f);
    m_birdVelocity.setY(0.0f);
    m_birdRadius = static_cast<float>(m_birdBaseRadius * qMin(scaleX, scaleY));
    m_obstacleWidth = static_cast<float>(m_obstacleBaseWidth * scaleX);
}

void FlappyBirdGame::adaptToSize(const QSize& oldSize, const QSize& newSize) {
    if (newSize.width() <= 0 || newSize.height() <= 0)
        return;

    if (oldSize.width() > 0 && oldSize.height() > 0) {
        const double scaleX = static_cast<double>(newSize.width()) / oldSize.width();
        const double scaleY = static_cast<double>(newSize.height()) / oldSize.height();
        const double scaleRadius = qMin(scaleX, scaleY);

        m_birdPos.setX(m_birdPos.x() * scaleX);
        m_birdPos.setY(m_birdPos.y() * scaleY);
        m_birdVelocity.setY(m_birdVelocity.y() * scaleY);
        m_birdRadius = static_cast<float>(qMax(1.0, m_birdRadius * scaleRadius));
        m_obstacleWidth = static_cast<float>(qMax(1.0, m_obstacleWidth * scaleX));
        m_minGapHeight = static_cast<float>(m_minGapHeight * scaleY);
        m_maxGapHeight = static_cast<float>(m_maxGapHeight * scaleY);

        for (Obstacle& obstacle : m_obstacles) {
            obstacle.xPosition = static_cast<float>(obstacle.xPosition * scaleX);
            obstacle.gapY = static_cast<float>(obstacle.gapY * scaleY);
            obstacle.gapHeight = static_cast<float>(obstacle.gapHeight * scaleY);
        }
    } else {
        // A hidden widget may not receive resizeEvent until it is shown.
        // Restore the same logical 640x480 layout at the actual viewport size.
        const double scaleX = qMax(0.5, newSize.width() / 640.0);
        const double scaleY = qMax(0.5, newSize.height() / 480.0);
        const double scaleRadius = qMin(scaleX, scaleY);
        m_birdPos = QPointF(newSize.width() * 0.25, newSize.height() * 0.5);
        m_birdRadius = static_cast<float>(m_birdBaseRadius * scaleRadius);
        m_obstacleWidth = static_cast<float>(m_obstacleBaseWidth * scaleX);
        m_minGapHeight = static_cast<float>(m_minGapHeight * scaleY);
        m_maxGapHeight = static_cast<float>(m_maxGapHeight * scaleY);
    }

    m_birdRadius = static_cast<float>(qMin(
        static_cast<double>(m_birdRadius),
        qMin(newSize.width(), newSize.height()) / 2.0));
    const double radius = m_birdRadius;
    m_birdPos.setX(qBound(radius, m_birdPos.x(),
                          static_cast<double>(newSize.width()) - radius));
    m_birdPos.setY(qBound(radius, m_birdPos.y(),
                          static_cast<double>(newSize.height()) - radius));

    const double safeGapHeight = qMax(
        0.0, static_cast<double>(newSize.height()) - 2.0 * radius);
    for (Obstacle& obstacle : m_obstacles) {
        obstacle.gapHeight = static_cast<float>(
            qBound(0.0, static_cast<double>(obstacle.gapHeight), safeGapHeight));
        const double minGapCenter = radius + obstacle.gapHeight / 2.0;
        const double maxGapCenter = static_cast<double>(newSize.height()) -
                                    radius - obstacle.gapHeight / 2.0;
        obstacle.gapY = static_cast<float>(
            qBound(minGapCenter, static_cast<double>(obstacle.gapY), maxGapCenter));
        obstacle.xPosition = static_cast<float>(qBound(
            -static_cast<double>(m_obstacleWidth),
            static_cast<double>(obstacle.xPosition),
            static_cast<double>(newSize.width())));
    }
}

void FlappyBirdGame::paintEvent(QPaintEvent* event) {
    if (isRunning()) {
        GameEngine::paintEvent(event);
        return;
    }
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, graphicsReduction() < 2);
    painter.setRenderHint(QPainter::TextAntialiasing, false);
    render(painter);
}

void FlappyBirdGame::resizeEvent(QResizeEvent* event) {
    const QSize newSize = event->size();
    adaptToSize(m_lastKnownSize, newSize);
    m_lastKnownSize = newSize;
    m_previousBirdPos = m_birdPos;
    m_previousObstacles = m_obstacles;
    GameEngine::resizeEvent(event);
}

void FlappyBirdGame::spawnObstacle() {
    Obstacle obs;
    obs.xPosition = static_cast<float>(width());
    obs.passed = false;
    
    // Najpierw losuj wysokość luki, potem środek z marginesem na ptaka.
    const float safeHeight = qMax(0.0f, static_cast<float>(height()) - 2.0f * m_birdRadius);
    const float minGap = qMin(m_minGapHeight, safeHeight);
    const float maxGap = qMax(minGap, qMin(m_maxGapHeight, safeHeight));
    obs.gapHeight = minGap + static_cast<float>(QRandomGenerator::global()->generateDouble()) * (maxGap - minGap);
    const float minGapY = m_birdRadius + obs.gapHeight / 2.0f;
    const float maxGapY = static_cast<float>(height()) - m_birdRadius - obs.gapHeight / 2.0f;
    const float centerRange = qMax(0.0f, maxGapY - minGapY);
    obs.gapY = minGapY + static_cast<float>(QRandomGenerator::global()->generateDouble()) * centerRange;
    
    obs.renderId = m_nextRenderId++;
    m_obstacles.push_back(obs);
}

void FlappyBirdGame::updateBird(double deltaTime) {
    // Gravity is continuous; sensor, keyboard and pointer input request discrete
    // impulses. Holding a key or sensor force cannot pin the bird in the air.
    if (m_flapRequested) {
        const float strength = static_cast<float>(qMax(0.55, m_requestedFlapForce));
        const double scaleY = qMax(0.5, height() / 480.0);
        m_birdVelocity.setY(m_flapForce * strength * scaleY);
        m_flapRequested = false;
        m_requestedFlapForce = 0.0;
    }
    const double scaleY = qMax(0.5, height() / 480.0);
    m_birdVelocity.setY(m_birdVelocity.y() + m_gravity * scaleY * deltaTime);

    // Aktualizacja pozycji
    m_birdPos.setY(m_birdPos.y() + m_birdVelocity.y() * deltaTime);
    
    // Ograniczenie do obszaru gry (góra/dół)
    if (m_birdPos.y() - m_birdRadius <= 0) {
        m_birdPos.setY(m_birdRadius);
        m_birdVelocity.setY(0);
    }
    
    // Sprawdzenie czy ptak nie spadł na dół (koniec gry)
    if (m_birdPos.y() + m_birdRadius >= height()) {
        m_birdPos.setY(height() - m_birdRadius);
        m_birdVelocity.setY(0);
        // Koniec gry - ptak dotknął ziemi
        finishSession(false);
    }
}

void FlappyBirdGame::updateObstacles(double deltaTime) {
    // Aktualizacja timera spawnowania
    m_obstacleSpawnTimer += deltaTime;
    
    // Spawnowanie nowych przeszkód
    if (m_obstacleSpawnTimer >= m_obstacleSpawnInterval / m_gameSpeed) {
        spawnObstacle();
        m_obstacleSpawnTimer -= m_obstacleSpawnInterval / m_gameSpeed;
    }
    
    // Aktualizacja pozycji przeszkód
    const double scaleX = qMax(0.5, width() / 640.0);
    float moveDistance = static_cast<float>(m_obstacleSpeed * scaleX * m_gameSpeed * deltaTime * (1.0 + 0.30 * surge()));
    
    for (auto it = m_obstacles.begin(); it != m_obstacles.end(); ) {
        it->xPosition -= moveDistance;
        
        // Sprawdzenie czy ptak minął przeszkodę
        if (!it->passed && it->xPosition + m_obstacleWidth < m_birdPos.x() - m_birdRadius) {
            it->passed = true;
            m_obstaclesPassed++;
            addScore(10); // 10 punktów za każdą miniętą przeszkodę
        }
        
        // Usuwanie przeszkód poza ekranem
        if (it->xPosition + m_obstacleWidth < 0) {
            it = m_obstacles.erase(it);
        } else {
            ++it;
        }
    }
}

void FlappyBirdGame::checkCollisions() {
    // Sprawdzenie kolizji z przeszkodami
    for (const auto& obs : m_obstacles) {
        // Sprawdzenie czy ptak jest w zakresie X przeszkody
        if (m_birdPos.x() + m_birdRadius > obs.xPosition && 
            m_birdPos.x() - m_birdRadius < obs.xPosition + m_obstacleWidth) {
            
            if (!flightGap(obs.gapY, obs.gapHeight, m_birdRadius).contains(m_birdPos.y())) {
                finishSession(false);
                return;
            }
        }
    }
}

void FlappyBirdGame::update(double deltaTime) {
    if (!isRunning() || isPaused() || !std::isfinite(deltaTime) || deltaTime <= 0.0)
        return;
    const QSize currentSize(width(), height());
    if (currentSize != m_lastKnownSize) {
        adaptToSize(m_lastKnownSize, currentSize);
        m_lastKnownSize = currentSize;
    }
    m_previousBirdPos = m_birdPos;
    m_previousObstacles = m_obstacles;
    if (!m_inputClock.isValid() || m_inputClock.elapsed() > 350) {
        cancelStaleFlap();
        return;
    }

    // Start on the first intentional flap. Mid-flight recovery only needs
    // neutral input, so it never forces a flap near the ceiling.
    if (m_awaitingNeutral || (m_waitingForTakeoff && !m_flapRequested)) return;
    m_waitingForTakeoff = false;

    // Ochrona wywołań bezpośrednich: nie wykonuj nieograniczonego skoku czasu.
    deltaTime = qMin(deltaTime, 0.1);

    // Aktualizacja ptaka
    updateBird(deltaTime);
    if (!isRunning()) return;
    
    // Aktualizacja przeszkód
    updateObstacles(deltaTime);
    
    // Sprawdzenie kolizji
    checkCollisions();
}

void FlappyBirdGame::renderInterpolated(QPainter& painter, double alpha)
{
    alpha = qBound(0.0, alpha, 1.0);
    drawFrame(painter, alpha);
}

void FlappyBirdGame::render(QPainter &painter) {
    drawFrame(painter, 1.0);
}

void FlappyBirdGame::drawFrame(QPainter& painter, double alpha) {
    const QPointF bird = alpha == 1.0 ? m_birdPos
        : blendPosition(m_previousBirdPos, m_birdPos, alpha);
    painter.setRenderHint(QPainter::Antialiasing, graphicsReduction() < 2);
    
    int w = width();
    int h = height();
    
    // 1. Tło - gradient niebieski (niebo)
    drawBackdrop(painter, QStringLiteral("FlappyBirdGame"), [&](QPainter& layer) {
        art::sky(layer, rect(), QColor(105, 174, 215), QColor(246, 228, 185), graphicsReduction());

        if (graphicsReduction() == 0)
            art::glow(layer, QPointF(w*.83, h*.22), h*.33, QColor(255, 241, 161, 206));
        // 2. Chmury (dekoracyjne)
        layer.setBrush(QColor(255, 255, 255, 150));
        layer.setPen(Qt::NoPen);
        layer.drawEllipse(w * 0.2, h * 0.15, 60, 30);
        layer.drawEllipse(w * 0.25, h * 0.12, 50, 25);
        layer.drawEllipse(w * 0.7, h * 0.2, 70, 35);
        layer.drawEllipse(w * 0.75, h * 0.17, 55, 28);
    });
    drawAtmosphere(painter, Atmosphere::Hills,rect(),QPointF(.5,bird.y()/qMax(1,h)));
    if (graphicsReduction()<2 && w>32 && h>100) {
        const QRectF lake(0,h*.865,w,h*.135);
        painter.fillRect(lake,QColor(26,104,141,175));
        painter.save();
        painter.setClipRect(lake);
        painter.setPen(Qt::NoPen);
        // Two moving banks and broken reflections stay behind the obstacles.
        for (int layer=1; layer<=2; ++layer) {
            const double span = w/8.0;
            const double travel = std::fmod(m_sceneSeconds*layer/12.0,1.0);
            painter.setBrush(QColor(21,72,83,layer==1 ? 80 : 130));
            for (int i=0;i<=9;++i)
                painter.drawEllipse(QPointF((i-travel)*span,lake.top()),span*.61,
                                    lake.height()*(layer==1 ? .17 : .08));
        }
        painter.setBrush(QColor(255,222,128,95));
        for (int i=0;i<5;++i) {
            const double drift = std::sin(i*1.6+m_sceneSeconds*3.14159265)*m_birdRadius*.34;
            const double y = lake.top()+(lake.bottom()-bird.y())*.06+i*lake.height()*.10;
            painter.drawEllipse(QPointF(bird.x()+drift,y),m_birdRadius*(.85-.1*i),1.25);
        }
        painter.restore();
        drawAtmosphere(painter,Atmosphere::Sea,lake,
                       QPointF(bird.x()/w,(lake.bottom()-bird.y())*.06/lake.height()+.2));
    }
    painter.setPen(Qt::NoPen);
    // 3. Przeszkody (gałęzie drzew)
    for (const auto& current : m_obstacles) {
        auto obs = current;
        if (alpha < 1.0) {
            const auto prior = previousEntity(m_previousObstacles, current);
            if (prior != m_previousObstacles.cend()) {
                obs.xPosition = static_cast<float>(prior->xPosition + (current.xPosition - prior->xPosition) * alpha);
                obs.gapY = static_cast<float>(prior->gapY + (current.gapY - prior->gapY) * alpha);
            }
        }
        // Kolor zależny od trudności
        QColor obstacleColor = getDifficultyColor().darker(110);
        painter.setBrush(QBrush(obstacleColor));
        painter.setPen(QPen(getDifficultyColor().darker(130), 2));
        
        // Górna gałąź
        QRectF topBranch(obs.xPosition, 0, m_obstacleWidth, obs.gapY - obs.gapHeight / 2.0f);
        painter.drawRect(topBranch);
        
        // Dolna gałąź
        QRectF bottomBranch(obs.xPosition, obs.gapY + obs.gapHeight / 2.0f, 
                           m_obstacleWidth, h - (obs.gapY + obs.gapHeight / 2.0f));
        painter.drawRect(bottomBranch);

        // Mark the interval for the centre, allowing for the bird's radius.
        if (!obs.passed && obs.xPosition + m_obstacleWidth >= bird.x() - m_birdRadius) {
            const auto gap = flightGap(obs.gapY, obs.gapHeight, m_birdRadius);
            const double x = obs.xPosition;
            const bool aligned = gap.contains(bird.y());
            painter.save();
            painter.setPen(QPen(aligned ? QColor(78,255,177) : QColor(255,211,95), 2));
            for (double y : {gap.top, gap.bottom})
                painter.drawLine(QPointF(x,y), QPointF(x+9,y));
            if (aligned)
                painter.drawLine(QPointF(x,gap.top), QPointF(x,gap.bottom));
            painter.restore();
        }
        
        // Detale gałęzi (liście/dekoracje)
        painter.setBrush(QBrush(getDifficultyColor()));
        painter.drawEllipse(obs.xPosition + m_obstacleWidth/2 - 10, 
                           topBranch.bottom() - 15, 20, 20);
        painter.drawEllipse(obs.xPosition + m_obstacleWidth/2 + 15, 
                           topBranch.bottom() - 10, 15, 15);
        painter.drawEllipse(obs.xPosition + m_obstacleWidth/2 - 15, 
                           bottomBranch.top() + 5, 18, 18);
    }
    
    if (graphicsReduction() < 2) {
        const double lift = qBound(0.0,1.0-bird.y()/qMax(1,height()),1.0);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(18,39,55,qRound(130-90*lift)));
        painter.drawEllipse(QPointF(bird.x()+lift*14,height()-6),
                            m_birdRadius*(1.1-0.5*lift),3.0);
    }
    // 4. Ptak
    painter.setBrush(QBrush(QColor(240, 205, 70)));
    painter.setPen(QPen(QColor(180, 115, 35), 2));
    painter.drawEllipse(bird, m_birdRadius, m_birdRadius);
    
    // Oczy ptaka
    painter.setBrush(QBrush(Qt::black));
    QPointF eyePos(bird.x() + m_birdRadius/2, bird.y() - m_birdRadius/3);
    painter.drawEllipse(eyePos, m_birdRadius/4, m_birdRadius/4);
    
    // Dziób
    painter.setBrush(QBrush(Qt::red));
    QPointF beakPos(bird.x() + m_birdRadius, bird.y());
    painter.drawEllipse(beakPos, m_birdRadius/2, m_birdRadius/3);
    
    // 5. Wynik
    painter.setPen(QPen(Qt::white, 2));
    painter.setFont(QFont("Arial", 18, QFont::Bold));
    QRectF textRect(0, 0, w, 100);
    drawHud(painter, textRect, Qt::AlignCenter, QString::number(m_score));
    
    // 6. Informacje
    painter.setFont(QFont("Arial", 8));
    drawHud(painter, 10, 20, "Steruj siłą nacisku", true);
    painter.drawText(10, 40, QString("Siła: %1%").arg(static_cast<int>(m_currentForce * 100)));
    painter.drawText(10, 60, QString("Poziom: %1").arg(m_difficultyLevel));
    painter.drawText(10, 80, QString("Prędkość: x%1").arg(m_gameSpeed, 0, 'f', 1));
    painter.drawText(10, 100, QString("Minięto: %1").arg(m_obstaclesPassed));
    
    // 7. Pasek siły (prawa strona)
    int barW = 25;
    int barH = h - 40;
    int barX = w - 35;
    int barY = 20;
    
    painter.setPen(QPen(Qt::white, 2));
    painter.drawRect(barX, barY, barW, barH);
    
    int fillH = static_cast<int>(m_currentForce * barH);
    const QColor forceColor = m_currentForce < 0.45f ? QColor(75, 205, 125)
        : (m_currentForce < 0.75f ? QColor(235, 195, 65) : QColor(225, 85, 75));
    painter.setBrush(forceColor);
    painter.drawRect(barX, barY + barH - fillH, barW, fillH);
    
    // 8. Linia ziemi
    painter.setPen(QPen(QColor(139, 90, 43), 4));
    painter.setBrush(QBrush(QColor(139, 90, 43)));
    painter.drawRect(0, h - 10, w, 10);
    
    if (!isRunning() && !isPaused()) {
        painter.fillRect(QRectF(w * 0.15, h * 0.38, w * 0.70, h * 0.22),
                         QColor(0, 0, 0, 155));
        painter.setPen(Qt::white);
        painter.setFont(QFont("Arial", qMax(12, h / 24), QFont::Bold));
        painter.drawText(QRectF(w * 0.17, h * 0.40, w * 0.66, h * 0.09),
                         Qt::AlignCenter, m_finished ? endHeading() : gameName());
        painter.setFont(QFont("Arial", qMax(9, h / 38)));
        painter.drawText(QRectF(w * 0.17, h * 0.49, w * 0.66, h * 0.08),
                         Qt::AlignCenter, m_finished ? tr("Wynik: %1").arg(getScore()) : tr("Naciśnij Start, aby rozpocząć"));
    }

    if (isRunning() && !isPaused() && (m_awaitingNeutral || m_waitingForTakeoff)) {
        const QRectF prompt(0, h * 0.62, w, qMax(26, h / 10));
        painter.fillRect(prompt, QColor(10, 28, 48, 210));
        painter.setPen(Qt::white);
        painter.setFont(QFont("Arial", qBound(8, w / 42, 16), QFont::Bold));
        drawHud(painter, prompt, Qt::AlignCenter,
                !m_inputClock.isValid() ? tr("Czekam na sygnał") :
                m_awaitingNeutral ? tr("Zwolnij do 8% lub mniej") : tr("Start — nacisk ≥12%"));
    }

    if (isRunning() && !isPaused() && !m_awaitingNeutral && !m_waitingForTakeoff && m_wasFlapping) {
        painter.setFont(QFont("Arial", qBound(8, w / 48, 12), QFont::Bold));
        drawHud(painter, QRectF(4, h-52, w-8, 24), Qt::AlignCenter, tr("Kolejny skok • zwolnij do 8%"));
    }

    // 9. Status połączenia serial
    if (m_serialPort && !m_serialPort->isConnected()) {
        painter.setPen(QPen(Qt::red, 2));
        painter.setFont(QFont("Arial", 9, QFont::Bold));
        painter.drawText(w/2 - 150, 30, "BRAK POŁĄCZENIA Z SENSOREM");
    }
}

QColor FlappyBirdGame::getDifficultyColor() const {
    switch (m_difficultyLevel) {
        case 1: return QColor(34, 139, 34);   // Forest Green
        case 2: return QColor(60, 179, 113);  // Medium Sea Green
        case 3: return QColor(218, 165, 32);  // Goldenrod
        case 4: return QColor(255, 140, 0);   // Dark Orange
        default: return QColor(178, 34, 34);  // Fire Brick Red
    }
}

} // namespace games

