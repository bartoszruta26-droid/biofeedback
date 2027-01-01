#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <condition_variable>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace biofeedback::measurement {

enum class Quality {
    Valid,
    SensorRejected,
    NonFiniteValue,
    MissingTimestamp,
    InvalidUnit,
    InvalidSource,
    OutsideConfiguredRange
};

const char* qualityName(Quality quality) noexcept;

struct MeasurementInput {
    std::uint32_t deviceTimestampMs{0};
    bool hasTimestamp{false};
    std::int32_t rawValue{0};
    double value{0.0};
    bool sensorValid{false};
    std::string unit;
    std::string source;
};

struct MeasurementSample {
    std::uint64_t sequence{0};
    // Host monotonic timestamp captured at engine ingress; never persisted as wall-clock time.
    std::uint64_t ingestMonotonicNs{0};
    std::int64_t timestampUnixMs{0};
    std::uint32_t deviceTimestampMs{0};
    std::int32_t rawValue{0};
    double value{0.0};
    std::string unit;
    std::string source;
    Quality quality{Quality::SensorRejected};

    bool isValid() const noexcept { return quality == Quality::Valid; }
};

struct MeasurementEngineConfig {
    double minimumValue{-1.0e12};
    double maximumValue{1.0e12};
    std::size_t historyCapacity{512};
    // First sequence to assign; initialize from the recovered journal on server restart.
    std::uint64_t initialSequence{1};
    // Maximum committed samples waiting for ordered subscriber delivery.
    std::size_t publicationCapacity{1024};
};

// Lifetime counters of failed admission, separate from committed samples
// whose measurement quality is invalid. No clinical data or identities.
struct IngressRejectionCounts {
    std::uint64_t publicationFull{0};
    std::uint64_t sequenceExhausted{0};
    std::uint64_t commitRejected{0};
};

class MeasurementEngine final {
public:
    using SampleCallback = std::function<void(const MeasurementSample&)>;
    using CallbackToken = std::uint64_t;
    // A commit hook must durably accept a sample before it enters history or
    // reaches subscribers. It runs outside the state mutex but within the
    // serialized ingest gate; it must not call ingest recursively. Returning
    // false (or throwing) rejects the sample.
    using CommitHook = std::function<bool(const MeasurementSample&)>;

    explicit MeasurementEngine(MeasurementEngineConfig config = {});
    // Commit order is also subscriber delivery order. The producer owning
    // dispatch drains callbacks; concurrent/reentrant producers may return
    // after commit, before delivery. A full publication queue rejects ingress
    // before persistence (false / sequence zero), rather than losing a commit.
    MeasurementSample ingest(const MeasurementInput& input);
    bool ingest(const MeasurementInput& input, MeasurementSample& output);
    // Reuses one writer instance across attempts, including failed commits.
    // Replacement waits for any running writer. A writer must not replace
    // itself or recursively call ingest on this engine. On the same thread,
    // such replacement throws std::logic_error and nested ingest returns
    // false with sequence zero and increments commitRejected. This includes
    // indirect recursion through another engine. Avoid cross-thread cycles.
    void setCommitHook(CommitHook hook);
    // Zero indicates an empty callback or exhausted token space. Tokens
    // are never reused, including after removal.
    CallbackToken subscribe(SampleCallback callback);
    // Stops future admission. Outside measurement callbacks this is also a
    // drain barrier for admitted invocations. Callback-initiated removal
    // never waits for a busy subscriber (including another engine's callback)
    // to avoid cyclic waits. Do not destroy captured subscriber state until
    // a non-callback caller has completed unsubscribe(token).
    void unsubscribe(CallbackToken token);
    std::vector<MeasurementSample> history() const;
    void clearHistory();
    // Lifetime aggregate only: no exception strings, subscriber identities or samples.
    std::uint64_t subscriberFailureCount() const noexcept {
        return m_subscriberFailureCount.load(std::memory_order_relaxed);
    }

    // Each counter is monotonic and saturating. Concurrent reads are an
    // observational snapshot, not an atomic transaction across all counters.
    IngressRejectionCounts ingressRejectionCounts() const noexcept {
        return {m_publicationFullCount.load(std::memory_order_relaxed),
                m_sequenceExhaustedCount.load(std::memory_order_relaxed),
                m_commitRejectedCount.load(std::memory_order_relaxed)};
    }

    // ASCII aliases may be normalized in place. Failure clears canonicalUnit
    // and resets multiplier to 1.0. Only use the conversion on success.
    static bool normalizeUnit(const std::string& inputUnit,
                              std::string& canonicalUnit,
                              double& multiplier);

private:
    MeasurementEngineConfig m_config;
    mutable std::mutex m_mutex;
    // Preserves sequence/commit order while keeping slow persistence outside m_mutex.
    std::mutex m_ingestMutex;
    std::deque<MeasurementSample> m_history;
    struct CallbackEntry {
        explicit CallbackEntry(SampleCallback value) : callback(std::move(value)) {}
        CallbackToken token{0}; // Assigned once before publishing the entry.
        SampleCallback callback;
        std::mutex mutex;
        std::condition_variable idle;
        bool active{true};
        std::size_t inFlight{0};
    };
    struct Publication {
        MeasurementSample sample;
        std::vector<std::shared_ptr<CallbackEntry>> callbacks;
    };
    // Protected by m_ingestMutex; callbacks never run while holding it.
    std::deque<Publication> m_publications;
    bool m_dispatching{false};
    std::atomic<std::uint64_t> m_subscriberFailureCount{0};
    // Only the serialized ingest owner mutates these counters.
    std::atomic<std::uint64_t> m_publicationFullCount{0};
    std::atomic<std::uint64_t> m_sequenceExhaustedCount{0};
    std::atomic<std::uint64_t> m_commitRejectedCount{0};
    void drainPublications();
    void publish(const Publication& publication);
    std::map<CallbackToken, std::shared_ptr<CallbackEntry>> m_callbacks;
    // Invoked and replaced exclusively under m_ingestMutex.
    CommitHook m_commitHook;
    std::uint64_t m_nextSequence{1};
    CallbackToken m_nextToken{1};
};

} // namespace biofeedback::measurement
