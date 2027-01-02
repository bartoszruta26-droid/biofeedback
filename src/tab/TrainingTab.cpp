#include <cmath>
#include <QDialog>
#include <QCheckBox>
#include "games/ArcadeFeedback.hpp"
#include <memory>
#include <QSettings>
#include <QTreeWidget>
#include <QHeaderView>
#include <QDialogButtonBox>
#include "games/ArcadeJourney.hpp"
#include <QSignalBlocker>
#include "games/GameForce.hpp"
#include "tab/TrainingTab.hpp"
#include "gui/NavigationStyle.hpp"
#include <algorithm>
#include <chrono>
#include <vector>
#include "tab/TrainingAnalyticsWidget.hpp"
#include "measurement/Units.hpp"
#include <QFileDialog>
#include <QMessageBox>
#include <QTextStream>
#include <QFile>
#include <QSaveFile>
#include <QDateTime>
#include <QFont>
#include <QColor>
#include <QStackedWidget>
#include <QScrollArea>
#include <QSplitter>
#include <QResizeEvent>
#include <QTimer>
#include <QDir>
#include <QGuiApplication>
#include <QScreen>
#include <QShortcut>
#include <QToolButton>
#include <QMenu>
#include <QAction>
#include <QKeySequence>
#include <QElapsedTimer>
#include <QPainterPath>
#include <QJsonArray>
#include <QJsonObject>
#include <QUuid>
#include <cmath>
#include <limits>
#include <utility>
#include "games/PongGame.hpp"
#include "games/FlappyBirdGame.hpp"
#include "games/MarioGame.hpp"
#include "games/SinGame.hpp"
#include "games/TanGame.hpp"
#include "games/FunctionTrackGame.hpp"
#include "games/ArkanoidGame.hpp"
#include "games/GalagaGame.hpp"
#include "games/GameFactory.hpp"

namespace {

// Shared software input bounds, not a patient-specific or device safety limit.
constexpr double MaximumTargetForceN = 500.0;
constexpr int MaximumSeriesCount = 20;
constexpr int MaximumRepetitionsPerSeries = 50;
constexpr int MaximumRestSeconds = 300;
constexpr int MaximumPlanExercises = 256;
constexpr double MaximumRestMs = MaximumRestSeconds * 1000.0;
// Software display freshness policy, not a clinically validated limit.
constexpr std::uint64_t MaximumLiveForceAgeNs = 250000000ULL;
constexpr std::uint64_t TraceWindowNs = 7500000000ULL;
std::uint64_t monotonicNowNs() {
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
}
bool freshLiveForce(std::uint64_t sampleNs, std::uint64_t nowNs) {
    return sampleNs != 0 && sampleNs <= nowNs && nowNs - sampleNs < MaximumLiveForceAgeNs;
}

bool validTrainingExercise(const tab::TrainingExercise& exercise)
{
    return !exercise.name.trimmed().isEmpty() &&
        exercise.seriesCount >= 1 && exercise.seriesCount <= MaximumSeriesCount &&
        exercise.repsPerSeries >= 1 && exercise.repsPerSeries <= MaximumRepetitionsPerSeries &&
        std::isfinite(exercise.targetForce) && exercise.targetForce >= 0.0 &&
        exercise.targetForce <= MaximumTargetForceN &&
        (exercise.targetForce > 0.0 || exercise.gameType.trimmed().isEmpty() ||
         exercise.gameType.trimmed().toLower() == QStringLiteral("none")) &&
        std::isfinite(exercise.restTime) && exercise.restTime >= 0.0 &&
        exercise.restTime <= MaximumRestSeconds &&
        std::floor(exercise.restTime) == exercise.restTime;
}

// Plan CSV uses one physical line per exercise. Quote commas and quotes;
// reject multiline fields rather than producing a file we cannot reload.
bool singleLinePlanField(const QString& field)
{
    return !field.contains('\n') && !field.contains('\r');
}

QString encodePlanField(QString field)
{
    if (!field.contains(',') && !field.contains('"')) return field;
    field.replace(QStringLiteral("\""), QStringLiteral("\"\""));
    return QStringLiteral("\"") + field + QStringLiteral("\"");
}

bool splitPlanRow(const QString& line, QStringList& fields)
{
    QString field;
    bool quoted = false, closed = false, atStart = true;
    for (int i = 0; i < line.size(); ++i) {
        const QChar ch = line.at(i);
        if (quoted) {
            if (ch == '"') {
                if (i + 1 < line.size() && line.at(i + 1) == '"') {
                    field += ch;
                    ++i;
                } else {
                    quoted = false;
                    closed = true;
                }
            } else {
                field += ch;
            }
        } else if (ch == ',') {
            fields.append(field);
            field.clear();
            atStart = true;
            closed = false;
            if (fields.size() >= 6) return false;
        } else if (closed) {
            return false;
        } else if (ch == '"') {
            if (!atStart) return false;
            quoted = true;
            atStart = false;
        } else {
            field += ch;
            atStart = false;
        }
    }
    if (quoted || !singleLinePlanField(line)) return false;
    fields.append(field);
    return true;
}

// Preserve the existing completed-series boundary, but never trust cached
// numerical summaries when exporting measurement records.
QVector<biofeedback::training::SeriesSummary> validatedCompletedSeries(
    const tab::ExerciseStats& stats, double targetForce)
{
    using biofeedback::training::RepetitionRecord;
    std::vector<std::vector<RepetitionRecord>> recordsBySeries(
        static_cast<std::size_t>(stats.series.size()));
    for (const auto& repetition : stats.repetitions) {
        if (repetition.seriesIndex > 0 && repetition.seriesIndex <= stats.series.size())
            recordsBySeries[static_cast<std::size_t>(repetition.seriesIndex - 1)]
                .push_back(repetition.measurement);
    }
    QVector<biofeedback::training::SeriesSummary> summaries;
    summaries.reserve(stats.series.size());
    for (const auto& records : recordsBySeries)
        summaries.append(biofeedback::training::summarizeSeries(records, targetForce));
    return summaries;
}

class ProportionalWorkspaceSplitter final : public QSplitter {
public:
    explicit ProportionalWorkspaceSplitter(QWidget* parent = nullptr)
        : QSplitter(Qt::Horizontal, parent) {}

protected:
    void resizeEvent(QResizeEvent* event) override
    {
        QSplitter::resizeEvent(event);
        const int availableWidth = width() - handleWidth();
        if (availableWidth > 0 && count() == 2) {
            const int visualWidth = availableWidth * 89 / 100;
            setSizes({visualWidth, availableWidth - visualWidth});
        }
    }
};

} // namespace

namespace tab {

// ==================== TrainingProgressWidget ====================

TrainingProgressWidget::TrainingProgressWidget(QWidget *parent)
    : QWidget(parent)
    , m_currentExercise(0)
    , m_totalExercises(0)
    , m_currentSeries(0)
    , m_totalSeries(0)
    , m_currentRep(0)
    , m_totalReps(0)
    , m_targetForce(0.0)
    , m_currentForce(0.0)
    , m_sessionTime(0)
{
    setMinimumHeight(280);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
}

void TrainingProgressWidget::setCurrentExercise(int current, int total)
{
    if (m_currentExercise == current && m_totalExercises == total) return;
    m_currentExercise = current;
    m_totalExercises = total;
    m_exerciseLabel = QString{};
    update();
}

void TrainingProgressWidget::setCurrentSeries(int current, int total)
{
    if (m_currentSeries == current && m_totalSeries == total) return;
    m_currentSeries = current;
    m_totalSeries = total;
    m_seriesLabel = QString{};
    update();
}

void TrainingProgressWidget::setCurrentRep(int current, int total)
{
    if (m_currentRep == current && m_totalReps == total) return;
    m_currentRep = current;
    m_totalReps = total;
    m_repLabel = QString{};
    update();
}

void TrainingProgressWidget::setTargetForce(double force)
{
    if (m_targetForce == force) return;
    m_targetForce = force;
    update();
}

double TrainingProgressWidget::traceTimeFraction(std::uint64_t pointNs, std::uint64_t latestNs) noexcept
{
    if (pointNs >= latestNs) return 1.0;
    return std::max(0.0, 1.0 - static_cast<double>(latestNs - pointNs) /
                                      static_cast<double>(TraceWindowNs));
}

void TrainingProgressWidget::setCurrentForce(double force, std::uint64_t ingressNs)
{
    if (!std::isfinite(force) || force < 0.0 || ingressNs == 0) return;
    if (!m_forceHistory.empty() && ingressNs < m_forceHistory.back().ingressNs) return;
    m_currentForce = force;
    m_forceAvailable = true;
    constexpr std::size_t MaximumTraceSamples = 600;
    if (!m_forceHistory.empty() && ingressNs == m_forceHistory.back().ingressNs)
        m_forceHistory.back().force = force;
    else
        m_forceHistory.push_back({force, ingressNs});
    while (m_forceHistory.size() > MaximumTraceSamples ||
           ingressNs - m_forceHistory.front().ingressNs > TraceWindowNs)
        m_forceHistory.pop_front();
    update();
}

void TrainingProgressWidget::clearForceHistory()
{
    m_forceHistory.clear();
    m_currentForce = 0.0;
    m_forceAvailable = false;
    update();
}

void TrainingProgressWidget::setSessionTime(int seconds)
{
    if (m_sessionTime == seconds) return;
    m_sessionTime = seconds;
    update();
}

void TrainingProgressWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    
    // Tło
    painter.fillRect(rect(), QColor(30, 30, 30));
    
    int margin = 10;
    int sectionWidth = (width() - 3 * margin) / 3;
    
    // Empty plans and idle sessions are represented explicitly; never display
    // a phantom "1/0" progress state. Clamp stale indices after plan edits.
    const auto progressLabel = [](QString& cached, const QString& name, int current, int total) -> const QString& {
        if (!cached.isNull()) return cached;
        if (total <= 0) {
            cached = QString("%1 —/0").arg(name);
            return cached;
        }
        const int safeCurrent = qBound(0, current, total - 1);
        cached = QString("%1 %2/%3").arg(name).arg(safeCurrent + 1).arg(total);
        return cached;
    };

    // Sekcja 1: Ćwiczenie
    QRect exerciseRect(margin, margin, sectionWidth - margin, height() - 2 * margin);
    painter.setPen(Qt::white);
    painter.setFont(QFont("Arial", 7, QFont::Bold));
    painter.drawText(exerciseRect, Qt::AlignTop | Qt::AlignHCenter,
                    progressLabel(m_exerciseLabel, QStringLiteral("Ćwiczenie"), m_currentExercise, m_totalExercises));

    // Sekcja 2: Seria
    QRect seriesRect(margin + sectionWidth, margin, sectionWidth - margin, height() - 2 * margin);
    painter.drawText(seriesRect, Qt::AlignTop | Qt::AlignHCenter,
                    progressLabel(m_seriesLabel, QStringLiteral("Seria"), m_currentSeries, m_totalSeries));

    // Sekcja 3: Powtórzenie
    QRect repRect(margin + 2 * sectionWidth, margin, sectionWidth - margin, height() - 2 * margin);
    painter.drawText(repRect, Qt::AlignTop | Qt::AlignHCenter,
                    progressLabel(m_repLabel, QStringLiteral("Powtórzenie"), m_currentRep, m_totalReps));
    
    // Live force magnitude trace: bounded 7.5-second monotonic ingress window.
    // Coalesced GUI observations retain their actual host arrival times.
    const int barHeight = 20;
    const int barY = height() - barHeight - margin;
    const int barWidth = width() - 2 * margin;
    const QRectF traceRect(margin, 42, barWidth, qMax(8, barY - 50));
    if (m_forceHistory.size() >= 2 && traceRect.width() > 1.0 && traceRect.height() > 1.0) {
        double scaleMax = qMax(1.0, m_targetForce * 1.2);
        for (const auto& point : m_forceHistory)
            scaleMax = qMax(scaleMax, point.force * 1.05);

        painter.save();
        painter.setClipRect(traceRect);
        painter.setPen(QPen(QColor(90, 110, 130, 110), 1, Qt::DashLine));
        for (int grid = 1; grid <= 2; ++grid) {
            const qreal y = traceRect.top() + traceRect.height() * grid / 3.0;
            painter.drawLine(QPointF(traceRect.left(), y), QPointF(traceRect.right(), y));
        }

        QVector<QPointF> tracePoints;
        tracePoints.reserve(static_cast<int>(m_forceHistory.size()));
        const auto latestNs = m_forceHistory.back().ingressNs;
        for (const auto& point : m_forceHistory) {
            const qreal x = traceRect.left() +
                traceRect.width() * traceTimeFraction(point.ingressNs, latestNs);
            const qreal y = traceRect.bottom() -
                qBound(0.0, point.force / scaleMax, 1.0) * traceRect.height();
            tracePoints.append(QPointF(x, y));
        }

        QPainterPath trace;
        trace.moveTo(tracePoints.front());
        for (int index = 0; index + 1 < tracePoints.size(); ++index) {
            const QPointF& p1 = tracePoints[index];
            const QPointF& p2 = tracePoints[index + 1];
            // Do not interpolate across an interval already beyond the live
            // signal freshness bound. Leave a visible gap instead.
            if (m_forceHistory[index + 1].ingressNs - m_forceHistory[index].ingressNs
                >= MaximumLiveForceAgeNs) {
                trace.moveTo(p2);
                continue;
            }
            const QPointF& p0 = tracePoints[qMax(0, index - 1)];
            const QPointF& p3 = tracePoints[qMin(index + 2, tracePoints.size() - 1)];
            const qreal lowY = qMin(p1.y(), p2.y());
            const qreal highY = qMax(p1.y(), p2.y());
            QPointF control1 = p1 + (p2 - p0) / 6.0;
            QPointF control2 = p2 - (p3 - p1) / 6.0;
            control1.setY(qBound(lowY, control1.y(), highY));
            control2.setY(qBound(lowY, control2.y(), highY));
            control1.setX(qBound(p1.x(), control1.x(), p2.x()));
            control2.setX(qBound(control1.x(), control2.x(), p2.x()));
            trace.cubicTo(control1, control2, p2);
        }
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(QColor(70, 190, 240), 2.2, Qt::SolidLine,
                            Qt::RoundCap, Qt::RoundJoin));
        painter.drawPath(trace);
        painter.restore();
        painter.setPen(QColor(160, 175, 190));
        painter.setFont(QFont("Arial", 8));
        painter.drawText(traceRect.adjusted(3, 0, -3, -2),
                         Qt::AlignBottom | Qt::AlignLeft, tr("−7,5 s"));
        painter.drawText(traceRect.adjusted(3, 0, -3, -2),
                         Qt::AlignBottom | Qt::AlignRight, tr("0 s (odbiór)"));
    }

    // Pasek siły
    
    // Tło paska
    painter.setBrush(QColor(60, 60, 60));
    painter.setPen(QColor(80, 80, 80));
    painter.drawRoundedRect(margin, barY, barWidth, barHeight, 5, 5);
    
    // Wypełnienie paska
    double forceRatio = m_forceAvailable && m_targetForce > 0 ? m_currentForce / m_targetForce : 0;
    forceRatio = qBound(0.0, forceRatio, 1.0);
    
    QColor forceColor = getForceColorStatic(m_currentForce, m_targetForce);
    painter.setBrush(forceColor);
    painter.setPen(forceColor);
    int fillWidth = static_cast<int>(barWidth * forceRatio);
    if (m_forceAvailable && fillWidth > 0)
        painter.drawRoundedRect(margin, barY, fillWidth, barHeight, 5, 5);
    
    // Tekst na pasku
    painter.setPen(Qt::white);
    painter.setFont(QFont("Arial", 7, QFont::Bold));
    QString forceText = m_forceAvailable ? QString("%1 N").arg(m_currentForce, 0, 'f', 1)
                                        : QStringLiteral("—");
    if (m_forceAvailable && m_targetForce > 0.0 && m_currentForce > m_targetForce)
        forceText += tr(" — powyżej celu");
    painter.drawText(margin, barY, barWidth, barHeight, Qt::AlignCenter, forceText);
}

QColor TrainingProgressWidget::getForceColorStatic(double current, double target)
{
    if (!std::isfinite(current) || !std::isfinite(target) || target <= 0.0) return Qt::gray;
    // Above-target is a distinct training status, not a validated safety limit.
    if (current > target) return QColor(255, 170, 45);

    double ratio = current / target;
    if (ratio < 0.5) return QColor(255, 100, 100);  // Czerwony
    if (ratio < 0.8) return QColor(255, 200, 100);  // Pomarańczowy
    if (ratio < 1.0) return QColor(100, 255, 100);  // Jasnozielony
    return QColor(50, 200, 50);  // Zielony
}

// ==================== TrainingTab ====================

TrainingTab::TrainingTab(QWidget *parent)
    : QWidget(parent)
    , m_mainLayout(nullptr)
    , m_configBox(nullptr)
    , m_exerciseSelector(nullptr)
    , m_btnAddExercise(nullptr)
    , m_btnRemoveExercise(nullptr)
    , m_targetForceSpin(nullptr)
    , m_seriesSpin(nullptr)
    , m_repsSpin(nullptr)
    , m_restTimeSpin(nullptr)
    , m_gameTypeCombo(nullptr)
    , m_controlLayout(nullptr)
    , m_btnStartStop(nullptr)
    , m_btnPauseResume(nullptr)
    , m_btnSave(nullptr)
    , m_progressBox(nullptr)
    , m_progressWidget(nullptr)
    , m_lblCurrentExercise(nullptr)
    , m_lblCurrentSeries(nullptr)
    , m_lblCurrentRep(nullptr)
    , m_lblTimer(nullptr)
    , m_forceBar(nullptr)
    , m_lblCurrentForce(nullptr)
    , m_lblTargetForce(nullptr)
    , m_lblRestTimer(nullptr)
    , m_gameBox(nullptr)
    , m_currentGame(nullptr)
    , m_gameWindow(nullptr)
    , m_btnOpenGame(nullptr)
    , m_activeGameType("none")
    , m_statsBox(nullptr)
    , m_statsContainer(nullptr)
    , m_statsSummaryLabel(nullptr)
    , m_analyticsWidget(nullptr)
    , m_timer(nullptr)
    , m_restTimer(nullptr)
    , m_currentExerciseIndex(0)
    , m_currentSeriesIndex(0)
    , m_currentRepIndex(0)
    , m_sessionTime(0)
    , m_restTimeRemaining(0)
    , m_repetitionDetector()
    , m_currentSeriesRepetitions()
    , m_currentForce(0.0)
    , m_peakForceInRep(0.0)
    , m_serialPort(nullptr)
    , m_measurementEngine(nullptr)
    , m_liveUiTimer(new QTimer(this))
    , m_forceExpiryTimer(new QTimer(this))
{
    m_liveUiTimer->setSingleShot(true);
    m_liveUiTimer->setTimerType(Qt::PreciseTimer);
    // Refresh the game-control presentation at 120 Hz; incoming sensor samples
    // remain authoritative and are coalesced to the newest value.
    m_liveUiTimer->setInterval(8);
    connect(m_liveUiTimer, &QTimer::timeout, this, &TrainingTab::refreshLiveUi);
    m_forceExpiryTimer->setSingleShot(true);
    m_forceExpiryTimer->setTimerType(Qt::PreciseTimer);
    connect(m_forceExpiryTimer, &QTimer::timeout, this, &TrainingTab::expireLiveForceIfStale);
    setupUI();
}

TrainingTab::~TrainingTab()
{
    if (m_measurementEngine && m_measurementCallbackToken) {
        m_measurementEngine->unsubscribe(m_measurementCallbackToken);
        m_measurementCallbackToken = 0;
    }
    stopTraining();
    if (m_gameWindow) {
        m_gameWindow->close();
        delete m_gameWindow;
        m_gameWindow = nullptr;
        m_currentGame = nullptr;
    }
}

void TrainingTab::setupUI()
{
    m_mainLayout = new QVBoxLayout(this);
    m_mainLayout->setSpacing(4);
    m_mainLayout->setContentsMargins(6, 6, 6, 6);

    // Keep the training display, progress and analytics on the left (89%).
    // The exercise plan and its parameters live in a scrollable right column.
    auto* workspaceSplitter = new ProportionalWorkspaceSplitter(this);
    workspaceSplitter->setChildrenCollapsible(false);
    workspaceSplitter->setHandleWidth(5);

    auto* visualScroll = new QScrollArea(workspaceSplitter);
    visualScroll->setWidgetResizable(true);
    visualScroll->setFrameShape(QFrame::NoFrame);
    auto* visualPanel = new QWidget(visualScroll);
    auto* visualLayout = new QVBoxLayout(visualPanel);
    visualLayout->setSpacing(5);
    visualLayout->setContentsMargins(4, 4, 4, 4);

    auto* optionsScroll = new QScrollArea(workspaceSplitter);
    optionsScroll->setWidgetResizable(true);
    optionsScroll->setFrameShape(QFrame::NoFrame);
    optionsScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* optionsPanel = new QWidget(optionsScroll);
    auto* optionsLayout = new QVBoxLayout(optionsPanel);
    optionsLayout->setSpacing(4);
    optionsLayout->setContentsMargins(3, 3, 3, 3);
    auto* optionsHeading = new QLabel(tr("KONFIGURACJA TRENINGU"), optionsPanel);
    optionsHeading->setStyleSheet("font-weight:700;color:#40516a;");
    optionsLayout->addWidget(optionsHeading);

    visualScroll->setWidget(visualPanel);
    optionsScroll->setWidget(optionsPanel);
    workspaceSplitter->addWidget(visualScroll);
    workspaceSplitter->addWidget(optionsScroll);
    // ProportionalWorkspaceSplitter reapplies the 89:11 layout on every resize.
    // The right-hand options sidebar is capped at 11% of the workspace.
    // It remains user-resizable toward a narrower width on large displays.
    connect(workspaceSplitter, &QSplitter::splitterMoved, workspaceSplitter,
            [workspaceSplitter](int position, int) {
        const int availableWidth = workspaceSplitter->width() - workspaceSplitter->handleWidth();
        const int maxVisualWidth = availableWidth * 89 / 100;
        if (position < maxVisualWidth) {
            workspaceSplitter->setSizes({maxVisualWidth, availableWidth - maxVisualWidth});
        }
    });
    m_mainLayout->addWidget(workspaceSplitter, 1);

    // Panel konfiguracji w prawej kolumnie.
    m_configBox = new QGroupBox("Konfiguracja ćwiczenia", optionsPanel);
    m_configBox->setFont(QFont("Arial", 8, QFont::Bold));
    QVBoxLayout* configLayout = new QVBoxLayout(m_configBox);
    configLayout->setSpacing(4);
    auto* planEditor = new QWidget(m_configBox);
    planEditor->setObjectName(QStringLiteral("trainingPlanEditor"));
    auto* planLayout = new QVBoxLayout(planEditor);
    planLayout->setContentsMargins(0, 0, 0, 0);
    planLayout->setSpacing(4);
    auto addTrainingField = [this, configLayout, planLayout](const QString& caption, QWidget* field,
                                                 const QString& name, const QString& description) {
        auto* label = new QLabel(caption, this);
        label->setWordWrap(true);
        label->setBuddy(field);
        field->setAccessibleName(name);
        field->setToolTip(description);
        field->setAccessibleDescription(description);
        auto* target = field == m_gameTypeCombo || field == m_exerciseSelector
            ? configLayout : planLayout;
        target->addWidget(label);
        target->addWidget(field);
    };
    
    m_gameTypeCombo = new QComboBox(this);
    for (const auto& game : games::gameCatalog())
        m_gameTypeCombo->addItem(game.label, game.id);
    m_gameTypeCombo->setMinimumHeight(35);
    m_gameTypeCombo->setFont(QFont("Arial", 7));
    addTrainingField(tr("&Gra:"), m_gameTypeCombo, tr("Gra treningowa"),
                     tr("Wybierz istniejącą grę używaną podczas treningu."));

    auto* atlas = new QPushButton(tr("Mapa kampanii"), this);
    configLayout->addWidget(atlas);
    connect(atlas, &QPushButton::clicked, this, [this]() {
        QDialog map(this);
        map.setWindowTitle(tr("Kampania • 4 rozdziały"));
        map.resize(820, 560);
        auto* layout = new QVBoxLayout(&map);
        auto* progress = new QLabel(&map);
        layout->addWidget(progress);
        auto* tree = new QTreeWidget(&map);
        tree->setHeaderLabels({tr("Misja"), tr("Rekord"), tr("Brąz"), tr("Srebro"), tr("Złoto")});
        tree->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
        layout->addWidget(tree);
        auto* actions = new QDialogButtonBox(QDialogButtonBox::Cancel, &map);
        auto* play = actions->addButton(tr("Graj"), QDialogButtonBox::AcceptRole);
        auto* learn = actions->addButton(tr("Ćwicz sterowanie"), QDialogButtonBox::ActionRole);
        layout->addWidget(actions);
        const QStringList routes[] = {
            {"pong","arkanoid","flappy","mario","car_race"},
            {"sin","tan","cotangent","trapezoid","mixed_functions"},
            {"archer","scorched_earth","galaga","space_docking","submarine_pilot"},
            {"precision_crane","balance_tower","force_maze","reaction_force","rhythm_force","memory_force"}
        };
        const QStringList chapters{tr("I · Zręczność"),tr("II · Tory matematyczne"),
                                   tr("III · Wyprawy"),tr("IV · Precyzja i rytm")};
        QSettings settings("Biofeedback","Biofeedback");
        QTreeWidgetItem* next = nullptr;
        int medals = 0, available = 0;
        for (int chapter=0; chapter<4; ++chapter) {
            auto* section = new QTreeWidgetItem(tree);
            section->setFlags(section->flags() & ~Qt::ItemIsSelectable);
            int earned = 0;
            for (const auto& id : routes[chapter]) {
                const auto* mission = games::missionFor(id);
                if (!mission) continue;
                const int record = settings.value(QStringLiteral("games/%1/campaignBest").arg(id),0).toInt();
                auto* item = new QTreeWidgetItem(section);
                item->setText(0, m_gameTypeCombo->itemText(m_gameTypeCombo->findData(id))
                                 + QStringLiteral(" • ") + QString::fromUtf8(mission->title));
                item->setData(0,Qt::UserRole,id);
                item->setText(1,QString::number(record));
                const int stage = qBound(0, settings.value(QStringLiteral("games/%1/storyStage").arg(id),0).toInt(),3);
                const auto* story = games::storyFor(id);
                if (story) {
                    item->setText(0, item->text(0) + tr("  [%1/3]").arg(stage));
                    item->setToolTip(0,QString::fromUtf8(story->scenes[stage]) + QStringLiteral("\n") + games::controlHint(id));
                }
                int column = 2;
                for (int multiple : {1,3,6}) {
                    const int threshold = multiple*mission->points;
                    item->setText(column++, (record >= threshold ? QStringLiteral("✓ ") : QString()) +
                                             QString::number(threshold));
                }
                earned += mission->rank(record);
                if (!next && stage < 3) next = item;
            }
            section->setText(0, chapters.at(chapter) + tr("   %1/%2").arg(earned).arg(3 * section->childCount()));
            available += 3 * section->childCount();
            medals += earned;
        }
        progress->setText(tr("Medale %1/%2    •    Zdobądź wskazany wynik w jednej rozgrywce.").arg(medals).arg(available));
        tree->expandAll();
        tree->setCurrentItem(next ? next : tree->topLevelItem(0)->child(0));
        connect(actions, &QDialogButtonBox::rejected, &map, &QDialog::reject);
        connect(play, &QPushButton::clicked, &map, &QDialog::accept);
        connect(learn, &QPushButton::clicked, &map, [&map]() { map.done(2); });
        const int mode = map.exec();
        if (!mode || !tree->currentItem()) return;
        const auto id = tree->currentItem()->data(0,Qt::UserRole).toString();
        const int index = m_gameTypeCombo->findData(id);
        if (index < 0 || m_stateMachine.running()) return;
        m_gameTypeCombo->setCurrentIndex(index);
        emit practiceRequested(id, mode == 2);
    });

    auto* practice = new QPushButton(tr("Trening swobodny"), this);
    practice->setToolTip(tr("Uruchom wybraną grę z podpowiedzią i miernikiem siły, bez tworzenia planu."));
    configLayout->addWidget(practice);
    connect(practice, &QPushButton::clicked, this, [this]() {
        emit practiceRequested(m_gameTypeCombo->currentData().toString(), false);
    });
    auto* tutorial = new QPushButton(tr("Samouczek z czujnikiem"), this);
    configLayout->addWidget(tutorial);
    connect(tutorial, &QPushButton::clicked, this, [this]() {
        emit practiceRequested(m_gameTypeCombo->currentData().toString(), true);
    });
    auto* help = new QPushButton(tr("Jak grać?"), this);
    auto* options = new QPushButton(tr("Obraz i dźwięk"), this);
    help->setObjectName(QStringLiteral("trainingGameHelp"));
    options->setObjectName(QStringLiteral("trainingGameOptions"));
    auto* gameActions = new QVBoxLayout;
    gameActions->addWidget(help);
    gameActions->addWidget(options);
    configLayout->addLayout(gameActions);
    connect(options, &QPushButton::clicked, this, [this]() {
        QDialog dialog(this);
        dialog.setWindowTitle(tr("Ustawienia gier"));
        auto* layout = new QVBoxLayout(&dialog);
        QSettings prefs(QStringLiteral("Biofeedback"), QStringLiteral("Biofeedback"));
        auto* profile = new QComboBox(&dialog);
        profile->addItem(tr("Domyślne ustawienia silnika"), QStringLiteral("default"));
        profile->addItem(tr("Oszczędny — do 30 kl./s"), QStringLiteral("performance"));
        profile->addItem(tr("Zrównoważony — do 60 kl./s"), QStringLiteral("balanced"));
        profile->addItem(tr("Wysoka jakość — do 120 kl./s"), QStringLiteral("quality"));
        profile->setAccessibleName(tr("Profil obrazu"));
        profile->setCurrentIndex(qMax(0, profile->findData(prefs.value("games/display/profile").toString())));
        profile->setEnabled(!qEnvironmentVariableIsSet("BIOFEEDBACK_GRAPHICS_PROFILE"));
        layout->addWidget(profile);
        auto* tick = new QCheckBox(tr("Sygnały dźwiękowe gier i metronom"), &dialog);
        tick->setChecked(prefs.value("games/cues", false).toBool());
        if (QStandardPaths::findExecutable("aplay").isEmpty()) {
            tick->setEnabled(false);
            tick->setText(tr("Dźwięk niedostępny — brak aplay"));
        }
        layout->addWidget(tick);
        layout->addWidget(new QLabel(tr("Zmiany obowiązują w nowo otwieranych grach."), &dialog));
        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
        layout->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        if (dialog.exec() != QDialog::Accepted) return;
        if (profile->isEnabled()) prefs.setValue("games/display/profile", profile->currentData());
        if (tick->isEnabled()) prefs.setValue("games/cues", tick->isChecked());
    });
    connect(help, &QPushButton::clicked, this, [this]() {
        QMessageBox::information(this, m_gameTypeCombo->currentText(),
            games::controlHint(m_gameTypeCombo->currentData().toString()));
    });

    m_sinusWaveformCombo = new QComboBox(this);
    m_sinusWaveformCombo->addItem(QStringLiteral("Sinusoidalny"), 0);
    m_sinusWaveformCombo->addItem(QStringLiteral("Trójkątny"), 1);
    m_sinusWaveformCombo->addItem(QStringLiteral("Łagodne plateau"), 2);
    m_sinusWaveformCombo->addItem(QStringLiteral("Piłokształtny"), 3);
    m_sinusWaveformCombo->addItem(QStringLiteral("Impulsowy"), 4);
    m_sinusWaveformCombo->setToolTip(QStringLiteral("Kształt przebiegu celu dla Sinus Force Trainer"));
    m_sinusWaveformCombo->setAccessibleName(tr("Kształt fali gry Sinus Force Trainer"));
    m_sinusWaveformCombo->setAccessibleDescription(m_sinusWaveformCombo->toolTip());
    m_sinusWaveformCombo->setVisible(false);
    configLayout->addWidget(m_sinusWaveformCombo);

    m_sinusDifficultySpin = new QSpinBox(this);
    m_sinusDifficultySpin->setRange(1, 5);
    m_sinusDifficultySpin->setValue(1);
    m_sinusDifficultySpin->setPrefix(QStringLiteral("Trudność gry: "));
    m_sinusDifficultySpin->setVisible(false);
    configLayout->addWidget(m_sinusDifficultySpin);

    m_reactionForceDifficultySpin = new QSpinBox(this);
    m_reactionForceDifficultySpin->setRange(1, 5);
    m_reactionForceDifficultySpin->setValue(1);
    m_reactionForceDifficultySpin->setPrefix(QStringLiteral("Trudność Reaction Force: "));
    const auto reactionDifficultyHelp = tr("Wyższy poziom skraca czas reakcji i zawęża pasmo siły.");
    m_reactionForceDifficultySpin->setToolTip(reactionDifficultyHelp);
    m_reactionForceDifficultySpin->setAccessibleName(tr("Trudność gry Reaction Force"));
    m_reactionForceDifficultySpin->setAccessibleDescription(reactionDifficultyHelp);
    m_reactionForceDifficultySpin->setVisible(false);
    configLayout->addWidget(m_reactionForceDifficultySpin);

    m_sinusAutoDifficultyCheck = new QCheckBox(QStringLiteral("Automatyczna trudność fali"), this);
    m_sinusAutoDifficultyCheck->setChecked(false);
    m_sinusAutoDifficultyCheck->setVisible(false);
    configLayout->addWidget(m_sinusAutoDifficultyCheck);

    const auto makeMathWidthControl = [this, configLayout](const QString& label, int initial) {
        auto* spin = new QSpinBox(this);
        spin->setRange(12, 48);
        spin->setValue(initial);
        spin->setSuffix(QStringLiteral("%"));
        spin->setPrefix(label);
        spin->setVisible(false);
        configLayout->addWidget(spin);
        return spin;
    };
    m_mathSinusWidthSpin = makeMathWidthControl(QStringLiteral("Szerokość sinus/cosinus: "), 25);
    m_mathTangentWidthSpin = makeMathWidthControl(QStringLiteral("Szerokość tangens/kotangens: "), 32);
    m_mathTrapezoidWidthSpin = makeMathWidthControl(QStringLiteral("Szerokość trapezu: "), 38);

    // Persist only the user's starting level, never an in-game promotion.
    const auto difficultyKey = [](const QString& id) {
        return QStringLiteral("games/%1/trainingDifficulty").arg(games::canonicalGameId(id));
    };
    const auto rememberDifficulty = [this, difficultyKey](int level) {
        const auto id = m_gameTypeCombo->currentData().toString();
        if (!games::canonicalGameId(id).isEmpty())
            QSettings("Biofeedback", "Biofeedback").setValue(difficultyKey(id), level);
    };
    for (auto* spin : {m_sinusDifficultySpin, m_reactionForceDifficultySpin})
        connect(spin, QOverload<int>::of(&QSpinBox::valueChanged), this, rememberDifficulty);
    const auto updateSinusOptionsVisibility = [this, difficultyKey](int) {
        const QString selected = m_gameTypeCombo->currentData().toString();
        auto* level = selected == "reaction_force" ? m_reactionForceDifficultySpin : m_sinusDifficultySpin;
        const QSignalBlocker blockLevel(level);
        level->setValue(QSettings("Biofeedback", "Biofeedback").value(difficultyKey(selected), 1).toInt());
        const bool showSin = selected == QStringLiteral("sin");
        m_sinusWaveformCombo->setVisible(showSin);
        m_sinusDifficultySpin->setVisible(showSin || selected == "tan" || selected == "cotangent" ||
            selected == "trapezoid" || selected == "mixed_functions" || selected == "pong" ||
            selected == "arkanoid" || selected == "flappy" || selected == "precision_crane" || selected == "rhythm_force");
        m_sinusAutoDifficultyCheck->setVisible(showSin);
        const bool mixed = selected == QStringLiteral("mixed_functions");
        if (m_mathSinusWidthSpin) m_mathSinusWidthSpin->setVisible(mixed);
        if (m_mathTangentWidthSpin)
            m_mathTangentWidthSpin->setVisible(mixed || selected == QStringLiteral("cotangent"));
        if (m_mathTrapezoidWidthSpin)
            m_mathTrapezoidWidthSpin->setVisible(mixed || selected == QStringLiteral("trapezoid"));
    };
    const auto updateReactionForceOptionsVisibility = [this](int) {
        const bool show = m_gameTypeCombo->currentData().toString() == QStringLiteral("reaction_force");
        if (m_reactionForceDifficultySpin)
            m_reactionForceDifficultySpin->setVisible(show);
    };
    connect(m_gameTypeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, updateReactionForceOptionsVisibility);
    updateReactionForceOptionsVisibility(m_gameTypeCombo->currentIndex());
    connect(m_gameTypeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, updateSinusOptionsVisibility);
    updateSinusOptionsVisibility(m_gameTypeCombo->currentIndex());
    
    m_exerciseSelector = new QComboBox(this);
    m_exerciseSelector->setMinimumWidth(0);
    m_exerciseSelector->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_exerciseSelector->setMinimumHeight(35);
    m_exerciseSelector->setFont(QFont("Arial", 7));
    addTrainingField(tr("Ćw&iczenie:"), m_exerciseSelector, tr("Ćwiczenie"),
                     tr("Wybierz ćwiczenie z dostępnego planu."));
    
    m_targetForceSpin = new QDoubleSpinBox(this);
    m_targetForceSpin->setRange(0, MaximumTargetForceN);
    m_targetForceSpin->setValue(50.0);
    m_targetForceSpin->setDecimals(1);
    m_targetForceSpin->setMinimumHeight(35);
    m_targetForceSpin->setFont(QFont("Arial", 7));
    addTrainingField(tr("Siła &celu [N]:"), m_targetForceSpin, tr("Siła celu w niutonach"),
                     tr("Docelowy moduł siły w niutonach (N)."));
    
    m_seriesSpin = new QSpinBox(this);
    m_seriesSpin->setRange(1, MaximumSeriesCount);
    m_seriesSpin->setValue(3);
    m_seriesSpin->setMinimumHeight(35);
    m_seriesSpin->setFont(QFont("Arial", 7));
    addTrainingField(tr("&Serie:"), m_seriesSpin, tr("Liczba serii"),
                     tr("Liczba serii ćwiczenia."));
    
    m_repsSpin = new QSpinBox(this);
    m_repsSpin->setRange(1, MaximumRepetitionsPerSeries);
    m_repsSpin->setValue(8);
    m_repsSpin->setMinimumHeight(35);
    m_repsSpin->setFont(QFont("Arial", 7));
    addTrainingField(tr("Pow&tórzenia:"), m_repsSpin, tr("Powtórzenia w serii"),
                     tr("Liczba powtórzeń w każdej serii."));
    
    m_restTimeSpin = new QSpinBox(this);
    m_restTimeSpin->setRange(0, MaximumRestSeconds);
    m_restTimeSpin->setValue(60);
    m_restTimeSpin->setMinimumHeight(35);
    m_restTimeSpin->setFont(QFont("Arial", 7));
    addTrainingField(tr("&Odpoczynek [s]:"), m_restTimeSpin, tr("Odpoczynek w sekundach"),
                     tr("Czas odpoczynku między seriami, w sekundach."));

    auto* togglePlan = new QToolButton(m_configBox);
    togglePlan->setObjectName(QStringLiteral("trainingPlanToggle"));
    togglePlan->setText(tr("Parametry planu"));
    togglePlan->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    togglePlan->setCheckable(true);
    togglePlan->setArrowType(Qt::RightArrow);
    togglePlan->setMinimumHeight(35);
    togglePlan->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    togglePlan->setAccessibleDescription(tr("Pokaż lub ukryj parametry oraz dodawanie i usuwanie ćwiczeń."));
    configLayout->addWidget(togglePlan);
    configLayout->addWidget(planEditor);
    planEditor->hide();
    connect(togglePlan, &QToolButton::toggled, planEditor, [togglePlan, planEditor](bool expanded) {
        togglePlan->setArrowType(expanded ? Qt::DownArrow : Qt::RightArrow);
        planEditor->setVisible(expanded);
    });

    m_btnAddExercise = new QPushButton("Dodaj", this);
    m_btnAddExercise->setAccessibleName(tr("Dodaj ćwiczenie do planu"));
    gui::navigation::configureButton(*m_btnAddExercise, gui::navigation::ButtonRole::Primary,
        QStringLiteral("list-add"), QStyle::SP_DialogApplyButton);
    m_btnAddExercise->setMaximumWidth(80);
    m_btnAddExercise->setMinimumHeight(35);
    m_btnAddExercise->setFont(QFont("Arial", 7, QFont::Bold));
    planLayout->addWidget(m_btnAddExercise);
    
    m_btnRemoveExercise = new QPushButton("Usuń", this);
    m_btnRemoveExercise->setAccessibleName(tr("Usuń wybrane ćwiczenie z planu"));
    gui::navigation::configureButton(*m_btnRemoveExercise, gui::navigation::ButtonRole::Destructive,
        QStringLiteral("list-remove"), QStyle::SP_TrashIcon);
    m_btnRemoveExercise->setMaximumWidth(80);
    m_btnRemoveExercise->setMinimumHeight(35);
    m_btnRemoveExercise->setFont(QFont("Arial", 7));
    planLayout->addWidget(m_btnRemoveExercise);
    
    // Plan file operations belong to the configuration pane. They inherit
    // the same disabled state as exercise editing during active/paused sessions.
    auto* planFiles = new QToolButton(m_configBox);
    planFiles->setObjectName(QStringLiteral("trainingPlanFiles"));
    gui::navigation::configureButton(*planFiles, gui::navigation::ButtonRole::Secondary,
        QStringLiteral("folder-open"), QStyle::SP_DirOpenIcon);
    planFiles->setText(tr("Plan…"));
    planFiles->setToolTip(tr("Wczytaj lub eksportuj plan ćwiczeń w formacie CSV"));
    planFiles->setAccessibleDescription(planFiles->toolTip());
    planFiles->setMinimumHeight(35);
    planFiles->setPopupMode(QToolButton::InstantPopup);
    planFiles->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    auto* planMenu = new QMenu(planFiles);
    planMenu->setAccessibleName(tr("Pliki planu treningowego"));
    auto* importPlan = planMenu->addAction(tr("Wczytaj plan CSV…"));
    importPlan->setObjectName(QStringLiteral("trainingImportPlan"));
    connect(importPlan, &QAction::triggered, this, &TrainingTab::onLoadPlan);
    auto* exportPlan = planMenu->addAction(tr("Eksportuj plan CSV…"));
    exportPlan->setObjectName(QStringLiteral("trainingExportPlan"));
    connect(exportPlan, &QAction::triggered, this, &TrainingTab::onExportPlan);
    planFiles->setMenu(planMenu);
    configLayout->addWidget(planFiles);
    optionsLayout->addWidget(m_configBox);
    
    // Panel sterowania
    m_controlLayout = new QHBoxLayout();
    m_controlLayout->setSpacing(12);
    
    m_btnStartStop = new QPushButton("Start", this);
    m_btnStartStop->setAccessibleName(tr("Rozpocznij trening"));
    m_btnStartStop->setToolTip(tr("Rozpocznij trening według bieżącego planu."));
    gui::navigation::configureButton(*m_btnStartStop, gui::navigation::ButtonRole::Primary,
        QStringLiteral("media-playback-start"), QStyle::SP_MediaPlay);
    m_btnStartStop->setMinimumHeight(45);
    m_btnStartStop->setFont(QFont("Arial", 8, QFont::Bold));
    m_controlLayout->addWidget(m_btnStartStop);
    
    m_btnPauseResume = new QPushButton("Pauza", this);
    m_btnPauseResume->setAccessibleName(tr("Wstrzymaj trening"));
    m_btnPauseResume->setToolTip(tr("Wstrzymaj trening bez kończenia sesji."));
    m_btnPauseResume->setAccessibleDescription(m_btnPauseResume->toolTip());
    gui::navigation::configureButton(*m_btnPauseResume, gui::navigation::ButtonRole::Secondary,
        QStringLiteral("media-playback-pause"), QStyle::SP_MediaPause);
    m_btnPauseResume->setMinimumHeight(40);
    m_btnPauseResume->setFont(QFont("Arial", 8));
    m_btnPauseResume->setEnabled(false);
    m_controlLayout->addWidget(m_btnPauseResume);
    
    m_btnSave = new QPushButton(tr("Eksport wyników CSV…"), this);
    m_btnSave->setObjectName(QStringLiteral("trainingExportResults"));
    gui::navigation::configureButton(*m_btnSave, gui::navigation::ButtonRole::Secondary,
        QStringLiteral("document-save"), QStyle::SP_DialogSaveButton);
    m_btnSave->setToolTip(tr("Eksportuj wyniki treningu do pliku CSV. Historia sesji jest zapisywana osobno."));
    m_btnSave->setAccessibleDescription(m_btnSave->toolTip());
    m_btnSave->setMinimumHeight(35);
    m_btnSave->setFont(QFont("Arial", 7));
    m_controlLayout->addWidget(m_btnSave);
    
    visualLayout->addLayout(m_controlLayout);
    
    // Panel postępu
    m_progressBox = new QGroupBox("Postęp treningu", this);
    QVBoxLayout* progressLayout = new QVBoxLayout(m_progressBox);
    
    m_progressWidget = new TrainingProgressWidget(this);
    progressLayout->addWidget(m_progressWidget);
    
    QHBoxLayout* infoLayout = new QHBoxLayout();
    
    m_lblCurrentExercise = new QLabel("Ćwiczenie: -", this);
    infoLayout->addWidget(m_lblCurrentExercise);
    
    m_lblCurrentSeries = new QLabel("Seria: -", this);
    infoLayout->addWidget(m_lblCurrentSeries);
    
    m_lblCurrentRep = new QLabel("Powtórzenie: -", this);
    infoLayout->addWidget(m_lblCurrentRep);
    
    m_lblTimer = new QLabel("Czas: 00:00", this);
    m_lblTimer->setFont(QFont("Arial", 7, QFont::Bold));
    infoLayout->addWidget(m_lblTimer);
    
    progressLayout->addLayout(infoLayout);
    
    QHBoxLayout* forceLayout = new QHBoxLayout();
    forceLayout->addWidget(new QLabel("Aktualna siła:", this));
    
    m_lblCurrentForce = new QLabel(QStringLiteral("—"), this);
    m_lblCurrentForce->setToolTip(tr("Moduł siły [N]. Siła ze znakiem zależy od kalibracji i polaryzacji czujnika."));
    m_lblCurrentForce->setFont(QFont("Arial", 8, QFont::Bold));
    forceLayout->addWidget(m_lblCurrentForce);
    
    forceLayout->addWidget(new QLabel("Cel:", this));
    m_lblTargetForce = new QLabel(QStringLiteral("—"), this);
    forceLayout->addWidget(m_lblTargetForce);
    
    m_forceBar = new QProgressBar(this);
    m_forceBar->setRange(0, 100);
    m_forceBar->setValue(0);
    m_forceBar->setFormat(QStringLiteral("—"));
    forceLayout->addWidget(m_forceBar);
    
    m_lblRestTimer = new QLabel("", this);
    m_lblRestTimer->setFont(QFont("Arial", 8, QFont::Bold));
    m_lblRestTimer->setStyleSheet("color: yellow;");
    forceLayout->addWidget(m_lblRestTimer);
    
    progressLayout->addLayout(forceLayout);
    
    visualLayout->addWidget(m_progressBox, 2);
    
    // The game is hosted in a separate, non-modal fullscreen QDialog.
    // Keep a reopen control in the training workspace instead of embedding it.
    m_gameBox = new QGroupBox("Gra treningowa", this);
    QVBoxLayout* gameLayout = new QVBoxLayout(m_gameBox);
    gameLayout->setContentsMargins(0, 0, 0, 0);
    gameLayout->setSpacing(0);

    m_btnOpenGame = new QPushButton(
        tr("Otwórz grę w osobnym oknie pełnoekranowym"), m_gameBox);
    m_btnOpenGame->setMinimumHeight(54);
    gui::navigation::configureButton(*m_btnOpenGame, gui::navigation::ButtonRole::Secondary,
        QStringLiteral("view-fullscreen"), QStyle::SP_TitleBarMaxButton);
    m_btnOpenGame->setEnabled(false);
    m_btnOpenGame->setToolTip(
        tr("Gra działa w niezależnym oknie. Klawisz Esc przywraca okno z paskiem tytułu."));
    gameLayout->addWidget(m_btnOpenGame);
    connect(m_btnOpenGame, &QPushButton::clicked, this, &TrainingTab::showGameWindow);

    visualLayout->addWidget(m_gameBox, 0);
    
    // Tabela statystyk
    m_statsBox = new QGroupBox("Statystyki sesji", this);
    QVBoxLayout* statsLayout = new QVBoxLayout(m_statsBox);
    
    m_statsContainer = new QWidget(this);
    QVBoxLayout* statsContentLayout = new QVBoxLayout(m_statsContainer);
    statsContentLayout->setContentsMargins(4, 4, 4, 4);
    m_statsSummaryLabel = new QLabel("Brak zarejestrowanych powtórzeń.", m_statsContainer);
    m_statsSummaryLabel->setWordWrap(true);
    statsContentLayout->addWidget(m_statsSummaryLabel);
    m_analyticsWidget = new TrainingAnalyticsWidget(m_statsContainer);
    statsContentLayout->addWidget(m_analyticsWidget, 1);
    statsLayout->addWidget(m_statsContainer);
    
    visualLayout->addWidget(m_statsBox, 3);
    visualLayout->addStretch(1);
    optionsLayout->addStretch(1);
    
    // TrainingTab nie posiada własnego terminala debugowego.
    // Wszystkie wiadomości debugowe są wysyłane do DebugManager,
    // który przekazuje je do centralnej zakładki DebugTab.
    
    // Timer
    m_timer = new QTimer(this);
    m_timer->setInterval(1000);  // 1 Hz — licznik sesji zwiększa się raz na sekundę
    
    m_restTimer = new QTimer(this);
    m_restTimer->setInterval(100);  // 10 Hz; remaining time is measured monotonically
    
    // Połączenia sygnałów
    connect(m_btnStartStop, &QPushButton::clicked, this, &TrainingTab::onStartStopClicked);
    connect(m_btnPauseResume, &QPushButton::clicked, this, &TrainingTab::onPauseResumeClicked);
    connect(m_btnSave, &QPushButton::clicked, this, &TrainingTab::onSaveResults);
    connect(m_btnAddExercise, &QPushButton::clicked, this, [this]() {
        TrainingExercise ex;
        ex.name = QString("Ćwiczenie %1").arg(m_exercisePlan.size() + 1);
        ex.targetForce = m_targetForceSpin->value();
        ex.seriesCount = m_seriesSpin->value();
        ex.repsPerSeries = m_repsSpin->value();
        ex.restTime = m_restTimeSpin->value();
        ex.gameType = m_gameTypeCombo->currentData().toString();
        addExercise(ex);
    });
    connect(m_btnRemoveExercise, &QPushButton::clicked, this, [this]() {
        int idx = m_exerciseSelector->currentIndex();
        if (idx >= 0) {
            removeExercise(idx);
        }
    });
    connect(m_exerciseSelector, QOverload<int>::of(&QComboBox::currentIndexChanged), 
            this, &TrainingTab::onExerciseSelected);
    connect(m_timer, &QTimer::timeout, this, &TrainingTab::onTimerTick);
    connect(m_restTimer, &QTimer::timeout, this, [this]() {
        updateRestDisplay();
        if (m_restTimeRemaining <= 0) {
            m_restTimer->stop();
            advanceAfterRest();
        }
    });
}

void TrainingTab::addExercise(const TrainingExercise& exercise)
{
    if (m_stateMachine.running() || m_exercisePlan.size() >= MaximumPlanExercises ||
        !validTrainingExercise(exercise)) {
        addDebugMessage(tr("Odrzucono ćwiczenie: nieprawidłowe parametry lub aktywna sesja."), "WARNING");
        return;
    }
    m_exercisePlan.append(exercise);
    ExerciseStats stats;
    stats.exerciseName = exercise.name;
    m_exerciseStats.append(stats);
    
    m_exerciseSelector->addItem(exercise.name);
    updateDisplay();
}

void TrainingTab::removeExercise(int index)
{
    if (m_stateMachine.running() || index < 0 || index >= m_exercisePlan.size()) return;
    
    m_exercisePlan.removeAt(index);
    m_exerciseStats.removeAt(index);
    m_exerciseSelector->removeItem(index);
    // Removing the selected item can keep the same numeric combo index.
    // Always synchronize the remaining record, not just index changes.
    onExerciseSelected(m_exerciseSelector->currentIndex());
}

void TrainingTab::clearPlan()
{
    if (m_stateMachine.running()) return;
    m_exercisePlan.clear();
    m_exerciseStats.clear();
    m_exerciseSelector->clear();
    m_currentExerciseIndex = 0;
    m_currentSeriesIndex = 0;
    m_currentRepIndex = 0;
    updateDisplay();
}

QVector<TrainingExercise> TrainingTab::getExercisePlan() const
{
    return m_exercisePlan;
}

void TrainingTab::setCurrentExerciseIndex(int index)
{
    if (m_stateMachine.running()) return;
    if (index >= 0 && index < m_exercisePlan.size()) {
        if (m_exerciseSelector->currentIndex() == index)
            onExerciseSelected(index);
        else
            m_exerciseSelector->setCurrentIndex(index);
    }
}

void TrainingTab::startTraining()
{
    if (!m_stateMachine.canStart()) return;
    if (m_exercisePlan.isEmpty()) {
        QMessageBox::warning(this, "Brak planu", "Rozwiń „Parametry planu” i dodaj ćwiczenie lub wybierz trening swobodny.");
        return;
    }
    if (m_exercisePlan.size() > MaximumPlanExercises ||
        !std::all_of(m_exercisePlan.cbegin(), m_exercisePlan.cend(), validTrainingExercise)) {
        QMessageBox::warning(this, tr("Nieprawidłowy plan"),
                             tr("Sprawdź zakresy parametrów planu treningowego."));
        return;
    }
    if (!m_serialPort || !m_serialPort->isConnected()) {
        QMessageBox::warning(this, tr("Brak urządzenia"),
                             tr("Podłącz czujnik HX711 przed rozpoczęciem treningu."));
        return;
    }

    if (!m_sensorCalibrationReady) {
        QMessageBox::warning(this, tr("Brak kalibracji"),
                             tr("Zapisz i wczytaj profil kalibracji HX711 przed rozpoczęciem treningu."));
        return;
    }

    if (m_analyticsWidget && !m_analyticsWidget->beginSession()) {
        QMessageBox::warning(this, tr("Niezapisana sesja"),
                             tr("Zapisz poprzednią sesję treningową przed rozpoczęciem kolejnej."));
        return;
    }
    if (!m_stateMachine.start()) return;
    {
        std::lock_guard<std::mutex> lock(m_measurementQueueMutex);
        m_measurementQueue.clear();
        m_droppedMeasurementSamples = 0;
    }
    m_sessionDroppedMeasurementSamples = 0;
    m_sessionQueueLossKnown = true;
    m_sessionTime = 0;
    m_restTimeRemaining = 0;
    m_restDurationMs = 0;
    m_restClock.invalidate();
    m_sessionElapsedOffsetMs = 0;
    m_lastCheckpointSeconds = -1;
    m_trainingClock.reset();
    m_sessionClock.start();
    m_uiDispatchLatencyWindowMs.clear();
    m_lastDispatchLatencyReportMs = 0;
    invalidateLiveForce();
    m_progressWidget->clearForceHistory();
    m_activeSessionId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    m_sessionStartedAtUtc = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
    m_trainingClock.update(0, true);
    m_currentExerciseIndex = 0;
    m_currentSeriesIndex = 0;
    m_currentRepIndex = 0;
    m_currentSeriesRepetitions.clear();
    m_repetitionDetector.reset();
    for (int i = 0; i < m_exerciseStats.size(); ++i) {
        ExerciseStats fresh;
        fresh.exerciseName = m_exercisePlan[i].name;
        m_exerciseStats[i] = fresh;
    }
    refreshAnalytics();
    
    // Inicjalizacja pierwszego ćwiczenia
    loadNextExercise();
    
    // Uruchomienie timera
    m_timer->start();
    
    // Aktualizacja UI
    m_btnStartStop->setText("Stop");
    m_btnStartStop->setAccessibleName(tr("Zakończ trening"));
    m_btnStartStop->setToolTip(tr("Zakończ bieżący trening i zachowaj zarejestrowane wyniki."));
    gui::navigation::configureButton(*m_btnStartStop, gui::navigation::ButtonRole::Stop,
        QStringLiteral("media-playback-stop"), QStyle::SP_MediaStop);
    m_btnPauseResume->setEnabled(true);
    m_btnPauseResume->setText("Pauza");
    m_btnPauseResume->setAccessibleName(tr("Wstrzymaj trening"));
    m_btnPauseResume->setToolTip(tr("Wstrzymaj trening bez kończenia sesji."));
    m_btnPauseResume->setAccessibleDescription(m_btnPauseResume->toolTip());
    gui::navigation::configureButton(*m_btnPauseResume, gui::navigation::ButtonRole::Secondary,
        QStringLiteral("media-playback-pause"), QStyle::SP_MediaPause);
    m_configBox->setEnabled(false);
    m_btnSave->setEnabled(false);
    
    if (!saveExecutionCheckpoint())
        addDebugMessage("Nie udało się utworzyć początkowego punktu kontrolnego sesji.", "ERROR");
    emit trainingStarted();
}

void TrainingTab::stopTraining(bool completed)
{
    if (!m_stateMachine.running()) return;

    updateSessionClocks();
    // Finalize already observed overflow loss even if the GUI drain event has
    // not run yet. Intentionally discarded post-stop samples are not overflow.
    {
        std::lock_guard<std::mutex> lock(m_measurementQueueMutex);
        recordTrainingQueueLoss(m_droppedMeasurementSamples);
        m_droppedMeasurementSamples = 0;
        m_measurementQueue.clear();
    }
    if (completed) m_stateMachine.complete();
    else m_stateMachine.interrupt();
    m_timer->stop();
    m_restTimer->stop();

    // Stop the game before snapshotting analytics: gameEnded may add final points.
    if (m_currentGame && m_currentGame->isRunning())
        m_currentGame->stop();
    if (m_gameWindow) m_gameWindow->hide();

    refreshAnalytics();
    if (m_analyticsWidget) {
        m_analyticsWidget->setSessionCompleted(completed);
        m_analyticsWidget->setExecutionState(buildExecutionCheckpoint());
        if (!m_analyticsWidget->saveSessionAutomatically())
            addDebugMessage("Nie udało się automatycznie zapisać sesji treningowej; sesja pozostaje do ponownego zapisu.", "ERROR");
    }

    m_repetitionDetector.reset();
    invalidateLiveForce();
    
    // Aktualizacja UI
    m_btnStartStop->setText("Start");
    m_btnStartStop->setAccessibleName(tr("Rozpocznij trening"));
    m_btnStartStop->setToolTip(tr("Rozpocznij trening według bieżącego planu."));
    gui::navigation::configureButton(*m_btnStartStop, gui::navigation::ButtonRole::Primary,
        QStringLiteral("media-playback-start"), QStyle::SP_MediaPlay);
    m_btnPauseResume->setEnabled(false);
    m_btnPauseResume->setText("Pauza");
    m_btnPauseResume->setAccessibleName(tr("Wstrzymaj trening"));
    m_btnPauseResume->setToolTip(tr("Wstrzymaj trening bez kończenia sesji."));
    m_btnPauseResume->setAccessibleDescription(m_btnPauseResume->toolTip());
    gui::navigation::configureButton(*m_btnPauseResume, gui::navigation::ButtonRole::Secondary,
        QStringLiteral("media-playback-pause"), QStyle::SP_MediaPause);
    m_configBox->setEnabled(true);
    m_btnSave->setEnabled(true);
    
    // Reset wyświetlaczy
    m_progressWidget->setCurrentExercise(0, 0);
    m_progressWidget->setCurrentSeries(0, 0);
    m_progressWidget->setCurrentRep(0, 0);
    m_lblTimer->setText("Czas: 00:00");
    m_lblRestTimer->setText("");
    
    emit trainingStopped();
}

void TrainingTab::pauseTraining()
{
    if (!m_stateMachine.running() || !m_stateMachine.pause()) return;

    invalidateLiveForce();
    updateSessionClocks();
    if (m_stateMachine.resting() && m_restClock.isValid()) {
        // Preserve the exact millisecond remainder; the label is rounded up
        // for display only and must not extend the actual rest interval.
        m_restDurationMs = qMax<qint64>(0, m_restDurationMs - m_restClock.elapsed());
        m_restTimeRemaining = static_cast<int>((m_restDurationMs + 999) / 1000);
        m_lblRestTimer->setText(QString("Odpoczynek: %1 s").arg(m_restTimeRemaining));
    }
    m_restTimer->stop();
    
    if (m_currentGame && m_currentGame->isRunning()) {
        m_currentGame->pause();
    }
    
    m_btnPauseResume->setText("Wznów");
    m_btnPauseResume->setAccessibleName(tr("Wznów trening"));
    m_btnPauseResume->setToolTip(tr("Wznów wstrzymaną sesję po sprawdzeniu gotowości czujnika."));
    m_btnPauseResume->setAccessibleDescription(m_btnPauseResume->toolTip());
    gui::navigation::configureButton(*m_btnPauseResume, gui::navigation::ButtonRole::Secondary,
        QStringLiteral("media-playback-start"), QStyle::SP_MediaPlay);
    
    if (!saveExecutionCheckpoint())
        addDebugMessage("Nie udało się zapisać punktu kontrolnego pauzy.", "ERROR");
    emit trainingPaused();
}

void TrainingTab::resumeTraining()
{
    if (!m_stateMachine.running() || !m_stateMachine.paused()) return;
    if (!m_serialPort || !m_serialPort->isConnected() || !m_sensorCalibrationReady ||
        !m_measurementEngine) {
        QMessageBox::warning(this, tr("Brak gotowości czujnika"),
                             tr("Przed wznowieniem przywróć połączenie i kalibrację czujnika."));
        return;
    }

    // Use the latest committed sample, not the last displayed GUI value.
    // 250 ms is a conservative host-side freshness policy, not a validated
    // metrological or clinical safety threshold.
    constexpr std::uint64_t MaximumResumeSampleAgeNs = 250000000ULL;
    const auto history = m_measurementEngine->history();
    const auto nowNs = static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
    if (history.empty()) {
        QMessageBox::warning(this, tr("Brak pomiaru"), tr("Poczekaj na aktualny pomiar siły."));
        return;
    }
    const auto& latest = history.back();
    if (!latest.isValid() || latest.unit != "N" || !std::isfinite(latest.value) ||
        latest.ingestMonotonicNs == 0 || latest.ingestMonotonicNs > nowNs ||
        nowNs - latest.ingestMonotonicNs > MaximumResumeSampleAgeNs) {
        QMessageBox::warning(this, tr("Nieaktualny pomiar"), tr("Poczekaj na aktualny, prawidłowy pomiar siły."));
        return;
    }
    if (!m_stateMachine.resume()) return;

    if (m_stateMachine.resting()) {
        // m_restDurationMs already contains the exact frozen remainder.
        m_restClock.restart();
        m_restTimer->start();
    }
    
    if (m_currentGame && m_currentGame->isPaused()) {
        m_currentGame->resume();
    }
    if (!m_stateMachine.resting()) armInitialForceDeadline();
    
    m_btnPauseResume->setText("Pauza");
    m_btnPauseResume->setAccessibleName(tr("Wstrzymaj trening"));
    m_btnPauseResume->setToolTip(tr("Wstrzymaj trening bez kończenia sesji."));
    m_btnPauseResume->setAccessibleDescription(m_btnPauseResume->toolTip());
    gui::navigation::configureButton(*m_btnPauseResume, gui::navigation::ButtonRole::Secondary,
        QStringLiteral("media-playback-pause"), QStyle::SP_MediaPause);
    
    if (!saveExecutionCheckpoint())
        addDebugMessage("Nie udało się zapisać punktu kontrolnego wznowienia.", "ERROR");
    emit trainingResumed();
}

bool TrainingTab::isTrainingActive() const
{
    return m_stateMachine.running() && !m_stateMachine.paused();
}

bool TrainingTab::isTrainingPaused() const
{
    return m_stateMachine.paused();
}

void TrainingTab::setSerialConnection(std::shared_ptr<sensor::SerialCommunication> serial)
{
    // Serial ownership and acquisition stay in MainWindow/MeasurementTab.
    // Training receives calibrated samples only through MeasurementEngine.
    m_serialPort = std::move(serial);
}

void TrainingTab::setMeasurementEngine(
    std::shared_ptr<biofeedback::measurement::MeasurementEngine> engine)
{
    if (m_measurementEngine && m_measurementCallbackToken) {
        m_measurementEngine->unsubscribe(m_measurementCallbackToken);
        m_measurementCallbackToken = 0;
    }
    {
        std::lock_guard<std::mutex> lock(m_measurementQueueMutex);
        if (m_stateMachine.running()) recordTrainingQueueLoss(m_droppedMeasurementSamples);
        m_measurementQueue.clear();
        m_droppedMeasurementSamples = 0;
    }
    invalidateLiveForce();
    m_measurementEngine = std::move(engine);
    if (!m_measurementEngine) return;

    m_measurementCallbackToken = m_measurementEngine->subscribe(
        [this](const biofeedback::measurement::MeasurementSample& sample) {
            enqueueMeasurementSample(sample);
        });
}

void TrainingTab::setSensorCalibrationReady(bool ready)
{
    m_sensorCalibrationReady = ready;
    if (!ready && m_stateMachine.running()) {
        addDebugMessage(tr("Przerwano trening: utrata ważnego profilu kalibracji."), "WARNING");
        stopTraining(false);
    }
}

void TrainingTab::setCurrentPatientContext(const QString& patientPesel,
                                             const QString& patientDataPath)
{
    if (m_stateMachine.running()) return;
    m_currentPatientPesel = patientPesel;
    m_currentPatientDataPath = patientDataPath;
    if (m_analyticsWidget) {
        const QString historyPath = patientDataPath.isEmpty()
            ? QString()
            : QDir(patientDataPath).filePath(QStringLiteral("training_history.json"));
        m_analyticsWidget->setHistoryFilePath(historyPath);
        QJsonObject recovered;
        if (m_analyticsWidget->recoverPendingSession(recovered)) {
            const auto answer = QMessageBox::question(this, tr("Odzyskiwanie treningu"),
                tr("Znaleziono niedokończoną sesję treningową. Czy wznowić ją od zapisanego miejsca?"),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
            if (answer == QMessageBox::Yes && restoreExecutionCheckpoint(recovered.value("execution_state").toObject())) {
                addDebugMessage("Odzyskano sesję treningową. Trening jest wstrzymany do chwili wybrania Wznów.", "INFO");
            } else {
                m_analyticsWidget->setSessionCompleted(false);
                m_analyticsWidget->saveSessionAutomatically();
                addDebugMessage("Odzyskana sesja została oznaczona jako przerwana.", "WARNING");
            }
        }
    }
}

void TrainingTab::setGameEngine(games::GameEngine* game)
{
    m_currentGame = game;
    if (!m_currentGame) return;

    if (!m_gameWindow) {
        m_gameWindow = new QDialog(this, Qt::Window);
        m_gameWindow->setWindowTitle(tr("Biofeedback — gra treningowa"));
        m_gameWindow->setModal(false);
        m_gameWindow->setAttribute(Qt::WA_DeleteOnClose, false);
        m_gameWindow->setMinimumSize(640, 400);
        auto* gameLayout = new QVBoxLayout(m_gameWindow);
        gameLayout->setContentsMargins(0, 0, 0, 0);
        gameLayout->setSpacing(0);
        auto* leaveFullscreen = new QShortcut(QKeySequence(Qt::Key_Escape), m_gameWindow);
        connect(leaveFullscreen, &QShortcut::activated, m_gameWindow, [this]() {
            if (!m_gameWindow) return;
            m_gameWindow->showNormal();
            m_gameWindow->resize(1280, 800);
            m_gameWindow->raise();
            m_gameWindow->activateWindow();
        });
    }

    m_currentGame->setParent(m_gameWindow);
    m_currentGame->setMinimumSize(600, 360);
    m_currentGame->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    if (m_gameWindow->layout())
        m_gameWindow->layout()->addWidget(m_currentGame);

    auto cues = std::make_shared<games::ArcadeCues>();
    cues->enable(QSettings("Biofeedback","Biofeedback").value("games/cues", false).toBool());
    connect(m_currentGame, &games::GameEngine::soundCue, m_currentGame,
            [cues](int frequency) { cues->play(frequency); });
    connect(m_currentGame, &games::GameEngine::gameEnded, this, &TrainingTab::onGameEnded);
    connect(m_currentGame, &games::GameEngine::gameStarted, this, &TrainingTab::onGameStarted);
    connect(m_currentGame, &games::GameEngine::scoreChanged, this, &TrainingTab::onScoreChanged);

    if (m_btnOpenGame) m_btnOpenGame->setEnabled(true);
    showGameWindow();
}

void TrainingTab::showGameWindow()
{
    if (!m_gameWindow || !m_currentGame) return;
    const QRect available = QGuiApplication::primaryScreen()
        ? QGuiApplication::primaryScreen()->availableGeometry() : QRect(0, 0, 1280, 800);
    m_gameWindow->setGeometry(available);
    m_gameWindow->showFullScreen();
    m_gameWindow->raise();
    m_gameWindow->activateWindow();
    m_currentGame->setFocus(Qt::OtherFocusReason);
}

void TrainingTab::configureGameForExercise()
{
    if (m_currentExerciseIndex < 0 || m_currentExerciseIndex >= m_exercisePlan.size())
        return;

    QString type = m_exercisePlan[m_currentExerciseIndex].gameType.trimmed().toLower();
    if (type == "sinusoidal" || type == "sin_game" || type == "sinus")
        type = "sin";
    if (type.isEmpty()) type = "none";
    if (type == m_activeGameType && (type == "none" || m_currentGame)) return;

    if (m_currentGame && m_currentGame->isRunning())
        m_currentGame->stop();
    m_currentGame = nullptr;
    if (m_gameWindow) {
        m_gameWindow->close();
        delete m_gameWindow;
        m_gameWindow = nullptr;
    }

    m_activeGameType = type;
    if (m_btnOpenGame) m_btnOpenGame->setEnabled(false);
    if (type == "none") return;

    games::GameEngine* selectedGame = games::createGame(type, nullptr);
    if (!selectedGame) {
        addDebugMessage(QString("Nieznany typ gry w planie treningowym: %1").arg(type), "WARNING");
        return;
    }
    applyGameOptions(type, selectedGame);
    setGameEngine(selectedGame);
}

void TrainingTab::applyGameOptions(const QString& type, games::GameEngine* selectedGame) const
{
    const auto levelKey = QStringLiteral("games/%1/trainingDifficulty").arg(games::canonicalGameId(type));
    const int initialLevel = qBound(1, QSettings("Biofeedback", "Biofeedback").value(levelKey, 1).toInt(), 5);
    if (auto* sinusGame = dynamic_cast<games::SinGame*>(selectedGame)) {
        sinusGame->setWaveformMode(m_sinusWaveformCombo ? m_sinusWaveformCombo->currentData().toInt() : 0);
        sinusGame->setDifficultyLevel(initialLevel);
        sinusGame->setAutomaticDifficulty(m_sinusAutoDifficultyCheck &&
                                          m_sinusAutoDifficultyCheck->isChecked());
    }
    if (auto* functionGame = dynamic_cast<games::FunctionTrackGame*>(selectedGame)) {
        functionGame->setDifficultyLevel(initialLevel);
        functionGame->setSinusWidth((m_mathSinusWidthSpin ? m_mathSinusWidthSpin->value() : 25) / 100.0);
        functionGame->setTangentWidth((m_mathTangentWidthSpin ? m_mathTangentWidthSpin->value() : 32) / 100.0);
        functionGame->setTrapezoidWidth((m_mathTrapezoidWidthSpin ? m_mathTrapezoidWidthSpin->value() : 38) / 100.0);
    }
    if (auto* reactionGame = dynamic_cast<games::ReactionForceGame*>(selectedGame)) {
        reactionGame->setDifficultyLevel(initialLevel);
    }
    if (auto* scene = dynamic_cast<games::TanGame*>(selectedGame)) scene->setDifficultyLevel(initialLevel);
    if (auto* scene = dynamic_cast<games::PongGame*>(selectedGame)) scene->setDifficultyLevel(initialLevel);
    if (auto* scene = dynamic_cast<games::ArkanoidGame*>(selectedGame)) scene->setDifficultyLevel(initialLevel);
    if (auto* scene = dynamic_cast<games::FlappyBirdGame*>(selectedGame)) scene->setDifficultyLevel(initialLevel);
    if (auto* scene = dynamic_cast<games::PrecisionCraneGame*>(selectedGame)) scene->setDifficultyLevel(initialLevel);
    if (auto* scene = dynamic_cast<games::RhythmForceGame*>(selectedGame)) scene->setDifficultyLevel(initialLevel);
}

QVector<ExerciseStats> TrainingTab::getTrainingStats() const
{
    return m_exerciseStats;
}

QJsonObject TrainingTab::buildSharedTrainingRecord(const QString& patientUuid) const
{
    if (patientUuid.isEmpty() || m_activeSessionId.isEmpty() || m_exercisePlan.isEmpty())
        return {};

    QJsonArray plan;
    for (const TrainingExercise& exercise : m_exercisePlan) {
        plan.append(QJsonObject{
            {QStringLiteral("name"), exercise.name},
            {QStringLiteral("series_count"), exercise.seriesCount},
            {QStringLiteral("repetitions_per_series"), exercise.repsPerSeries},
            {QStringLiteral("target_force_n"), exercise.targetForce},
            {QStringLiteral("rest_seconds"), exercise.restTime},
            {QStringLiteral("game_id"), exercise.gameType}
        });
    }

    QJsonArray exerciseResults;
    QJsonArray gameRecords;
    const int count = qMin(m_exerciseStats.size(), m_exercisePlan.size());
    for (int index = 0; index < count; ++index) {
        const ExerciseStats& stats = m_exerciseStats.at(index);
        const TrainingExercise& exercise = m_exercisePlan.at(index);
        QJsonArray repetitions;
        std::vector<biofeedback::training::RepetitionRecord> recorded;
        recorded.reserve(static_cast<std::size_t>(stats.repetitions.size()));
        for (const TrainingRepetitionRecord& repetition : stats.repetitions) {
            const auto& measured = repetition.measurement;
            recorded.push_back(measured);
            repetitions.append(QJsonObject{
                {QStringLiteral("series_index"), repetition.seriesIndex},
                {QStringLiteral("repetition_index"), repetition.repetitionIndex},
                {QStringLiteral("start_timestamp_ms"), static_cast<qint64>(measured.startTimestampMs)},
                {QStringLiteral("end_timestamp_ms"), static_cast<qint64>(measured.endTimestampMs)},
                {QStringLiteral("duration_ms"), static_cast<qint64>(measured.durationMs)},
                {QStringLiteral("time_to_peak_ms"), static_cast<qint64>(measured.timeToPeakMs)},
                {QStringLiteral("peak_force_n"), measured.peakForceN},
                {QStringLiteral("mean_force_n"), measured.meanForceN},
                {QStringLiteral("sample_count"), static_cast<double>(measured.sampleCount)},
                {QStringLiteral("record_valid"), biofeedback::training::isValidRepetitionRecord(measured)}
            });
        }
        // Derive exported measurements from raw records, not stale cached
        // exercise totals restored from older history files.
        const auto validated = biofeedback::training::summarizeSeries(recorded, exercise.targetForce);

        QJsonArray series;
        for (const auto& summary : validatedCompletedSeries(stats, exercise.targetForce)) {
            series.append(QJsonObject{
                {QStringLiteral("repetition_count"), static_cast<qint64>(summary.repetitionCount)},
                {QStringLiteral("excluded_repetition_count"), static_cast<double>(summary.excludedRepetitionCount)},
                {QStringLiteral("average_peak_force_n"), summary.averagePeakForceN},
                {QStringLiteral("maximum_peak_force_n"), summary.maximumPeakForceN},
                {QStringLiteral("average_duration_ms"), summary.averageDurationMs},
                {QStringLiteral("average_time_to_peak_ms"), summary.averageTimeToPeakMs},
                {QStringLiteral("peak_force_cv_percent"), summary.peakForceCoefficientOfVariationPercent},
                {QStringLiteral("target_achievement_percent"), summary.targetAchievementPercent},
                {QStringLiteral("target_metric"), QStringLiteral("peak_at_or_above_target")}
            });
        }

        exerciseResults.append(QJsonObject{
            {QStringLiteral("exercise_index"), index},
            {QStringLiteral("exercise_name"), stats.exerciseName},
            {QStringLiteral("completed_series"), stats.completedSeries},
            {QStringLiteral("completed_repetitions"), static_cast<double>(validated.repetitionCount)},
            {QStringLiteral("recorded_repetitions"), stats.repetitions.size()},
            {QStringLiteral("excluded_repetitions"), static_cast<double>(validated.excludedRepetitionCount)},
            {QStringLiteral("average_peak_force_n"), validated.averagePeakForceN},
            {QStringLiteral("maximum_peak_force_n"), validated.maximumPeakForceN},
            // Legacy key retained, with the unit corrected to milliseconds.
            // The canonical name states the measured quantity explicitly.
            {QStringLiteral("average_reaction_time_ms"), validated.averageTimeToPeakMs},
            {QStringLiteral("average_time_to_peak_ms"), validated.averageTimeToPeakMs},
            {QStringLiteral("consistency_score_percent"), validated.repetitionCount > 0
                ? qMax(0.0, 100.0 - validated.peakForceCoefficientOfVariationPercent) : 0.0},
            {QStringLiteral("completed"), stats.isCompleted},
            {QStringLiteral("game_id"), exercise.gameType},
            {QStringLiteral("game_score"), stats.gameScore},
            {QStringLiteral("repetitions"), repetitions},
            {QStringLiteral("series"), series}
        });

        if (!exercise.gameType.isEmpty() && exercise.gameType != QStringLiteral("none") &&
            stats.gameScore > 0) {
            gameRecords.append(QJsonObject{
                {QStringLiteral("exercise_index"), index},
                {QStringLiteral("game_id"), exercise.gameType},
                {QStringLiteral("score"), stats.gameScore},
                {QStringLiteral("exercise_name"), stats.exerciseName}
            });
        }
    }

    const qint64 elapsedMs = m_sessionElapsedOffsetMs +
        (m_sessionClock.isValid() ? m_sessionClock.elapsed() : 0);
    const bool completed = m_stateMachine.state() == biofeedback::training::SessionState::Completed;
    return QJsonObject{
        {QStringLiteral("session_id"), m_activeSessionId},
        {QStringLiteral("patient_id"), patientUuid},
        {QStringLiteral("started_at"), m_sessionStartedAtUtc},
        {QStringLiteral("finished_at"), QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)},
        {QStringLiteral("status"), completed ? QStringLiteral("completed") : QStringLiteral("interrupted")},
        {QStringLiteral("elapsed_ms"), elapsedMs},
        {QStringLiteral("active_training_seconds"), static_cast<double>(m_trainingClock.activeSeconds())},
        {QStringLiteral("plan"), plan},
        {QStringLiteral("exercise_results"), exerciseResults},
        {QStringLiteral("game_results"), gameRecords},
        {QStringLiteral("training_queue_dropped_samples"),
            QString::number(static_cast<qulonglong>(trainingQueueLossCount()))},
        {QStringLiteral("training_queue_loss_known"), m_sessionQueueLossKnown},
        {QStringLiteral("force_quantity"), QStringLiteral("force_magnitude_n")},
        {QStringLiteral("source_client"), QStringLiteral("desktop")}
    };
}

void TrainingTab::refreshAnalytics()
{
    if (m_analyticsWidget) {
        m_analyticsWidget->setStats(m_exerciseStats, m_sessionTime,
            static_cast<int>(m_trainingClock.activeSeconds()));
    }
}

bool TrainingTab::exportResultsToCSV(const QString& filename)
{
    if (m_stateMachine.running()) return false;
    // Do not replace an existing result with a CSV containing only its header.
    if (std::none_of(m_exerciseStats.cbegin(), m_exerciseStats.cend(),
                     [](const auto& stats) { return !stats.repetitions.isEmpty(); })) return false;

    QSaveFile file(filename);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) return false;

    QTextStream out(&file);
    out.setCodec("UTF-8");
    out << QStringLiteral("Ćwiczenie,Seria,Powtórzenie,Czas_trwania_ms,Czas_do_szczytu_ms,"
           "Siła_średnia_N,Siła_szczytowa_N,Próbki,Cel_osiągnięty,"
           "Średni_szczyt_serii_N,Maks_szczyt_serii_N,Cel_serii_pct,CV_serii_pct,Punkty_gry,"
           "Interpretacja_celu,Wykluczone_serii,Rekord_prawidłowy\n");

    for (int exerciseIndex = 0; exerciseIndex < m_exerciseStats.size(); ++exerciseIndex) {
        const auto& stats = m_exerciseStats[exerciseIndex];
        const double targetForce = exerciseIndex < m_exercisePlan.size()
            ? m_exercisePlan[exerciseIndex].targetForce : 0.0;
        const auto validatedSeries = validatedCompletedSeries(stats, targetForce);
        QString escapedName = stats.exerciseName;
        escapedName.replace("\"", "\"\"");
        for (const auto& item : stats.repetitions) {
            const auto& rep = item.measurement;
            const bool recordValid = biofeedback::training::isValidRepetitionRecord(rep);
            const bool targetDefined = std::isfinite(targetForce) && targetForce > 0.0;
            const char* targetResult = (!recordValid || !targetDefined) ? "n/d"
                : (rep.peakForceN >= targetForce ? "tak" : "nie");
            const bool hasSeriesSummary = item.seriesIndex > 0 && item.seriesIndex <= validatedSeries.size();
            const auto seriesSummary = hasSeriesSummary
                ? validatedSeries[item.seriesIndex - 1] : biofeedback::training::SeriesSummary{};
            out << "\"" << escapedName << "\"" << ","
                << item.seriesIndex << "," << item.repetitionIndex << ","
                << rep.durationMs << "," << rep.timeToPeakMs << ","
                << QString::number(rep.meanForceN, 'f', 4) << ","
                << QString::number(rep.peakForceN, 'f', 4) << ","
                << rep.sampleCount << "," << targetResult << ","
                << (hasSeriesSummary ? QString::number(seriesSummary.averagePeakForceN, 'f', 4) : QString()) << ","
                << (hasSeriesSummary ? QString::number(seriesSummary.maximumPeakForceN, 'f', 4) : QString()) << ","
                << (hasSeriesSummary ? QString::number(seriesSummary.targetAchievementPercent, 'f', 2) : QString()) << ","
                << (hasSeriesSummary ? QString::number(seriesSummary.peakForceCoefficientOfVariationPercent, 'f', 2) : QString()) << ","
                << stats.gameScore << ",peak_at_or_above_target,"
                << (hasSeriesSummary ? QString::number(static_cast<qulonglong>(seriesSummary.excludedRepetitionCount)) : QString()) << ","
                << (recordValid ? "tak" : "nie") << "\n";
        }
    }

    out.flush();
    return out.status() == QTextStream::Ok && file.commit();
}

bool TrainingTab::importTrainingPlan(const QString& filename)
{
    if (m_stateMachine.running()) return false;
    QFile file(filename);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return false;

    // Validate the entire candidate plan before replacing the live plan.
    QVector<TrainingExercise> staged;
    QTextStream in(&file);
    in.setCodec("UTF-8");
    const QString header = in.readLine();
    if (header.isEmpty()) return false;
    QStringList headerFields;
    if (splitPlanRow(header, headerFields) && headerFields.size() >= 3) {
        const QString second = headerFields.at(1).trimmed();
        const QString third = headerFields.at(2).trimmed();
        // Keep legacy positional headers, but do not silently invert a named pair.
        if ((second == QStringLiteral("Powtórzenia") && third == QStringLiteral("Serie")) ||
            (second == QStringLiteral("reps") && third == QStringLiteral("series")))
            return false;
    }
    while (!in.atEnd()) {
        const QString line = in.readLine();
        if (line.trimmed().isEmpty()) continue;
        QStringList parts;
        if (!splitPlanRow(line, parts) || parts.size() < 5 || parts.size() > 6 ||
            staged.size() >= MaximumPlanExercises) return false;
        TrainingExercise ex;
        ex.name = parts[0];
        bool seriesOk = false, repsOk = false, forceOk = false, restOk = false;
        ex.seriesCount = parts[1].toInt(&seriesOk);
        ex.repsPerSeries = parts[2].toInt(&repsOk);
        ex.targetForce = parts[3].toDouble(&forceOk);
        ex.restTime = parts[4].toDouble(&restOk);
        if (!seriesOk || !repsOk || !forceOk || !restOk ||
            !validTrainingExercise(ex)) return false;
        if (parts.size() > 5) {
            ex.gameType = parts[5];
            if (ex.gameType == QStringLiteral("scored_earth"))
                ex.gameType = QStringLiteral("scorched_earth");
        }
        staged.append(ex);
    }
    if (in.status() != QTextStream::Ok || file.error() != QFileDevice::NoError || staged.isEmpty()) return false;
    file.close();

    clearPlan();
    for (const auto& ex : staged) addExercise(ex);
    return true;
}

bool TrainingTab::exportTrainingPlan(const QString& filename)
{
    if (m_stateMachine.running() || m_exercisePlan.isEmpty()) return false;
    for (const auto& ex : m_exercisePlan) {
        if (!singleLinePlanField(ex.name) || !singleLinePlanField(ex.gameType)) return false;
    }
    QSaveFile file(filename);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        return false;
    }
    
    QTextStream out(&file);
    out.setCodec("UTF-8");
    
    // Nagłówek
    out << "Nazwa,Serie,Powtórzenia,Siła_celu,Odpoczynek,Typ_gry\n";
    
    for (const auto& ex : m_exercisePlan) {
        out << encodePlanField(ex.name) << ","
            << ex.seriesCount << ","
            << ex.repsPerSeries << ","
            << ex.targetForce << ","
            << ex.restTime << ","
            << encodePlanField(ex.gameType) << "\n";
    }
    
    out.flush();
    return out.status() == QTextStream::Ok && file.commit();
}

void TrainingTab::onSaveResults()
{
    if (m_stateMachine.running()) {
        QMessageBox::information(this, tr("Trening w toku"),
                                 tr("Zakończ trening przed wykonaniem tej operacji."));
        return;
    }
    const QString patient = m_currentPatientPesel;
    const QString filename = QFileDialog::getSaveFileName(this, tr("Eksport wyników treningu"),
        QString(), tr("Pliki CSV (*.csv)"));
    if (m_stateMachine.running() || patient != m_currentPatientPesel) return;
    if (!filename.isEmpty()) {
        if (exportResultsToCSV(filename)) {
            QMessageBox::information(this, tr("Eksport wyników"), tr("Zapisano plik CSV z wynikami treningu."));
        } else {
            QMessageBox::critical(this, tr("Eksport wyników"), tr("Nie udało się zatwierdzić pliku CSV."));
        }
    }
}

void TrainingTab::onLoadPlan()
{
    if (m_stateMachine.running()) {
        QMessageBox::information(this, tr("Trening w toku"),
                                 tr("Zakończ trening przed wykonaniem tej operacji."));
        return;
    }
    const QString patient = m_currentPatientPesel;
    const QString filename = QFileDialog::getOpenFileName(this, tr("Wczytaj plan treningowy"),
        QString(), tr("Pliki CSV (*.csv)"));
    if (m_stateMachine.running() || patient != m_currentPatientPesel) return;
    if (!filename.isEmpty()) {
        if (importTrainingPlan(filename)) {
            QMessageBox::information(this, tr("Import planu"), tr("Wczytano plan treningowy."));
        } else {
            QMessageBox::critical(this, tr("Import planu"), tr("Nie udało się wczytać planu CSV. Dotychczasowy plan pozostał bez zmian. Sprawdź, czy plik jest czytelny i ma poprawny format."));
        }
    }
}

void TrainingTab::onExportPlan()
{
    if (m_stateMachine.running()) {
        QMessageBox::information(this, tr("Trening w toku"),
                                 tr("Zakończ trening przed wykonaniem tej operacji."));
        return;
    }
    if (m_exercisePlan.isEmpty()) {
        QMessageBox::information(this, tr("Eksport planu"), tr("Dodaj co najmniej jedno ćwiczenie przed eksportem planu."));
        return;
    }
    const QString patient = m_currentPatientPesel;
    const QString filename = QFileDialog::getSaveFileName(this, tr("Eksport planu treningowego"),
        QString(), tr("Pliki CSV (*.csv)"));
    if (m_stateMachine.running() || patient != m_currentPatientPesel) return;
    if (!filename.isEmpty()) {
        if (exportTrainingPlan(filename)) {
            QMessageBox::information(this, tr("Eksport planu"), tr("Zapisano plik CSV z planem treningowym."));
        } else {
            QMessageBox::critical(this, tr("Eksport planu"),
                tr("Nie zapisano planu treningowego do CSV. Sprawdź, czy możesz zapisać plik w wybranym folderze oraz czy pola planu nie zawierają znaków nowego wiersza."));
        }
    }
}

void TrainingTab::onStartStopClicked()
{
    if (m_stateMachine.running()) {
        stopTraining();
    } else {
        startTraining();
    }
}

void TrainingTab::onPauseResumeClicked()
{
    if (m_stateMachine.paused()) {
        resumeTraining();
    } else {
        pauseTraining();
    }
}

void TrainingTab::onExerciseSelected(int index)
{
    const bool valid = index >= 0 && index < m_exercisePlan.size();
    // Programmatic selector changes during checkpoint restoration may
    // update the editor, but must never override the execution position.
    if (!m_stateMachine.running()) {
        m_currentExerciseIndex = valid ? index : 0;
    }
    if (valid) {
        const auto& ex = m_exercisePlan.at(index);
        m_targetForceSpin->setValue(ex.targetForce);
        m_seriesSpin->setValue(ex.seriesCount);
        m_repsSpin->setValue(ex.repsPerSeries);
        m_restTimeSpin->setValue(ex.restTime);
        
        int gameIdx = m_gameTypeCombo->findData(games::canonicalGameId(ex.gameType));
        if (gameIdx >= 0) {
            m_gameTypeCombo->setCurrentIndex(gameIdx);
        }
    }
    if (!m_stateMachine.running()) updateDisplay();
}

void TrainingTab::onTimerTick()
{
    if (!m_stateMachine.running()) return;
    expireLiveForceIfStale();
    updateSessionClocks();
    if (m_stateMachine.resting() && !m_stateMachine.paused()) updateRestDisplay();

    const int activeSeconds = static_cast<int>(m_trainingClock.activeSeconds());
    const int activeMinutes = activeSeconds / 60;
    const int activeRemainder = activeSeconds % 60;
    const int minutes = m_sessionTime / 60;
    const int seconds = m_sessionTime % 60;
    m_lblTimer->setText(QString("Sesja: %1:%2 | Aktywnie: %3:%4")
                        .arg(minutes, 2, 10, QChar('0'))
                        .arg(seconds, 2, 10, QChar('0'))
                        .arg(activeMinutes, 2, 10, QChar('0'))
                        .arg(activeRemainder, 2, 10, QChar('0')));
    updateProgressWidgets();
    // At most one durable write per tick. Active sessions retain the 1 Hz
    // checkpoint; paused sessions retain the existing five-second cadence.
    const bool checkpointDue = m_stateMachine.running() &&
        (!m_stateMachine.paused() ||
         (m_sessionTime > 0 && m_sessionTime % 5 == 0 &&
          m_sessionTime != m_lastCheckpointSeconds));
    if (checkpointDue) {
        if (saveExecutionCheckpoint())
            m_lastCheckpointSeconds = m_sessionTime;
        else
            addDebugMessage("Nie udało się zapisać bieżącego punktu kontrolnego.", "ERROR");
    }
}

void TrainingTab::updateSessionClocks()
{
    if (!m_stateMachine.running() || !m_sessionClock.isValid()) return;
    const qint64 elapsedMs = m_sessionClock.elapsed();
    m_trainingClock.update(m_sessionElapsedOffsetMs + elapsedMs, !m_stateMachine.paused() && !m_stateMachine.resting());
    m_sessionTime = static_cast<int>(m_trainingClock.sessionSeconds());
}

void TrainingTab::enqueueMeasurementSample(
    const biofeedback::measurement::MeasurementSample& sample)
{
    bool scheduleDrain = false;
    {
        std::lock_guard<std::mutex> lock(m_measurementQueueMutex);
        constexpr std::size_t MaximumQueuedSamples = 64;
        if (m_measurementQueue.size() >= MaximumQueuedSamples) {
            // The incoming sample is retained below; count only discarded entries.
            m_droppedMeasurementSamples += m_measurementQueue.size();
            m_measurementQueue.clear();
        }
        m_measurementQueue.push_back(sample);
        if (!m_measurementDrainScheduled) {
            m_measurementDrainScheduled = true;
            scheduleDrain = true;
        }
    }
    if (scheduleDrain) {
        const bool queued = QMetaObject::invokeMethod(this, [this]() {
            drainMeasurementSamples();
        }, Qt::QueuedConnection);
        if (!queued) {
            std::lock_guard<std::mutex> lock(m_measurementQueueMutex);
            m_droppedMeasurementSamples += m_measurementQueue.size();
            m_measurementQueue.clear();
            m_measurementDrainScheduled = false;
        }
    }
}

void TrainingTab::drainMeasurementSamples()
{
    constexpr std::size_t MaximumBatch = 16;
    std::vector<biofeedback::measurement::MeasurementSample> batch;
    std::size_t dropped = 0;
    bool scheduleAgain = false;
    {
        std::lock_guard<std::mutex> lock(m_measurementQueueMutex);
        dropped = std::exchange(m_droppedMeasurementSamples, 0);
        const std::size_t count = std::min(MaximumBatch, m_measurementQueue.size());
        batch.reserve(count);
        for (std::size_t i = 0; i < count; ++i) {
            batch.push_back(std::move(m_measurementQueue.front()));
            m_measurementQueue.pop_front();
        }
        if (m_measurementQueue.empty()) {
            m_measurementDrainScheduled = false;
        } else {
            scheduleAgain = true;
        }
    }
    if (dropped != 0) {
        if (m_stateMachine.running()) recordTrainingQueueLoss(dropped);
        m_repetitionDetector.reset();
        addDebugMessage(QString("Przepełnienie kolejki treningowej: pominięto %1 próbek; detektor powtórzeń zresetowany.")
                            .arg(static_cast<qulonglong>(dropped)), "WARNING");
    }
    for (const auto& sample : batch)
        onMeasurementSample(sample);
    if (scheduleAgain) {
        const bool queued = QMetaObject::invokeMethod(this, [this]() {
            drainMeasurementSamples();
        }, Qt::QueuedConnection);
        if (!queued) {
            std::lock_guard<std::mutex> lock(m_measurementQueueMutex);
            m_droppedMeasurementSamples += m_measurementQueue.size();
            m_measurementQueue.clear();
            m_measurementDrainScheduled = false;
        }
    }
}

void TrainingTab::scheduleLiveUiRefresh()
{
    if (m_liveUiTimer && !m_liveUiTimer->isActive())
        m_liveUiTimer->start();
}

void TrainingTab::invalidateLiveForce()
{
    if (m_forceExpiryTimer) m_forceExpiryTimer->stop();
    if (m_liveUiTimer) m_liveUiTimer->stop();
    m_forceWaitStartedNs = 0;
    if (m_lastForceSampleNs == 0 && m_pendingUiSamples == 0) return;
    m_lastForceSampleNs = 0;
    m_pendingUiSamples = 0;
    m_currentForce = 0.0; // internal placeholder only; never presented as a measurement
    m_currentSignedForceN = 0.0;
    m_lblCurrentForce->setToolTip(tr("Moduł siły [N] — brak aktualnego pomiaru."));
    m_progressWidget->clearForceHistory();
    m_lblCurrentForce->setText(QStringLiteral("—"));
    m_forceBar->setValue(0);
    m_forceBar->setFormat(QStringLiteral("—"));
}

void TrainingTab::armInitialForceDeadline()
{
    invalidateLiveForce();
    if (!m_stateMachine.running() || m_stateMachine.paused() || m_stateMachine.resting())
        return;
    m_forceWaitStartedNs = monotonicNowNs();
    expireLiveForceIfStale();
}

void TrainingTab::pauseGameOnSignalLoss()
{
    // The active training session, with or without a game, requires a valid
    // signal. Never turn missing data into a zero-force command.
    if (!m_stateMachine.running() || m_stateMachine.paused() ||
        m_stateMachine.resting()) return;
    m_repetitionDetector.reset();
    addDebugMessage(tr("Trening wstrzymany: utrata aktualnego, prawidłowego sygnału siły."), "WARNING");
    pauseTraining();
}

void TrainingTab::expireLiveForceIfStale()
{
    const auto referenceNs = m_lastForceSampleNs != 0
        ? m_lastForceSampleNs : m_forceWaitStartedNs;
    if (referenceNs == 0) return;
    const auto nowNs = monotonicNowNs();
    if (!m_stateMachine.running() || m_stateMachine.paused() || m_stateMachine.resting() ||
        !m_sensorCalibrationReady || !freshLiveForce(referenceNs, nowNs)) {
        invalidateLiveForce();
        pauseGameOnSignalLoss();
        return;
    }
    const auto remaining = MaximumLiveForceAgeNs - (nowNs - referenceNs);
    m_forceExpiryTimer->start(static_cast<int>((remaining + 999999ULL) / 1000000ULL));
}

void TrainingTab::refreshLiveUi()
{
    expireLiveForceIfStale();
    if (m_pendingUiSamples == 0 || !m_stateMachine.running())
        return;

    m_pendingUiSamples = 0;
    const double force = m_currentForce;
    const double targetForce = (m_currentExerciseIndex >= 0 &&
                                m_currentExerciseIndex < m_exercisePlan.size())
        ? m_exercisePlan[m_currentExerciseIndex].targetForce : 0.0;

    // A GUI frame consumes the newest state only. The repetition detector
    // still receives every acquired sample in onMeasurementSample().
    m_progressWidget->setCurrentForce(force, m_lastForceSampleNs);
    m_lblCurrentForce->setToolTip(tr("Moduł siły [N]. Siła ze znakiem: %1 N. "
        "Kierunek zależy od kalibracji i polaryzacji czujnika.").arg(m_currentSignedForceN, 0, 'f', 2));
    m_lblCurrentForce->setText(QString("%1 N").arg(force, 0, 'f', 2));
    const int barValue = targetForce > 0.0
        ? static_cast<int>(qBound(0.0, (force / targetForce) * 100.0, 100.0)) : 0;
    // The fill is capped at 100%, but the label must not hide an overshoot.
    m_forceBar->setFormat(targetForce <= 0.0 ? tr("Brak celu")
        : (force > targetForce ? tr("Powyżej celu") : QStringLiteral("%v%")));
    m_forceBar->setValue(barValue);


}

void TrainingTab::onMeasurementSample(
    const biofeedback::measurement::MeasurementSample& sample)
{
    if (!m_stateMachine.running()) return;

    // Measure the actual ingest-to-training-GUI queue age with a monotonic clock.
    if (sample.ingestMonotonicNs != 0) {
        const auto nowNs = static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count());
        if (nowNs >= sample.ingestMonotonicNs) {
            m_uiDispatchLatencyWindowMs.append(
                static_cast<double>(nowNs - sample.ingestMonotonicNs) / 1.0e6);
            constexpr int MaximumLatencyWindow = 256;
            if (m_uiDispatchLatencyWindowMs.size() > MaximumLatencyWindow)
                m_uiDispatchLatencyWindowMs.remove(
                    0, m_uiDispatchLatencyWindowMs.size() - MaximumLatencyWindow);

            const qint64 elapsedMs = m_sessionClock.elapsed();
            if (elapsedMs - m_lastDispatchLatencyReportMs >= 5000 &&
                !m_uiDispatchLatencyWindowMs.isEmpty()) {
                QVector<double> sorted = m_uiDispatchLatencyWindowMs;
                std::sort(sorted.begin(), sorted.end());
                const int count = sorted.size();
                const auto percentile = [&sorted, count](double fraction) {
                    const int index = std::min(
                        count - 1,
                        std::max(0, static_cast<int>(std::ceil(fraction * count)) - 1));
                    return sorted.at(index);
                };
                addDebugMessage(
                    QString("Opóźnienie ingest→GUI treningu [ms]: p50=%1, p95=%2, p99=%3")
                        .arg(percentile(0.50), 0, 'f', 2)
                        .arg(percentile(0.95), 0, 'f', 2)
                        .arg(percentile(0.99), 0, 'f', 2),
                    "LATENCY");
                m_lastDispatchLatencyReportMs = elapsedMs;
            }
        }
    }

    // A queued sample from a previous admission interval cannot start or
    // refresh the current interval. Ingest timestamps are host-monotonic.
    const auto lowerBound = m_lastForceSampleNs != 0
        ? m_lastForceSampleNs : m_forceWaitStartedNs;
    if (lowerBound != 0 && sample.ingestMonotonicNs != 0 &&
        sample.ingestMonotonicNs < lowerBound) return;

    // Training consumes only the calibrated SI force stream published by
    // MeasurementTab. Raw ADC counts are never treated as force values.
    if (m_stateMachine.paused() || m_stateMachine.resting() || !m_sensorCalibrationReady ||
        !sample.isValid() || sample.unit != "N" || !freshLiveForce(sample.ingestMonotonicNs, monotonicNowNs()) ||
        m_currentExerciseIndex < 0 || m_currentExerciseIndex >= m_exercisePlan.size()) {
        invalidateLiveForce();
        biofeedback::training::RepetitionRecord discarded;
        m_repetitionDetector.process(sample.deviceTimestampMs, 0.0, false, discarded);
        pauseGameOnSignalLoss();
        return;
    }

    const double force = std::abs(sample.value); // Tensile magnitude in newtons; calibration may encode bridge polarity.
    if (!std::isfinite(force)) {
        invalidateLiveForce();
        biofeedback::training::RepetitionRecord discarded;
        m_repetitionDetector.process(sample.deviceTimestampMs, 0.0, false, discarded);
        pauseGameOnSignalLoss();
        return;
    }
    // The game receives every fresh sample. Only labels and plots are coalesced.
    m_currentForce = force;
    m_currentSignedForceN = sample.value;
    m_lastForceSampleNs = sample.ingestMonotonicNs;
    m_forceWaitStartedNs = 0;
    if (m_pendingUiSamples < std::numeric_limits<quint64>::max())
        ++m_pendingUiSamples;
    expireLiveForceIfStale();
    if (m_stateMachine.paused() || m_lastForceSampleNs == 0) return;
    scheduleLiveUiRefresh();
    if (m_currentGame && m_currentGame->isRunning() && !m_currentGame->isPaused() &&
        m_currentExerciseIndex >= 0 && m_currentExerciseIndex < m_exercisePlan.size()) {
        const double gameInput = games::forcePercent(force, m_exercisePlan.at(m_currentExerciseIndex).targetForce);
        if (std::isfinite(gameInput)) m_currentGame->handleTimedInput(gameInput, sample.ingestMonotonicNs);
    }

    biofeedback::training::RepetitionRecord repetition;
    if (m_repetitionDetector.process(sample.deviceTimestampMs, force, true, repetition))
        onRepetitionDetected(repetition);

    emit newForceSample(force);
}

void TrainingTab::onGameEnded(int score)
{
    if (m_currentExerciseIndex >= 0 && m_currentExerciseIndex < m_exerciseStats.size()) {
        m_exerciseStats[m_currentExerciseIndex].gameScore += score;
        refreshAnalytics();
    }
}

void TrainingTab::onGameStarted()
{
    // Gra rozpoczęta
}

void TrainingTab::onScoreChanged(int /*score*/)
{
    // Wynik zmieniony
}

void TrainingTab::updateDisplay()
{
    updateProgressWidgets();
    
    if (m_currentExerciseIndex >= 0 && m_currentExerciseIndex < m_exercisePlan.size()) {
        const auto& ex = m_exercisePlan.at(m_currentExerciseIndex);
        m_lblTargetForce->setText(QString("%1 N").arg(ex.targetForce, 0, 'f', 1));
    } else {
        m_lblTargetForce->setText(QStringLiteral("—"));
    }
}

void TrainingTab::updateProgressWidgets()
{
    m_progressWidget->setCurrentExercise(m_currentExerciseIndex, m_exercisePlan.size());
    m_progressWidget->setSessionTime(m_sessionTime);
    if (m_currentExerciseIndex < 0 || m_currentExerciseIndex >= m_exercisePlan.size()) {
        m_progressWidget->setCurrentSeries(0, 0);
        m_progressWidget->setCurrentRep(0, 0);
        m_lblCurrentExercise->setText(QString("Ćwiczenie: %1/%2")
                                      .arg(m_exercisePlan.size()).arg(m_exercisePlan.size()));
        m_lblCurrentSeries->setText("Seria: -");
        m_lblCurrentRep->setText("Powtórzenie: -");
        return;
    }
    const auto& exercise = m_exercisePlan[m_currentExerciseIndex];
    m_progressWidget->setCurrentSeries(m_currentSeriesIndex, exercise.seriesCount);
    m_progressWidget->setCurrentRep(m_currentRepIndex, exercise.repsPerSeries);
    m_lblCurrentExercise->setText(QString("Ćwiczenie: %1/%2")
                                  .arg(m_currentExerciseIndex + 1).arg(m_exercisePlan.size()));
    m_lblCurrentSeries->setText(QString("Seria: %1/%2")
                                .arg(qMin(m_currentSeriesIndex + 1, exercise.seriesCount))
                                .arg(exercise.seriesCount));
    m_lblCurrentRep->setText(QString("Powtórzenie: %1/%2")
                             .arg(qMin(m_currentRepIndex + 1, exercise.repsPerSeries))
                             .arg(exercise.repsPerSeries));
}

void TrainingTab::loadNextExercise()
{
    if (m_currentExerciseIndex >= m_exercisePlan.size()) {
        const QVector<ExerciseStats> completed = m_exerciseStats;
        stopTraining(true);
        emit trainingFinished(completed);
        return;
    }

    m_currentSeriesIndex = 0;
    m_currentRepIndex = 0;
    m_currentSeriesRepetitions.clear();
    const auto& exercise = m_exercisePlan[m_currentExerciseIndex];
    m_repetitionDetector.setTargetForce(exercise.targetForce);
    m_progressWidget->setTargetForce(exercise.targetForce);
    m_lblTargetForce->setText(QString("%1 N").arg(exercise.targetForce, 0, 'f', 1));
    const int gameIndex = m_gameTypeCombo->findData(games::canonicalGameId(exercise.gameType));
    if (gameIndex >= 0) m_gameTypeCombo->setCurrentIndex(gameIndex);
    configureGameForExercise();
    loadNextSeries();
    saveExecutionCheckpoint();
}

void TrainingTab::loadNextSeries()
{
    if (m_currentExerciseIndex < 0 || m_currentExerciseIndex >= m_exercisePlan.size()) {
        loadNextExercise();
        return;
    }
    const auto& exercise = m_exercisePlan[m_currentExerciseIndex];
    if (m_currentSeriesIndex >= exercise.seriesCount) {
        calculateExerciseStats();
        ExerciseStats& stats = m_exerciseStats[m_currentExerciseIndex];
        stats.isCompleted = true;
        emit exerciseCompleted(m_currentExerciseIndex, stats);
        ++m_currentExerciseIndex;
        if (m_currentExerciseIndex >= m_exercisePlan.size()) {
            const QVector<ExerciseStats> completed = m_exerciseStats;
            stopTraining(true);
            emit trainingFinished(completed);
        } else {
            // The last repetition normally stages this rest in finishCurrentSeries.
            if (!m_stateMachine.resting()) {
                m_restTimeRemaining = 120;
                m_restDurationMs = 120000;
                if (!m_stateMachine.beginRest(biofeedback::training::RestTarget::NextExercise))
                    return;
                m_restClock.start();
            }
            if (m_stateMachine.restTarget() != biofeedback::training::RestTarget::NextExercise)
                return;
            m_lblRestTimer->setText(QString("Odpoczynek przed kolejnym ćwiczeniem: %1 s")
                                    .arg(m_restTimeRemaining));
            m_restTimer->start();
            saveExecutionCheckpoint();
        }
        return;
    }

    m_currentRepIndex = 0;
    m_peakForceInRep = 0.0;
    m_currentSeriesRepetitions.clear();
    m_repetitionDetector.setTargetForce(exercise.targetForce);
    if (m_currentGame) {
        m_currentGame->reset();
        m_currentGame->start();
        showGameWindow();
    }
    armInitialForceDeadline();
    updateProgressWidgets();
    saveExecutionCheckpoint();
}

void TrainingTab::loadNextRep()
{
    m_peakForceInRep = 0.0;
    updateProgressWidgets();
    saveExecutionCheckpoint();
}

void TrainingTab::onRepetitionDetected(
    const biofeedback::training::RepetitionRecord& repetition)
{
    if (m_currentExerciseIndex < 0 || m_currentExerciseIndex >= m_exerciseStats.size())
        return;

    const bool recordValid = biofeedback::training::isValidRepetitionRecord(repetition);
    m_peakForceInRep = recordValid ? repetition.peakForceN : 0.0;
    m_currentSeriesRepetitions.push_back(repetition);

    ExerciseStats& stats = m_exerciseStats[m_currentExerciseIndex];
    TrainingRepetitionRecord record;
    record.seriesIndex = m_currentSeriesIndex + 1;
    record.repetitionIndex = m_currentRepIndex + 1;
    record.measurement = repetition;
    stats.repetitions.append(record);
    // Use the same validated subset during a live session and after exercise
    // completion. The execution cursor below still tracks attempted repetitions.
    calculateExerciseStats();
    refreshAnalytics();

    const auto seriesSummary = biofeedback::training::summarizeSeries(
        m_currentSeriesRepetitions, m_exercisePlan[m_currentExerciseIndex].targetForce);
    const QString lastResult = recordValid
        ? tr("Ostatnie: szczyt %1 N, średnia %2 N, czas %3 ms, czas do szczytu %4 ms")
            .arg(repetition.peakForceN, 0, 'f', 2)
            .arg(repetition.meanForceN, 0, 'f', 2)
            .arg(repetition.durationMs).arg(repetition.timeToPeakMs)
        : tr("Ostatni rekord niespójny — wykluczony z analizy.");
    m_statsSummaryLabel->setText(
        tr("Prawidłowe powtórzenia: %1/%2 | Serie ukończone: %3/%4\n"
           "%5\nSeria: średni szczyt %6 N, maksymalny %7 N")
            .arg(stats.completedReps).arg(stats.repetitions.size()).arg(stats.completedSeries)
            .arg(m_exercisePlan[m_currentExerciseIndex].seriesCount)
            .arg(lastResult)
            .arg(seriesSummary.averagePeakForceN, 0, 'f', 2)
            .arg(seriesSummary.maximumPeakForceN, 0, 'f', 2));
    emit repetitionCompleted(m_currentExerciseIndex, m_currentSeriesIndex, m_currentRepIndex);
    ++m_currentRepIndex;
    if (m_currentRepIndex >= m_exercisePlan[m_currentExerciseIndex].repsPerSeries) {
        finishCurrentSeries();
    } else {
        loadNextRep();
    }
    if (!saveExecutionCheckpoint())
        addDebugMessage("Nie udało się zapisać punktu kontrolnego powtórzenia.", "ERROR");
}

void TrainingTab::finishCurrentSeries()
{
    if (m_currentExerciseIndex < 0 || m_currentExerciseIndex >= m_exercisePlan.size())
        return;

    const int completedSeriesIndex = m_currentSeriesIndex;
    const int completedExerciseIndex = m_currentExerciseIndex;
    const auto& exercise = m_exercisePlan[m_currentExerciseIndex];
    const auto summary = biofeedback::training::summarizeSeries(
        m_currentSeriesRepetitions, exercise.targetForce);
    ExerciseStats& stats = m_exerciseStats[m_currentExerciseIndex];
    stats.series.append(summary);
    calculateExerciseStats();
    refreshAnalytics();
    m_statsSummaryLabel->setText(
        QString("Powtórzenia: %1 | Serie ukończone: %2/%3\n"
                "Ostatnia seria: średni szczyt %4 N, maksymalny %5 N\n"
                "Czas powtórzenia: %6 ms | czas do szczytu: %7 ms\n"
                "Szczyt ≥ próg: %8% | zmienność szczytu (CV): %9% | wykluczone: %10")
            .arg(stats.completedReps).arg(stats.completedSeries)
            .arg(exercise.seriesCount)
            .arg(summary.averagePeakForceN, 0, 'f', 2)
            .arg(summary.maximumPeakForceN, 0, 'f', 2)
            .arg(summary.averageDurationMs, 0, 'f', 0)
            .arg(summary.averageTimeToPeakMs, 0, 'f', 0)
            .arg(summary.targetAchievementPercent, 0, 'f', 0)
            .arg(summary.peakForceCoefficientOfVariationPercent, 0, 'f', 1)
            .arg(static_cast<qulonglong>(summary.excludedRepetitionCount)));
    emit seriesCompleted(m_currentExerciseIndex, completedSeriesIndex);

    if (m_currentGame && m_currentGame->isRunning()) m_currentGame->stop();
    // Compute the next cursor but do not publish it until all statistics
    // and the rest target have been staged.
    const bool exerciseWillFinish = (m_currentSeriesIndex + 1 >= exercise.seriesCount);
    const int nextSeriesIndex = exerciseWillFinish ? 0 : m_currentSeriesIndex + 1;
    m_currentSeriesIndex = nextSeriesIndex;
    m_currentRepIndex = 0;
    m_repetitionDetector.reset();

    if (exerciseWillFinish) {
        calculateExerciseStats();
        stats.isCompleted = true;
        emit exerciseCompleted(m_currentExerciseIndex, stats);
        ++m_currentExerciseIndex;
        if (m_currentExerciseIndex >= m_exercisePlan.size()) {
            const QVector<ExerciseStats> completed = m_exerciseStats;
            stopTraining(true);
            emit trainingFinished(completed);
            return;
        }
        m_currentSeriesIndex = 0;
        m_currentRepIndex = 0;
        m_restTimeRemaining = 120;
        m_restDurationMs = 120000;
    } else {
        m_restTimeRemaining = qMax(0, static_cast<int>(exercise.restTime));
        m_restDurationMs = static_cast<qint64>(m_restTimeRemaining) * 1000;
    }

    updateProgressWidgets();
    if (m_restTimeRemaining > 0) {
        updateSessionClocks();
        const auto target = m_currentExerciseIndex != completedExerciseIndex
            ? biofeedback::training::RestTarget::NextExercise
            : biofeedback::training::RestTarget::NextSeries;
        if (!m_stateMachine.beginRest(target)) {
            addDebugMessage("Nie można rozpocząć odpoczynku z bieżącego stanu.", "ERROR");
            return;
        }
        m_restClock.start();
        m_lblRestTimer->setText(QString("Odpoczynek: %1 s").arg(m_restTimeRemaining));
        m_restTimer->start();
    } else {
        // No rest: advance directly without introducing a Resting transition.
        if (m_currentExerciseIndex != completedExerciseIndex)
            loadNextExercise();
        else
            loadNextSeries();
    }
    if (!saveExecutionCheckpoint())
        addDebugMessage("Nie udało się zapisać przejścia na następną serię.", "ERROR");
}

void TrainingTab::advanceAfterRest()
{
    if (!m_stateMachine.running() || m_stateMachine.paused()) return;
    updateRestDisplay();
    if (m_restTimeRemaining > 0) return;
    updateSessionClocks();
    m_restTimer->stop();
    const auto target = m_stateMachine.restTarget();
    m_restDurationMs = 0;
    m_restTimeRemaining = 0;
    m_restClock.invalidate();
    if (m_stateMachine.resting() && !m_stateMachine.paused()) {
        if (!m_stateMachine.endRest()) return;
    }
    m_lblRestTimer->clear();
    if (target == biofeedback::training::RestTarget::NextExercise) {
        loadNextExercise();
    } else {
        loadNextSeries();
    }
    saveExecutionCheckpoint();
}

void TrainingTab::calculateExerciseStats()
{
    if (m_currentExerciseIndex < 0 || m_currentExerciseIndex >= m_exerciseStats.size())
        return;
    ExerciseStats& stats = m_exerciseStats[m_currentExerciseIndex];
    std::vector<biofeedback::training::RepetitionRecord> all;
    all.reserve(static_cast<std::size_t>(stats.repetitions.size()));
    for (const auto& item : stats.repetitions) all.push_back(item.measurement);
    const double target = m_currentExerciseIndex < m_exercisePlan.size()
        ? m_exercisePlan[m_currentExerciseIndex].targetForce : 0.0;
    const auto summary = biofeedback::training::summarizeSeries(all, target);
    stats.completedReps = static_cast<int>(summary.repetitionCount);
    stats.maxPeakForce = summary.maximumPeakForceN;
    stats.avgPeakForce = summary.averagePeakForceN;
    stats.avgReactionTime = summary.averageTimeToPeakMs / 1000.0;
    stats.consistencyScore = summary.repetitionCount > 0
        ? qMax(0.0, 100.0 - summary.peakForceCoefficientOfVariationPercent) : 0.0;
    stats.completedSeries = stats.series.size();
    if (m_currentExerciseIndex < m_exercisePlan.size())
        stats.isCompleted = stats.completedSeries >= m_exercisePlan[m_currentExerciseIndex].seriesCount;
}

void TrainingTab::startRestTimer()
{
    if (m_currentExerciseIndex < 0 || m_currentExerciseIndex >= m_exercisePlan.size())
        return;
    updateSessionClocks();
    m_restTimeRemaining = qMax(0, static_cast<int>(m_exercisePlan[m_currentExerciseIndex].restTime));
    m_restDurationMs = static_cast<qint64>(m_restTimeRemaining) * 1000;
    if (m_restTimeRemaining <= 0) {
        advanceAfterRest();
        return;
    }
    m_stateMachine.beginRest();
    m_restClock.start();
    m_lblRestTimer->setText(QString("Odpoczynek: %1 s").arg(m_restTimeRemaining));
    if (!m_stateMachine.paused()) m_restTimer->start();
    saveExecutionCheckpoint();
}


void TrainingTab::recordTrainingQueueLoss(std::size_t count) noexcept
{
    const auto remaining = std::numeric_limits<std::uint64_t>::max() - m_sessionDroppedMeasurementSamples;
    m_sessionDroppedMeasurementSamples += std::min<std::uint64_t>(remaining, count);
}

std::uint64_t TrainingTab::trainingQueueLossCount() const
{
    std::lock_guard<std::mutex> lock(m_measurementQueueMutex);
    const auto remaining = std::numeric_limits<std::uint64_t>::max() - m_sessionDroppedMeasurementSamples;
    const auto pending = m_stateMachine.running()
        ? std::min<std::uint64_t>(remaining, m_droppedMeasurementSamples) : 0;
    return m_sessionDroppedMeasurementSamples + pending;
}

QJsonObject TrainingTab::buildExecutionCheckpoint() const
{
    QJsonObject state;
    state.insert("format_version", 2);
    // Decimal string preserves the exact uint64 count across JSON storage.
    state.insert("training_queue_dropped_samples",
                 QString::number(static_cast<qulonglong>(trainingQueueLossCount())));
    state.insert("training_queue_loss_known", m_sessionQueueLossKnown);
    state.insert("force_quantity", QStringLiteral("force_magnitude_n"));
    state.insert("state", static_cast<int>(m_stateMachine.state()));
    state.insert("resume_state", static_cast<int>(m_stateMachine.resumeState()));
    state.insert("current_exercise_index", m_currentExerciseIndex);
    state.insert("current_series_index", m_currentSeriesIndex);
    state.insert("current_repetition_index", m_currentRepIndex);
    state.insert("rest_target", static_cast<int>(m_stateMachine.restTarget()));
    state.insert("session_elapsed_ms", static_cast<double>(m_trainingClock.sessionMilliseconds()));
    state.insert("active_elapsed_ms", static_cast<double>(m_trainingClock.activeMilliseconds()));
    qint64 remainingRestMs = m_restDurationMs;
    if (m_stateMachine.resting() && !m_stateMachine.paused() && m_restClock.isValid())
        remainingRestMs = qMax<qint64>(0, m_restDurationMs - m_restClock.elapsed());
    state.insert("rest_remaining_ms", static_cast<double>(remainingRestMs));

    const auto detectorSnapshot = m_repetitionDetector.snapshot();
    QJsonObject detector;
    detector.insert("version", static_cast<int>(detectorSnapshot.version));
    detector.insert("active", detectorSnapshot.active);
    detector.insert("waiting_for_release", detectorSnapshot.waitingForRelease);
    detector.insert("start_timestamp_ms", static_cast<double>(detectorSnapshot.startTimestampMs));
    detector.insert("last_timestamp_ms", static_cast<double>(detectorSnapshot.lastTimestampMs));
    detector.insert("peak_timestamp_ms", static_cast<double>(detectorSnapshot.peakTimestampMs));
    detector.insert("peak_force_n", detectorSnapshot.peakForceN);
    detector.insert("area_force_ms", detectorSnapshot.areaForceMs);
    detector.insert("previous_force_n", detectorSnapshot.previousForceN);
    detector.insert("sample_count", static_cast<double>(detectorSnapshot.sampleCount));
    QJsonArray inFlightSamples;
    for (const auto& sample : detectorSnapshot.samples) {
        QJsonObject value;
        value.insert("timestamp_ms", static_cast<double>(sample.timestampMs));
        value.insert("force_n", sample.forceN);
        inFlightSamples.append(value);
    }
    detector.insert("samples", inFlightSamples);
    state.insert("repetition_detector", detector);

    QJsonArray plan;
    for (const auto& exercise : m_exercisePlan) {
        QJsonObject item;
        item.insert("name", exercise.name);
        item.insert("series_count", exercise.seriesCount);
        item.insert("repetitions_per_series", exercise.repsPerSeries);
        item.insert("target_force_n", exercise.targetForce);
        item.insert("rest_seconds", exercise.restTime);
        item.insert("game_type", exercise.gameType);
        plan.append(item);
    }
    state.insert("exercise_plan", plan);
    return state;
}

bool TrainingTab::saveExecutionCheckpoint()
{
    if (!m_analyticsWidget) return false;
    if (!m_stateMachine.running()) return true;
    updateSessionClocks();
    m_analyticsWidget->setExecutionState(buildExecutionCheckpoint());
    return m_analyticsWidget->saveSessionCheckpoint();
}

bool TrainingTab::restoreExecutionCheckpoint(const QJsonObject& checkpoint)
{
    const auto reject = [](const QString& reason) {
        qWarning().noquote() << "Checkpoint restore rejected at" << reason;
        return false;
    };
    qWarning() << "Checkpoint restore started; version =" << checkpoint.value("format_version").toInt()
               << "keys =" << checkpoint.keys();
    // Phase 1: parse and validate everything into temporary values. No live
    // session, analytics, timer, or widget state is changed in this phase.
    const int checkpointVersion = checkpoint.value("format_version").toInt();
    if ((checkpointVersion != 1 && checkpointVersion != 2) ||
        !checkpoint.value("exercise_plan").isArray() || !m_analyticsWidget)
        return reject(QStringLiteral("validation-1"));

    const auto isFiniteNonNegative = [](double value) {
        return std::isfinite(value) && value >= 0.0;
    };
    const auto readUnsignedTimestamp = [&reject](const QJsonValue& value, std::uint32_t& result) {
        if (!value.isDouble()) return reject(QStringLiteral("validation-2"));
        const double number = value.toDouble();
        if (!std::isfinite(number) || number < 0.0 ||
            number > static_cast<double>(std::numeric_limits<std::uint32_t>::max()) ||
            std::floor(number) != number) return reject(QStringLiteral("validation-3"));
        result = static_cast<std::uint32_t>(number);
        return true;
    };

    // Legacy checkpoints lack this diagnostic. Never infer zero historical loss.
    std::uint64_t stagedQueueLoss = 0;
    bool stagedQueueLossKnown = false;
    const auto quantity = checkpoint.value("force_quantity");
    if (!quantity.isUndefined() && quantity.toString() != QStringLiteral("force_magnitude_n"))
        return reject(QStringLiteral("force-quantity"));
    const auto lossValue = checkpoint.value("training_queue_dropped_samples");
    const auto knownValue = checkpoint.value("training_queue_loss_known");
    if (!lossValue.isUndefined() || !knownValue.isUndefined()) {
        if (!lossValue.isString() || !knownValue.isBool())
            return reject(QStringLiteral("queue-loss-type"));
        const QString digits = lossValue.toString();
        if (digits.isEmpty() || digits.size() > 20)
            return reject(QStringLiteral("queue-loss-value"));
        for (const QChar ch : digits)
            if (ch < QLatin1Char('0') || ch > QLatin1Char('9'))
                return reject(QStringLiteral("queue-loss-value"));
        bool ok = false;
        stagedQueueLoss = digits.toULongLong(&ok);
        if (!ok) return reject(QStringLiteral("queue-loss-range"));
        stagedQueueLossKnown = knownValue.toBool();
    }

    QVector<TrainingExercise> stagedPlan;
    const QJsonArray planValues = checkpoint.value("exercise_plan").toArray();
    if (planValues.isEmpty() || planValues.size() > MaximumPlanExercises) return reject(QStringLiteral("validation-4"));
    for (const QJsonValue& value : planValues) {
        if (!value.isObject()) return reject(QStringLiteral("validation-5"));
        const QJsonObject item = value.toObject();
        TrainingExercise exercise;
        exercise.name = item.value("name").toString();
        exercise.seriesCount = item.value("series_count").toInt(-1);
        exercise.repsPerSeries = item.value("repetitions_per_series").toInt(-1);
        exercise.targetForce = item.value("target_force_n").toDouble(-1.0);
        exercise.restTime = item.value("rest_seconds").toDouble(-1.0);
        exercise.gameType = item.value("game_type").toString();
        if (exercise.gameType == QStringLiteral("scored_earth"))
            exercise.gameType = QStringLiteral("scorched_earth");
        if (!validTrainingExercise(exercise))
            return reject(QStringLiteral("validation-6"));
        stagedPlan.append(exercise);
    }

    const int exerciseIndex = checkpoint.value("current_exercise_index").toInt(-1);
    const int seriesIndex = checkpoint.value("current_series_index").toInt(-1);
    const int repetitionIndex = checkpoint.value("current_repetition_index").toInt(-1);
    if (exerciseIndex < 0 || exerciseIndex >= stagedPlan.size() ||
        seriesIndex < 0 || seriesIndex >= stagedPlan[exerciseIndex].seriesCount ||
        repetitionIndex < 0 || repetitionIndex >= stagedPlan[exerciseIndex].repsPerSeries)
        return reject(QStringLiteral("validation-7"));

    const int savedStateValue = checkpoint.value("state").toInt(
        static_cast<int>(biofeedback::training::SessionState::Active));
    const int resumeStateValue = checkpoint.value("resume_state").toInt(
        static_cast<int>(biofeedback::training::SessionState::Active));
    if (savedStateValue < static_cast<int>(biofeedback::training::SessionState::Active) ||
        savedStateValue > static_cast<int>(biofeedback::training::SessionState::Resting) ||
        resumeStateValue < static_cast<int>(biofeedback::training::SessionState::Active) ||
        resumeStateValue > static_cast<int>(biofeedback::training::SessionState::Resting))
        return reject(QStringLiteral("validation-8"));

    const auto savedState = static_cast<biofeedback::training::SessionState>(savedStateValue);
    auto resumeState = static_cast<biofeedback::training::SessionState>(resumeStateValue);
    if (savedState == biofeedback::training::SessionState::Resting)
        resumeState = biofeedback::training::SessionState::Resting;
    else if (savedState != biofeedback::training::SessionState::Paused)
        resumeState = biofeedback::training::SessionState::Active;
    if (savedState != biofeedback::training::SessionState::Active &&
        savedState != biofeedback::training::SessionState::Paused &&
        savedState != biofeedback::training::SessionState::Resting)
        return reject(QStringLiteral("validation-9"));

    const int savedRestTarget = checkpoint.value("rest_target").toInt(
        static_cast<int>(biofeedback::training::RestTarget::NextSeries));
    if (savedRestTarget < static_cast<int>(biofeedback::training::RestTarget::NextSeries) ||
        savedRestTarget > static_cast<int>(biofeedback::training::RestTarget::NextExercise))
        return reject(QStringLiteral("validation-10"));
    const auto restTarget = static_cast<biofeedback::training::RestTarget>(savedRestTarget);

    const double restMsValue = checkpoint.value("rest_remaining_ms").toDouble(0.0);
    const double sessionMsValue = checkpoint.value("session_elapsed_ms").toDouble(-1.0);
    const double activeMsValue = checkpoint.value("active_elapsed_ms").toDouble(-1.0);
    if (!isFiniteNonNegative(restMsValue) || restMsValue > MaximumRestMs ||
        !isFiniteNonNegative(sessionMsValue) || sessionMsValue > 9.0e15 ||
        !isFiniteNonNegative(activeMsValue) || activeMsValue > sessionMsValue)
        return reject(QStringLiteral("validation-11"));
    const qint64 stagedRestMs = static_cast<qint64>(std::floor(restMsValue));
    const qint64 sessionMs = static_cast<qint64>(std::floor(sessionMsValue));
    const qint64 activeMs = static_cast<qint64>(std::floor(activeMsValue));
    if (resumeState == biofeedback::training::SessionState::Resting && stagedRestMs <= 0)
        return reject(QStringLiteral("validation-12"));
    const qint64 effectiveRestMs = resumeState == biofeedback::training::SessionState::Resting
        ? stagedRestMs : 0;

    biofeedback::training::SessionStateMachine stagedStateMachine;
    if (!stagedStateMachine.restore(biofeedback::training::SessionState::Paused,
                                    resumeState, restTarget)) { addDebugMessage("Punkt kontrolny odrzucony: nieprawidłowy stan automatu sesji.", "ERROR"); return reject(QStringLiteral("validation-13")); }

    // Parse and validate the detector independently of the live detector.
    biofeedback::training::RepetitionDetector stagedDetector;
    stagedDetector.setTargetForce(stagedPlan[exerciseIndex].targetForce);
    const QJsonObject detectorObject = checkpoint.value("repetition_detector").toObject();
    const bool hasDetectorSnapshot = !detectorObject.isEmpty();
    if (checkpointVersion >= 2 && !hasDetectorSnapshot) return reject(QStringLiteral("validation-14"));
    if (hasDetectorSnapshot && resumeState == biofeedback::training::SessionState::Active) {
        biofeedback::training::RepetitionDetectorSnapshot detectorSnapshot;
        const int detectorVersion = detectorObject.value("version").toInt(-1);
        if (detectorVersion != 1 || !detectorObject.value("samples").isArray())
            return reject(QStringLiteral("validation-15"));
        detectorSnapshot.version = static_cast<std::uint32_t>(detectorVersion);
        detectorSnapshot.active = detectorObject.value("active").toBool(false);
        detectorSnapshot.waitingForRelease = detectorObject.value("waiting_for_release").toBool(false);
        if (!readUnsignedTimestamp(detectorObject.value("start_timestamp_ms"), detectorSnapshot.startTimestampMs) ||
            !readUnsignedTimestamp(detectorObject.value("last_timestamp_ms"), detectorSnapshot.lastTimestampMs) ||
            !readUnsignedTimestamp(detectorObject.value("peak_timestamp_ms"), detectorSnapshot.peakTimestampMs))
            return reject(QStringLiteral("validation-16"));
        detectorSnapshot.peakForceN = detectorObject.value("peak_force_n").toDouble(
            std::numeric_limits<double>::quiet_NaN());
        detectorSnapshot.areaForceMs = detectorObject.value("area_force_ms").toDouble(
            std::numeric_limits<double>::quiet_NaN());
        detectorSnapshot.previousForceN = detectorObject.value("previous_force_n").toDouble(
            std::numeric_limits<double>::quiet_NaN());
        const double sampleCount = detectorObject.value("sample_count").toDouble(-1.0);
        const QJsonArray samples = detectorObject.value("samples").toArray();
        if (!std::isfinite(sampleCount) || sampleCount < 0.0 || sampleCount > 100000.0 ||
            std::floor(sampleCount) != sampleCount || samples.size() != static_cast<int>(sampleCount))
            return reject(QStringLiteral("validation-17"));
        detectorSnapshot.sampleCount = static_cast<std::size_t>(sampleCount);
        detectorSnapshot.samples.reserve(static_cast<std::size_t>(samples.size()));
        for (const QJsonValue& value : samples) {
            if (!value.isObject()) return reject(QStringLiteral("validation-18"));
            const QJsonObject sample = value.toObject();
            std::uint32_t timestamp = 0;
            const double force = sample.value("force_n").toDouble(
                std::numeric_limits<double>::quiet_NaN());
            if (!readUnsignedTimestamp(sample.value("timestamp_ms"), timestamp) ||
                !isFiniteNonNegative(force)) return reject(QStringLiteral("validation-19"));
            detectorSnapshot.samples.push_back({timestamp, force});
        }
        if (!stagedDetector.restore(detectorSnapshot)) { addDebugMessage("Punkt kontrolny odrzucony: nieprawidłowy stan detektora.", "ERROR"); return reject(QStringLiteral("validation-20")); }
    }

    // The statistics are already loaded from the recovered history entry.
    // Stage their shape before committing any of the execution state.
    const QVector<ExerciseStats> stagedStats = m_analyticsWidget->currentStats();
    if (stagedStats.size() != stagedPlan.size()) { addDebugMessage(QString("Punkt kontrolny odrzucony: liczba zestawów statystyk (%1) różni się od planu (%2).").arg(stagedStats.size()).arg(stagedPlan.size()), "ERROR"); return reject(QStringLiteral("validation-21")); }
    for (int index = 0; index < stagedPlan.size(); ++index) {
        if (stagedStats[index].exerciseName != stagedPlan[index].name) { addDebugMessage(QString("Punkt kontrolny odrzucony: nazwa ćwiczenia %1 nie zgadza się z planem %2.").arg(stagedStats[index].exerciseName, stagedPlan[index].name), "ERROR"); return reject(QStringLiteral("validation-22")); }
    }

    std::vector<biofeedback::training::RepetitionRecord> stagedSeriesRepetitions;
    for (const auto& record : stagedStats[exerciseIndex].repetitions) {
        if (record.seriesIndex == seriesIndex + 1)
            stagedSeriesRepetitions.push_back(record.measurement);
    }

    // Phase 2: commit. All rejectable input has been checked above.
    m_exercisePlan = std::move(stagedPlan);
    m_exerciseStats = std::move(stagedStats);
    m_analyticsWidget->setExecutionState(checkpoint);
    m_currentExerciseIndex = exerciseIndex;
    m_currentSeriesIndex = seriesIndex;
    m_currentRepIndex = repetitionIndex;
    m_restDurationMs = effectiveRestMs;
    m_restTimeRemaining = static_cast<int>((effectiveRestMs + 999) / 1000);
    m_restClock.invalidate();
    m_sessionElapsedOffsetMs = sessionMs;
    m_trainingClock.restore(sessionMs, activeMs);
    m_sessionTime = static_cast<int>(sessionMs / 1000);
    m_sessionClock.start();
    m_stateMachine = stagedStateMachine;
    {
        std::lock_guard<std::mutex> lock(m_measurementQueueMutex);
        m_measurementQueue.clear();
        m_droppedMeasurementSamples = 0;
    }
    m_sessionDroppedMeasurementSamples = stagedQueueLoss;
    m_sessionQueueLossKnown = stagedQueueLossKnown;
    m_repetitionDetector = stagedDetector;
    m_currentSeriesRepetitions = std::move(stagedSeriesRepetitions);

    m_exerciseSelector->clear();
    for (const auto& exercise : m_exercisePlan) m_exerciseSelector->addItem(exercise.name);
    m_exerciseSelector->setCurrentIndex(m_currentExerciseIndex);
    m_configBox->setEnabled(false);
    m_btnSave->setEnabled(false);
    m_btnStartStop->setText("Stop");
    m_btnStartStop->setAccessibleName(tr("Zakończ trening"));
    m_btnStartStop->setToolTip(tr("Zakończ bieżący trening i zachowaj zarejestrowane wyniki."));
    gui::navigation::configureButton(*m_btnStartStop, gui::navigation::ButtonRole::Stop,
        QStringLiteral("media-playback-stop"), QStyle::SP_MediaStop);
    m_btnPauseResume->setEnabled(true);
    m_btnPauseResume->setText("Wznów");
    m_btnPauseResume->setAccessibleName(tr("Wznów trening"));
    m_btnPauseResume->setToolTip(tr("Wznów wstrzymaną sesję po sprawdzeniu gotowości czujnika."));
    m_btnPauseResume->setAccessibleDescription(m_btnPauseResume->toolTip());
    gui::navigation::configureButton(*m_btnPauseResume, gui::navigation::ButtonRole::Secondary,
        QStringLiteral("media-playback-start"), QStyle::SP_MediaPlay);
    configureGameForExercise();
    if (m_currentGame) {
        m_currentGame->reset();
        m_currentGame->start();
        m_currentGame->pause();
    }
    updateProgressWidgets();
    updateDisplay();
    if (m_stateMachine.resting()) {
        m_lblRestTimer->setText(QString("Odpoczynek: %1 s — sesja odzyskana, wstrzymana").arg(m_restTimeRemaining));
        m_restTimer->stop();
    } else {
        m_lblRestTimer->clear();
    }
    m_timer->start();
    return true;
}

void TrainingTab::updateRestDisplay()
{
    if (!m_restClock.isValid()) return;
    const qint64 remainingMs = qMax<qint64>(
        0, m_restDurationMs - m_restClock.elapsed());
    m_restTimeRemaining = static_cast<int>((remainingMs + 999) / 1000);
    m_lblRestTimer->setText(QString("Odpoczynek: %1 s").arg(m_restTimeRemaining));
}

QString TrainingTab::getExerciseDisplayName(int index) const
{
    if (index >= 0 && index < m_exercisePlan.size()) {
        return m_exercisePlan[index].name;
    }
    return "";
}

QColor TrainingTab::getForceColor(double current, double target) const
{
    if (!std::isfinite(current) || !std::isfinite(target) || target <= 0.0) return Qt::gray;
    // Above-target is a distinct training status, not a validated safety limit.
    if (current > target) return QColor(255, 170, 45);

    double ratio = current / target;
    if (ratio < 0.5) return QColor(255, 100, 100);
    if (ratio < 0.8) return QColor(255, 200, 100);
    if (ratio < 1.0) return QColor(100, 255, 100);
    return QColor(50, 200, 50);
}

// ==================== Debug Terminal Methods ====================

void TrainingTab::addDebugMessage(const QString& message, const QString& type)
{
    // Wysyłaj wiadomość do centralnego DebugManager, który przekaże ją do DebugTab
    core::DebugManager::instance().sendDebugMessage(message, type);
}

} // namespace tab
