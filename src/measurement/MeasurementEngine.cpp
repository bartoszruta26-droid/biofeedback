#include "measurement/MeasurementEngine.hpp"

#include <algorithm>
#include <string_view>
#include <chrono>
#include <cmath>
#include <utility>
#include <stdexcept>
#include <limits>

namespace biofeedback::measurement {
namespace {
struct CallbackFrame {
    const void* entry;
    CallbackFrame* previous;
};
thread_local CallbackFrame* activeCallback = nullptr;

// Keep the full stack: writer A can enter engine B, whose writer may
// otherwise block trying to reacquire A's gate on the same thread.
class CommitScope final {
public:
    explicit CommitScope(const MeasurementEngine* engine) noexcept
        : engine_(engine), previous_(current_) { current_ = this; }
    ~CommitScope() { current_ = previous_; }
    CommitScope(const CommitScope&) = delete;
    CommitScope& operator=(const CommitScope&) = delete;

    static bool contains(const MeasurementEngine* engine) noexcept {
        for (auto scope = current_; scope; scope = scope->previous_)
            if (scope->engine_ == engine) return true;
        return false;
    }

private:
    const MeasurementEngine* engine_;
    const CommitScope* previous_;
    inline static thread_local const CommitScope* current_ = nullptr;
};

std::int64_t nowUnixMilliseconds() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
}

// The longest accepted ASCII spelling is "kilograms". Reject longer
// inputs by size before inspecting or copying any bytes.
constexpr std::size_t maxUnitLength = std::string_view{"kilograms"}.size();
}

const char* qualityName(Quality quality) noexcept {
    switch (quality) {
    case Quality::Valid: return "valid";
    case Quality::SensorRejected: return "sensor_rejected";
    case Quality::NonFiniteValue: return "non_finite_value";
    case Quality::MissingTimestamp: return "missing_timestamp";
    case Quality::InvalidUnit: return "invalid_unit";
    case Quality::InvalidSource: return "invalid_source";
    case Quality::OutsideConfiguredRange: return "outside_configured_range";
    }
    return "unknown";
}

MeasurementEngine::MeasurementEngine(MeasurementEngineConfig config)
    : m_config(config), m_nextSequence(config.initialSequence) {
    if (m_nextSequence == 0 || m_nextSequence > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) {
        throw std::invalid_argument("MeasurementEngine initial sequence is outside the supported range");
    }
    if (m_config.historyCapacity == 0) m_config.historyCapacity = 1;
    if (m_config.publicationCapacity == 0)
        throw std::invalid_argument("MeasurementEngine publication capacity must be positive");
    if (!std::isfinite(m_config.minimumValue) ||
        !std::isfinite(m_config.maximumValue) ||
        m_config.minimumValue > m_config.maximumValue) {
        throw std::invalid_argument("MeasurementEngine bounds must be finite and ordered");
    }
}

bool MeasurementEngine::normalizeUnit(const std::string& inputUnit,
                                      std::string& canonicalUnit,
                                      double& multiplier) {
    multiplier = 1.0;
    if (inputUnit.empty() || inputUnit.size() > maxUnitLength) {
        canonicalUnit.clear();
        return false;
    }

    // Snapshot before assigning: callers may normalize a string in place.
    char folded[maxUnitLength];
    std::transform(inputUnit.begin(), inputUnit.end(), folded, [](char c) {
        return static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
    });
    const std::string_view unit(folded, inputUnit.size());
    if (unit == "n" || unit == "newton" || unit == "newtons") canonicalUnit = "N";
    else if (unit == "kg" || unit == "kilogram" || unit == "kilograms") canonicalUnit = "kg";
    else if (unit == "g" || unit == "gram" || unit == "grams") { canonicalUnit = "kg"; multiplier = 0.001; }
    else if (unit == "mg") { canonicalUnit = "kg"; multiplier = 0.000001; }
    else if (unit == "m" || unit == "meter" || unit == "metre") canonicalUnit = "m";
    else if (unit == "cm") { canonicalUnit = "m"; multiplier = 0.01; }
    else if (unit == "mm") { canonicalUnit = "m"; multiplier = 0.001; }
    else if (unit == "v" || unit == "volt" || unit == "volts") canonicalUnit = "V";
    else if (unit == "mv") { canonicalUnit = "V"; multiplier = 0.001; }
    else if (unit == "uv") { canonicalUnit = "V"; multiplier = 0.000001; }
    else if (unit == "count" || unit == "counts" || unit == "raw") canonicalUnit = "count";
    else {
        canonicalUnit.clear();
        return false;
    }
    return true;
}

MeasurementSample MeasurementEngine::ingest(const MeasurementInput& input) {
    MeasurementSample output;
    (void)ingest(input, output);
    return output;
}

void MeasurementEngine::setCommitHook(CommitHook hook) {
    if (CommitScope::contains(this))
        throw std::logic_error("Cannot replace an active measurement writer from its own thread");
    // The ingest gate serializes invocation and replacement. Keep the
    // retired target in the parameter until after the gate is released:
    // captured resources may call back into the engine on destruction.
    std::lock_guard<std::mutex> ingestLock(m_ingestMutex);
    m_commitHook.swap(hook);
}

namespace {
void countIngressRejection(std::atomic<std::uint64_t>& counter) noexcept {
    // All callers hold the engine's serialized ingest gate.
    const auto value = counter.load(std::memory_order_relaxed);
    if (value != std::numeric_limits<std::uint64_t>::max())
        counter.store(value + 1, std::memory_order_relaxed);
}
} // namespace

bool MeasurementEngine::ingest(const MeasurementInput& input, MeasurementSample& output) {
    if (CommitScope::contains(this)) {
        // The outer writer already owns this engine's ingest gate.
        countIngressRejection(m_commitRejectedCount);
        output = MeasurementSample{};
        return false;
    }
    MeasurementSample sample;
    sample.ingestMonotonicNs = static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
    sample.timestampUnixMs = nowUnixMilliseconds();
    sample.deviceTimestampMs = input.deviceTimestampMs;
    sample.rawValue = input.rawValue;
    sample.value = input.value;
    sample.source = input.source;

    double multiplier = 1.0;
    if (input.source.empty()) {
        sample.quality = Quality::InvalidSource;
    } else if (!normalizeUnit(input.unit, sample.unit, multiplier)) {
        sample.quality = Quality::InvalidUnit;
    } else if (!input.sensorValid) {
        sample.quality = Quality::SensorRejected;
    } else if (!input.hasTimestamp) {
        sample.quality = Quality::MissingTimestamp;
    } else if (!std::isfinite(input.value)) {
        sample.quality = Quality::NonFiniteValue;
    } else {
        sample.value = input.value * multiplier;
        if (!std::isfinite(sample.value)) {
            sample.quality = Quality::NonFiniteValue;
        } else if (sample.value < m_config.minimumValue ||
                   sample.value > m_config.maximumValue) {
            sample.quality = Quality::OutsideConfiguredRange;
        } else {
            sample.quality = Quality::Valid;
        }
    }

    // Serialize producers independently from the state mutex. The persistence
    // hook may wait for bounded journal admission, so it must not block readers
    // of history or subscription management.
    std::unique_lock<std::mutex> ingestLock(m_ingestMutex);
    if (m_publications.size() >= m_config.publicationCapacity) {
        countIngressRejection(m_publicationFullCount);
        output = MeasurementSample{};
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_nextSequence == 0 ||
            m_nextSequence > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) {
            countIngressRejection(m_sequenceExhaustedCount);
            output = MeasurementSample{};
            return false;
        }
        sample.sequence = m_nextSequence;
    }

    if (m_commitHook) {
        bool committed = false;
        try {
            CommitScope scope(this);
            committed = m_commitHook(sample);
        } catch (...) {
            committed = false;
        }
        if (!committed) {
            countIngressRejection(m_commitRejectedCount);
            output = MeasurementSample{};
            return false;
        }
    }

    std::vector<std::shared_ptr<CallbackEntry>> callbacks;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        // m_ingestMutex guarantees that no other producer can consume this
        // sequence while the commit hook executes outside the state mutex.
        ++m_nextSequence;
        m_history.push_back(sample);
        // Keep the hot ingest path O(1): dropping the oldest sample must not
        // shift the entire retained history on every acquisition frame.
        if (m_history.size() > m_config.historyCapacity)
            m_history.pop_front();
        callbacks.reserve(m_callbacks.size());
        for (const auto& entry : m_callbacks) callbacks.push_back(entry.second);
    }
    if (!callbacks.empty()) m_publications.push_back({sample, std::move(callbacks)});
    const bool ownDispatch = !m_dispatching && !m_publications.empty();
    if (ownDispatch) m_dispatching = true;
    output = sample;
    ingestLock.unlock();
    if (ownDispatch) drainPublications();
    return true;
}

void MeasurementEngine::drainPublications() {
    for (;;) {
        Publication publication;
        {
            std::lock_guard<std::mutex> lock(m_ingestMutex);
            if (m_publications.empty()) {
                m_dispatching = false;
                return;
            }
            publication = std::move(m_publications.front());
            m_publications.pop_front();
        }
        publish(publication);
    }
}

void MeasurementEngine::publish(const Publication& publication) {
    for (const auto& entry : publication.callbacks) {
        {
            std::lock_guard<std::mutex> lock(entry->mutex);
            if (!entry->active) continue;
            ++entry->inFlight;
        }
        CallbackFrame frame{entry.get(), activeCallback};
        activeCallback = &frame;
        try {
            entry->callback(publication.sample);
        } catch (...) {
            // Ordered publication has one dispatch owner. The relaxed atomic
            // permits concurrent diagnostic reads without copying clinical data.
            const auto failures = m_subscriberFailureCount.load(std::memory_order_relaxed);
            if (failures != std::numeric_limits<std::uint64_t>::max())
                m_subscriberFailureCount.store(failures + 1, std::memory_order_relaxed);
        }
        activeCallback = frame.previous;
        bool retire = false;
        {
            std::lock_guard<std::mutex> lock(entry->mutex);
            --entry->inFlight;
            if (entry->inFlight == 0) {
                retire = !entry->active;
                entry->idle.notify_all();
            }
        }
        if (!retire) continue;
        // Retire inactive entries only after the final invocation drains.
        // Lock order is state then entry; external waiters retain shared ownership.
        {
            std::lock_guard<std::mutex> stateLock(m_mutex);
            std::lock_guard<std::mutex> entryLock(entry->mutex);
            if (!entry->active && entry->inFlight == 0) {
                for (auto it = m_callbacks.begin(); it != m_callbacks.end(); ++it) {
                    if (it->second == entry) {
                        m_callbacks.erase(it);
                        break;
                    }
                }
            }
        }
    }
}

MeasurementEngine::CallbackToken MeasurementEngine::subscribe(SampleCallback callback) {
    if (!callback) return 0;
    std::lock_guard<std::mutex> lock(m_mutex);
    const CallbackToken token = m_nextToken++;
    m_callbacks.emplace(token, std::make_shared<CallbackEntry>(std::move(callback)));
    return token;
}

void MeasurementEngine::unsubscribe(CallbackToken token) {
    if (token == 0) return;
    std::shared_ptr<CallbackEntry> entry;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        const auto it = m_callbacks.find(token);
        if (it == m_callbacks.end()) return;
        entry = it->second;
        // Keep the entry discoverable until an external waiter drains it.
        // Self-removal must not hide an invocation still using subscriber state.
    }
    // Return only after all callbacks already admitted for this subscriber finish.
    std::unique_lock<std::mutex> lock(entry->mutex);
    entry->active = false;
    // Never block a measurement callback on another admitted callback:
    // two producers may be executing callbacks that remove each other.
    // External callers still wait for all admitted invocations; an inactive
    // busy entry remains discoverable until its final invocation drains.
    if (activeCallback != nullptr && entry->inFlight != 0) return;
    entry->idle.wait(lock, [&entry] { return entry->inFlight == 0; });
    lock.unlock();
    std::lock_guard<std::mutex> stateLock(m_mutex);
    m_callbacks.erase(token);
}

std::vector<MeasurementSample> MeasurementEngine::history() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return std::vector<MeasurementSample>(m_history.begin(), m_history.end());
}

void MeasurementEngine::clearHistory() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_history.clear();
}

} // namespace biofeedback::measurement
