#include "measurement/MeasurementEngine.hpp"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstdlib>
#include <future>
#include <iostream>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cmath>
#include <limits>
#include <mutex>
#include <thread>
#include <stdexcept>

using namespace biofeedback::measurement;

// The fallback keeps the RED test runnable before the diagnostic API exists.
template <typename Engine>
auto callbackFailures(const Engine& engine, int)
    -> decltype(engine.subscriberFailureCount()) {
    return engine.subscriberFailureCount();
}
template <typename Engine>
std::uint64_t callbackFailures(const Engine&, long) {
    return std::numeric_limits<std::uint64_t>::max();
}

int main() {
    // BF-RPI-C05: test every supported unit alias through real ingestion.
    struct UnitCase { const char* input; const char* canonical; double factor; };
    const UnitCase unitCases[] = {
        {"n", "N", 1.0}, {"newton", "N", 1.0}, {"newtons", "N", 1.0},
        {"kg", "kg", 1.0}, {"kilogram", "kg", 1.0}, {"kilograms", "kg", 1.0},
        {"g", "kg", 0.001}, {"gram", "kg", 0.001}, {"grams", "kg", 0.001},
        {"mg", "kg", 0.000001}, {"m", "m", 1.0}, {"meter", "m", 1.0},
        {"metre", "m", 1.0}, {"cm", "m", 0.01}, {"mm", "m", 0.001},
        {"v", "V", 1.0}, {"volt", "V", 1.0}, {"volts", "V", 1.0},
        {"mv", "V", 0.001}, {"uv", "V", 0.000001},
        {"count", "count", 1.0}, {"counts", "count", 1.0}, {"raw", "count", 1.0}
    };
    MeasurementEngine units({-100.0, 100.0, 2});
    MeasurementInput unitInput;
    unitInput.hasTimestamp = true;
    unitInput.sensorValid = true;
    unitInput.source = "synthetic-unit-matrix";
    unitInput.value = -12.0;
    for (const auto& fixture : unitCases) {
        std::string mixed = fixture.input;
        for (std::size_t i = 0; i < mixed.size(); i += 2)
            mixed[i] = static_cast<char>(mixed[i] - 'a' + 'A');
        for (const auto& spelling : {std::string(fixture.input), mixed}) {
            unitInput.unit = spelling;
            ++unitInput.deviceTimestampMs;
            const auto result = units.ingest(unitInput);
            assert(result.isValid() && result.unit == fixture.canonical);
            assert(std::abs(result.value - unitInput.value * fixture.factor) < 1e-12);
        }
    }
    for (const auto* unsupported : {"", "lb", "kgf", "unknown", " N "}) {
        unitInput.unit = unsupported;
        ++unitInput.deviceTimestampMs;
        assert(units.ingest(unitInput).quality == Quality::InvalidUnit);
    }

    // Exercise every ASCII case permutation and an in-place conversion.
    for (const auto& fixture : unitCases) {
        const std::string alias = fixture.input;
        for (unsigned mask = 0; mask < (1u << alias.size()); ++mask) {
            auto spelling = alias;
            for (std::size_t i = 0; i < spelling.size(); ++i)
                if (mask & (1u << i)) spelling[i] = static_cast<char>(spelling[i] - 'a' + 'A');
            double scale = -1;
            assert(MeasurementEngine::normalizeUnit(spelling, spelling, scale));
            assert(spelling == fixture.canonical && scale == fixture.factor);
        }
    }

    // A previous conversion must not leak its unit into an unsuccessful one.
    for (const auto& invalid : {std::string{}, std::string("kg\0g", 4), std::string("N "),
                                std::string("\xFF", 1), std::string("kilogramsX"),
                                std::string(1024 * 1024, 'N')}) {
        std::string canonical;
        double scale = 0;
        assert(MeasurementEngine::normalizeUnit("mV", canonical, scale));
        assert(canonical == "V" && scale == 0.001);
        assert(!MeasurementEngine::normalizeUnit(invalid, canonical, scale));
        assert(canonical.empty() && scale == 1.0);
        auto inPlace = invalid;
        assert(!MeasurementEngine::normalizeUnit(inPlace, inPlace, scale));
        assert(inPlace.empty() && scale == 1.0);
        unitInput.unit = invalid;
        const auto rejected = units.ingest(unitInput);
        assert(rejected.quality == Quality::InvalidUnit && rejected.unit.empty());
        assert(units.history().back().unit.empty());
    }
    unitInput.unit = "KiLoGrAmS";
    const auto recoveredUnit = units.ingest(unitInput);
    assert(recoveredUnit.isValid() && recoveredUnit.unit == "kg" && recoveredUnit.value == -12.0);

    // BF-034: exceptions are isolated but must not be silently invisible.
    MeasurementEngine diagnosticEngine;
    MeasurementInput diagnosticInput;
    diagnosticInput.hasTimestamp = true;
    diagnosticInput.sensorValid = true;
    diagnosticInput.unit = "N";
    diagnosticInput.source = "diagnostic-test";
    diagnosticInput.value = 12.0;
    int delivered = 0;
    const auto failingToken = diagnosticEngine.subscribe([](const MeasurementSample&) {
        throw std::runtime_error("synthetic callback exception");
    });
    diagnosticEngine.subscribe([&](const MeasurementSample&) { ++delivered; });
    if (callbackFailures(diagnosticEngine, 0) != 0) {
        std::cerr << "BF-034: subscriber failure diagnostic unavailable or nonzero at start\n";
        return 1;
    }
    diagnosticEngine.ingest(diagnosticInput);
    diagnosticInput.deviceTimestampMs = 12;
    diagnosticEngine.ingest(diagnosticInput);
    if (delivered != 2 || diagnosticEngine.history().size() != 2 ||
        callbackFailures(diagnosticEngine, 0) != 2) {
        std::cerr << "BF-034: throwing subscriber was not isolated and counted\n";
        return 1;
    }
    diagnosticEngine.unsubscribe(failingToken);
    diagnosticInput.deviceTimestampMs = 24;
    diagnosticEngine.ingest(diagnosticInput);
    if (delivered != 3 || callbackFailures(diagnosticEngine, 0) != 2) return 1;
    diagnosticEngine.clearHistory();
    if (callbackFailures(diagnosticEngine, 0) != 2) return 1;

    // BF-031: a malformed safety range must not silently become permissive.
    const auto rejectInvalidRange = [](double low, double high) {
        MeasurementEngineConfig config;
        config.minimumValue = low;
        config.maximumValue = high;
        bool rejected = false;
        try {
            MeasurementEngine invalidEngine(config);
        } catch (const std::invalid_argument&) {
            rejected = true;
        }
        if (!rejected) std::abort();
    };
    rejectInvalidRange(10.0, -10.0);
    rejectInvalidRange(std::numeric_limits<double>::quiet_NaN(), 10.0);
    rejectInvalidRange(-10.0, std::numeric_limits<double>::quiet_NaN());
    rejectInvalidRange(-std::numeric_limits<double>::infinity(), 10.0);
    rejectInvalidRange(-10.0, std::numeric_limits<double>::infinity());

    MeasurementEngine engine({-100.0, 100.0, 2});
    int callbackCount = 0;
    const auto token = engine.subscribe([&callbackCount](const MeasurementSample&) {
        ++callbackCount;
    });
    assert(token != 0);

    MeasurementInput input;
    input.deviceTimestampMs = 1234;
    input.hasTimestamp = true;
    input.rawValue = 250;
    input.value = 2500.0;
    input.sensorValid = true;
    input.unit = "g";
    input.source = "sensor-test";

    const auto grams = engine.ingest(input);
    assert(grams.isValid());
    assert(grams.unit == "kg");
    assert(std::abs(grams.value - 2.5) < 1e-9);
    assert(grams.timestampUnixMs > 0);
    assert(grams.ingestMonotonicNs > 0);
    assert(grams.sequence == 1);

    MeasurementInput wrappedClockInput = input;
    wrappedClockInput.deviceTimestampMs = 0;
    const auto wrappedClockSample = engine.ingest(wrappedClockInput);
    assert(wrappedClockSample.isValid()); // uint32 device-clock wrap is not a missing timestamp
    assert(wrappedClockSample.deviceTimestampMs == 0);

    input.unit = "mm";
    input.value = 25.0;
    const auto millimetres = engine.ingest(input);
    assert(millimetres.isValid());
    assert(millimetres.unit == "m");
    assert(std::abs(millimetres.value - 0.025) < 1e-9);

    input.unit = "not-a-unit";
    assert(engine.ingest(input).quality == Quality::InvalidUnit);
    input.unit = "N";
    input.source.clear();
    assert(engine.ingest(input).quality == Quality::InvalidSource);
    input.source = "sensor-test";
    input.sensorValid = false;
    assert(engine.ingest(input).quality == Quality::SensorRejected);
    input.sensorValid = true;
    input.hasTimestamp = false;
    assert(engine.ingest(input).quality == Quality::MissingTimestamp);
    input.hasTimestamp = true;
    input.deviceTimestampMs = 1235;
    input.value = std::numeric_limits<double>::infinity();
    assert(engine.ingest(input).quality == Quality::NonFiniteValue);
    input.value = 101.0;
    assert(engine.ingest(input).quality == Quality::OutsideConfiguredRange);

    assert(callbackCount == 9);
    const auto history = engine.history();
    assert(history.size() == 2);
    assert(history.front().sequence == 8);
    assert(history.back().sequence == 9);

    engine.unsubscribe(token);
    engine.ingest(input);
    assert(callbackCount == 9);
    engine.clearHistory();
    assert(engine.history().empty());

    MeasurementEngine concurrentEngine;
    std::mutex callbackMutex;
    std::condition_variable callbackEntered;
    std::condition_variable releaseCallback;
    bool entered = false;
    bool release = false;
    std::atomic<bool> unsubscribeReturned{false};
    const auto concurrentToken = concurrentEngine.subscribe(
        [&](const MeasurementSample&) {
            std::unique_lock<std::mutex> lock(callbackMutex);
            entered = true;
            callbackEntered.notify_one();
            releaseCallback.wait(lock, [&] { return release; });
        });
    MeasurementInput concurrentInput;
    concurrentInput.deviceTimestampMs = 10;
    concurrentInput.hasTimestamp = true;
    concurrentInput.value = 1.0;
    concurrentInput.sensorValid = true;
    concurrentInput.unit = "N";
    concurrentInput.source = "unsubscribe-regression";
    std::thread producer([&] { concurrentEngine.ingest(concurrentInput); });
    {
        std::unique_lock<std::mutex> lock(callbackMutex);
        callbackEntered.wait(lock, [&] { return entered; });
    }
    std::thread remover([&] {
        concurrentEngine.unsubscribe(concurrentToken);
        unsubscribeReturned.store(true, std::memory_order_release);
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(25));
    assert(!unsubscribeReturned.load(std::memory_order_acquire));
    {
        std::lock_guard<std::mutex> lock(callbackMutex);
        release = true;
    }
    releaseCallback.notify_one();
    producer.join();
    remover.join();
    assert(unsubscribeReturned.load(std::memory_order_acquire));
    concurrentEngine.ingest(concurrentInput);
    assert(concurrentEngine.history().size() == 2);

    // Keep a persistent prefix while a batch retires itself. The first
    // one-shot listener queues a second sample before the others retire.
    {
        MeasurementEngine batch;
        assert(batch.subscribe({}) == 0);
        batch.unsubscribe(0);
        constexpr std::size_t count = 256;
        std::vector<MeasurementEngine::CallbackToken> tokens(count);
        std::vector<int> persistent(count), once(count);
        int replacement = 0;
        for (std::size_t i = 0; i < count; ++i) {
            batch.subscribe([&, i](const MeasurementSample& item) {
                ++persistent[i];
                assert(item.sequence == static_cast<std::uint64_t>(persistent[i]));
            });
        }
        auto resource = std::make_shared<int>(42);
        std::weak_ptr<int> observed = resource;
        for (std::size_t i = 0; i < count; ++i) {
            tokens[i] = batch.subscribe([&, i, resource](const MeasurementSample& item) {
                assert(item.sequence == 1 && *resource == 42);
                ++once[i];
                if (i == 0) assert(batch.ingest(concurrentInput).sequence == 2);
                batch.unsubscribe(tokens[i]);
                if (i == count - 1) {
                    const auto next = batch.subscribe([&](const MeasurementSample& sample) {
                        assert(sample.sequence == 3);
                        ++replacement;
                    });
                    assert(next > tokens.back());
                    throw std::runtime_error("retired subscriber");
                }
            });
            assert(tokens[i] != 0 && (i == 0 || tokens[i] > tokens[i - 1]));
        }
        resource.reset();
        assert(batch.ingest(concurrentInput).sequence == 1);
        assert(observed.expired() && replacement == 0);
        for (auto stale : tokens) batch.unsubscribe(stale);
        assert(batch.ingest(concurrentInput).sequence == 3);
        assert(batch.subscriberFailureCount() == 1 && replacement == 1);
        for (std::size_t i = 0; i < count; ++i)
            assert(once[i] == 1 && persistent[i] == 3);
    }

    // BF-032: self-removal must finish and prevent future admission.
    MeasurementEngine selfEngine;
    MeasurementEngine::CallbackToken selfToken = 0;
    int selfCalls = 0;
    selfToken = selfEngine.subscribe([&](const MeasurementSample&) {
        ++selfCalls;
        selfEngine.unsubscribe(selfToken);
    });
    auto selfResult = std::async(std::launch::async, [&] {
        selfEngine.ingest(concurrentInput);
        selfEngine.ingest(concurrentInput);
    });
    if (selfResult.wait_for(std::chrono::seconds(2)) != std::future_status::ready)
        std::abort();
    selfResult.get();
    if (selfCalls != 1) std::abort();

    // BF-032: external removal must still find a self-removed callback
    // until its admitted invocation has actually returned.
    MeasurementEngine mixedEngine;
    MeasurementEngine::CallbackToken mixedToken = 0;
    std::promise<void> selfRemoved;
    auto selfRemovedFuture = selfRemoved.get_future();
    std::promise<void> releaseMixed;
    auto releaseMixedFuture = releaseMixed.get_future();
    std::atomic<int> mixedCalls{0};
    mixedToken = mixedEngine.subscribe([&](const MeasurementSample&) {
        ++mixedCalls;
        mixedEngine.unsubscribe(mixedToken);
        selfRemoved.set_value();
        releaseMixedFuture.wait();
    });
    auto mixedProducer = std::async(std::launch::async, [&] {
        mixedEngine.ingest(concurrentInput);
    });
    if (selfRemovedFuture.wait_for(std::chrono::seconds(2)) != std::future_status::ready)
        std::abort();
    std::promise<void> removerStarted;
    auto removerStartedFuture = removerStarted.get_future();
    auto mixedRemover = std::async(std::launch::async, [&] {
        removerStarted.set_value();
        mixedEngine.unsubscribe(mixedToken);
    });
    if (removerStartedFuture.wait_for(std::chrono::seconds(2)) != std::future_status::ready)
        std::abort();
    const bool returnedEarly = mixedRemover.wait_for(std::chrono::milliseconds(100))
        == std::future_status::ready;
    mixedEngine.ingest(concurrentInput);
    releaseMixed.set_value();
    if (mixedProducer.wait_for(std::chrono::seconds(2)) != std::future_status::ready ||
        mixedRemover.wait_for(std::chrono::seconds(2)) != std::future_status::ready)
        std::abort();
    mixedProducer.get();
    mixedRemover.get();
    mixedEngine.unsubscribe(mixedToken);
    mixedEngine.ingest(concurrentInput);
    if (returnedEarly || mixedCalls.load() != 1) std::abort();

    // BF-032: callbacks on distinct engines may still execute concurrently.
    // They must not deadlock if each deactivates the other subscription.
    MeasurementEngine firstEngine, secondEngine;
    MeasurementEngine::CallbackToken firstToken = 0, secondToken = 0;
    std::promise<void> firstEntered, secondEntered;
    auto firstEnteredFuture = firstEntered.get_future();
    auto secondEnteredFuture = secondEntered.get_future();
    std::atomic<int> firstCalls{0}, secondCalls{0};
    firstToken = firstEngine.subscribe([&](const MeasurementSample&) {
        ++firstCalls;
        firstEntered.set_value();
        if (secondEnteredFuture.wait_for(std::chrono::seconds(2)) != std::future_status::ready)
            std::abort();
        secondEngine.unsubscribe(secondToken);
    });
    secondToken = secondEngine.subscribe([&](const MeasurementSample&) {
        ++secondCalls;
        secondEntered.set_value();
        if (firstEnteredFuture.wait_for(std::chrono::seconds(2)) != std::future_status::ready)
            std::abort();
        firstEngine.unsubscribe(firstToken);
    });
    auto firstProducer = std::async(std::launch::async, [&] {
        firstEngine.ingest(concurrentInput);
    });
    auto secondProducer = std::async(std::launch::async, [&] {
        secondEngine.ingest(concurrentInput);
    });
    if (firstProducer.wait_for(std::chrono::seconds(2)) != std::future_status::ready ||
        secondProducer.wait_for(std::chrono::seconds(2)) != std::future_status::ready)
        std::abort();
    firstProducer.get();
    secondProducer.get();
    firstEngine.unsubscribe(firstToken);
    secondEngine.unsubscribe(secondToken);
    firstEngine.ingest(concurrentInput);
    secondEngine.ingest(concurrentInput);
    if (firstCalls.load() != 1 || secondCalls.load() != 1) std::abort();

    // BF-033: a slow subscriber must not observe sequence 2 before
    // sequence 1 completes. Producers still commit independently of callbacks.
    MeasurementEngine orderedEngine;
    std::promise<void> orderedEntered, orderedRelease, orderedSecond;
    auto enteredFuture = orderedEntered.get_future();
    auto releaseFuture = orderedRelease.get_future();
    auto secondFuture = orderedSecond.get_future();
    std::mutex observedMutex;
    std::vector<std::uint64_t> observed;
    const auto orderedToken = orderedEngine.subscribe([&](const MeasurementSample& sample) {
        if (sample.sequence == 1) {
            orderedEntered.set_value();
            if (releaseFuture.wait_for(std::chrono::seconds(3)) != std::future_status::ready)
                std::abort();
        }
        {
            std::lock_guard<std::mutex> lock(observedMutex);
            observed.push_back(sample.sequence);
        }
        if (sample.sequence == 2) orderedSecond.set_value();
    });
    auto orderedFirstProducer = std::async(std::launch::async, [&] {
        return orderedEngine.ingest(concurrentInput);
    });
    if (enteredFuture.wait_for(std::chrono::seconds(2)) != std::future_status::ready)
        std::abort();
    auto orderedSecondProducer = std::async(std::launch::async, [&] {
        return orderedEngine.ingest(concurrentInput);
    });
    const auto commitDeadline = std::chrono::steady_clock::now() + std::chrono::seconds(1);
    while (orderedEngine.history().size() != 2 &&
           std::chrono::steady_clock::now() < commitDeadline)
        std::this_thread::yield();
    const bool secondCommitted = orderedEngine.history().size() == 2;
    const bool overtook = secondFuture.wait_for(std::chrono::milliseconds(100))
        == std::future_status::ready;
    orderedRelease.set_value();
    if (orderedFirstProducer.wait_for(std::chrono::seconds(2)) != std::future_status::ready ||
        orderedSecondProducer.wait_for(std::chrono::seconds(2)) != std::future_status::ready ||
        secondFuture.wait_for(std::chrono::seconds(2)) != std::future_status::ready)
        std::abort();
    const auto firstSample = orderedFirstProducer.get();
    const auto secondSample = orderedSecondProducer.get();
    orderedEngine.unsubscribe(orderedToken);
    if (!secondCommitted || overtook || firstSample.sequence != 1 ||
        secondSample.sequence != 2 || observed != std::vector<std::uint64_t>{1, 2}) {
        std::cerr << "BF-033: callback publication overtook committed sample order\n";
        return 1;
    }

    // BF-033: reentrant ingest queues behind the current publication.
    MeasurementEngine recursiveEngine;
    std::vector<std::uint64_t> recursiveOrder;
    recursiveEngine.subscribe([&](const MeasurementSample& sample) {
        if (sample.sequence == 1) {
            if (recursiveEngine.ingest(concurrentInput).sequence != 2) std::abort();
        }
        recursiveOrder.push_back(sample.sequence);
    });
    recursiveEngine.ingest(concurrentInput);
    if (recursiveOrder != std::vector<std::uint64_t>{1, 2}) std::abort();

    // A full publication queue fails before the persistence hook and does
    // not consume a sequence. The dispatch owner can drain it without waiting
    // for a producer that might itself be executing inside a callback.
    MeasurementEngineConfig boundedConfig;
    boundedConfig.publicationCapacity = 1;
    MeasurementEngine boundedEngine(boundedConfig);
    std::vector<std::uint64_t> boundedOrder;
    int boundedCommits = 0;
    boundedEngine.setCommitHook([&](const MeasurementSample&) { ++boundedCommits; return true; });
    boundedEngine.subscribe([&](const MeasurementSample& sample) {
        if (sample.sequence == 1) {
            if (boundedEngine.ingest(concurrentInput).sequence != 2) std::abort();
            MeasurementSample rejected;
            if (boundedEngine.ingest(concurrentInput, rejected) || rejected.sequence != 0 ||
                boundedCommits != 2) std::abort();
        }
        boundedOrder.push_back(sample.sequence);
    });
    boundedEngine.ingest(concurrentInput);
    if (boundedEngine.ingest(concurrentInput).sequence != 3 ||
        boundedOrder != std::vector<std::uint64_t>{1, 2, 3} || boundedCommits != 3)
        std::abort();

    const auto boundedRejections = boundedEngine.ingressRejectionCounts();
    if (boundedRejections.publicationFull != 1 ||
        boundedRejections.sequenceExhausted != 0 ||
        boundedRejections.commitRejected != 0) std::abort();

    // A recovered journal resumes sequence assignment without reusing old IDs.
    MeasurementEngineConfig recoveredConfig;
    recoveredConfig.initialSequence = 301;
    MeasurementEngine recoveredEngine(recoveredConfig);
    const auto recoveredSample = recoveredEngine.ingest(concurrentInput);
    assert(recoveredSample.sequence == 301);

    // The JSON/API sequence domain is signed 64-bit; exhaustion must fail closed.
    MeasurementEngineConfig finalSequenceConfig;
    finalSequenceConfig.initialSequence =
        static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
    MeasurementEngine finalSequenceEngine(finalSequenceConfig);
    const auto finalSequenceSample = finalSequenceEngine.ingest(concurrentInput);
    assert(finalSequenceSample.sequence ==
           static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()));
    MeasurementSample exhaustedOutput;
    assert(!finalSequenceEngine.ingest(concurrentInput, exhaustedOutput));
    assert(exhaustedOutput.sequence == 0);
    assert(finalSequenceEngine.history().size() == 1);
    const auto exhausted = finalSequenceEngine.ingressRejectionCounts();
    if (exhausted.publicationFull != 0 || exhausted.sequenceExhausted != 1 ||
        exhausted.commitRejected != 0) std::abort();

    bool invalidInitialSequenceRejected = false;
    try {
        MeasurementEngineConfig invalidConfig;
        invalidConfig.initialSequence = 0;
        MeasurementEngine invalidEngine(invalidConfig);
    } catch (const std::invalid_argument&) {
        invalidInitialSequenceRejected = true;
    }
    assert(invalidInitialSequenceRejected);

    // The writer holds the ingest gate. A recursive call must fail before
    // locking, while an independent engine remains usable on this thread.
    {
        MeasurementEngine outer, inner;
        int outerCalls = 0;
        int innerCalls = 0;
        int publications = 0;
        outer.subscribe([&](const MeasurementSample&) { ++publications; });
        inner.setCommitHook([&](const MeasurementSample&) {
            ++innerCalls;
            assert(outer.ingest(concurrentInput).sequence == 0);
            bool refused = false;
            try {
                outer.setCommitHook({});
            } catch (const std::logic_error&) {
                refused = true;
            }
            assert(refused);
            return true;
        });
        outer.setCommitHook([&](const MeasurementSample& item) {
            ++outerCalls;
            MeasurementSample stale = item;
            assert(!outer.ingest(concurrentInput, stale));
            assert(!stale.isValid() && stale.sequence == 0 && stale.source.empty());
            assert(inner.ingest(concurrentInput).sequence == item.sequence);
            // Returning from inner must restore the outer guard.
            assert(outer.ingest(concurrentInput).sequence == 0);
            return true;
        });
        auto exercise = std::async(std::launch::async, [&] {
            assert(outer.ingest(concurrentInput).sequence == 1);
            assert(outer.ingest(concurrentInput).sequence == 2);
            assert(outerCalls == 2 && innerCalls == 2 && publications == 2);
            assert(outer.history().size() == 2 && inner.history().size() == 2);
            assert(outer.ingressRejectionCounts().commitRejected == 6);
            assert(inner.ingressRejectionCounts().commitRejected == 0);

            // Uncaught self-replacement rejects the commit. Unwinding
            // restores the guard so normal replacement and retry work.
            outer.setCommitHook([&](const MeasurementSample&) {
                outer.setCommitHook({});
                return true;
            });
            assert(outer.ingest(concurrentInput).sequence == 0);
            assert(outer.ingressRejectionCounts().commitRejected == 7);
            assert(outer.history().size() == 2 && publications == 2);
            outer.setCommitHook({});
            assert(outer.ingest(concurrentInput).sequence == 3);
            assert(publications == 3);
        });
        if (exercise.wait_for(std::chrono::seconds(3)) != std::future_status::ready) {
            std::cerr << "Recursive commit did not return within three seconds\n";
            std::abort();
        }
        exercise.get();
    }

    // Stateful writers must keep their retry state across rejection and
    // exceptions. A failed attempt may not consume the candidate sequence.
    {
        MeasurementEngine retries;
        std::vector<std::uint64_t> delivered;
        retries.subscribe([&](const MeasurementSample& item) { delivered.push_back(item.sequence); });
        retries.setCommitHook([attempt = 0](const MeasurementSample& item) mutable {
            ++attempt;
            if (attempt == 1) return false;
            if (attempt == 2) throw std::runtime_error("synthetic retry");
            return item.sequence == static_cast<std::uint64_t>(attempt - 2);
        });
        MeasurementSample result;
        for (int i = 0; i < 2; ++i) {
            assert(!retries.ingest(concurrentInput, result));
            assert(result.sequence == 0 && !result.isValid());
            assert(retries.history().empty() && delivered.empty());
        }
        assert(retries.ingest(concurrentInput, result) && result.sequence == 1);
        assert(retries.ingest(concurrentInput, result) && result.sequence == 2);
        assert(retries.ingressRejectionCounts().commitRejected == 2);
        assert((delivered == std::vector<std::uint64_t>{1, 2}));
        assert(retries.history().size() == 2);
    }

    // Copying the registered writer can allocate or throw before the
    // persistence call. Only registration may copy the target.
    {
        struct Writer {
            bool& registered;
            explicit Writer(bool& ready) : registered(ready) {}
            Writer(const Writer& other) : registered(other.registered) {
                if (registered) throw std::runtime_error("writer copied during ingest");
            }
            bool operator()(const MeasurementSample&) const { return true; }
        };
        bool registered = false;
        MeasurementEngine direct;
        direct.setCommitHook(Writer{registered});
        registered = true;
        for (std::uint64_t sequence = 1; sequence <= 64; ++sequence)
            assert(direct.ingest(concurrentInput).sequence == sequence);
        direct.setCommitHook({});
        assert(direct.history().size() == 64);
    }

    // A retired writer may own resources whose finalizer reads the engine.
    // Destroy the previous target outside both engine locks.
    {
        MeasurementEngine retirement;
        bool released = false;
        auto resource = std::shared_ptr<int>(new int(0), [&](int* value) {
            delete value;
            released = retirement.history().size() == 1;
        });
        retirement.setCommitHook([resource](const MeasurementSample&) { return true; });
        resource.reset();
        assert(retirement.ingest(concurrentInput).sequence == 1);
        assert(!released);
        auto replace = std::async(std::launch::async, [&] {
            retirement.setCommitHook([](const MeasurementSample&) { return false; });
        });
        if (replace.wait_for(std::chrono::seconds(3)) != std::future_status::ready) std::abort();
        replace.get();
        assert(released);
        assert(retirement.ingest(concurrentInput).sequence == 0);
        retirement.setCommitHook({});
        assert(retirement.ingest(concurrentInput).sequence == 2);
    }

    // Persistence is a pre-publication gate: failed commits consume no sequence,
    // enter no in-memory history and are never delivered to subscribers.
    MeasurementEngine commitEngine;
    int commitPublications = 0;
    commitEngine.subscribe([&](const MeasurementSample&) { ++commitPublications; });
    bool allowCommit = false;
    commitEngine.setCommitHook([&](const MeasurementSample& candidate) {
        assert(candidate.sequence == 1);
        return allowCommit;
    });
    MeasurementSample committedSample;
    assert(!commitEngine.ingest(concurrentInput, committedSample));
    assert(committedSample.sequence == 0);
    assert(commitEngine.history().empty());
    assert(commitPublications == 0);
    auto rejectedCounts = commitEngine.ingressRejectionCounts();
    if (rejectedCounts.publicationFull != 0 || rejectedCounts.sequenceExhausted != 0 ||
        rejectedCounts.commitRejected != 1) std::abort();
    allowCommit = true;
    assert(commitEngine.ingest(concurrentInput, committedSample));
    assert(committedSample.sequence == 1);
    assert(commitEngine.history().size() == 1);
    assert(commitPublications == 1);
    commitEngine.setCommitHook([](const MeasurementSample&) -> bool {
        throw std::runtime_error("synthetic commit failure");
    });
    if (commitEngine.ingest(concurrentInput, committedSample) ||
        commitEngine.ingressRejectionCounts().commitRejected != 2) std::abort();
    commitEngine.setCommitHook({});
    auto invalidInput = concurrentInput;
    invalidInput.sensorValid = false;
    // A committed rejected-quality sample is not a failed admission.
    if (!commitEngine.ingest(invalidInput, committedSample) ||
        committedSample.isValid() || committedSample.sequence != 2 ||
        commitEngine.ingressRejectionCounts().commitRejected != 2 ||
        commitPublications != 2) std::abort();

    // A slow persistence hook must not hold the state mutex: readers can
    // inspect the committed history while the producer is waiting on storage.
    MeasurementEngine lockIsolationEngine;
    std::mutex hookMutex;
    std::condition_variable hookEnteredCondition;
    std::condition_variable releaseHookCondition;
    std::condition_variable readerFinishedCondition;
    bool hookEntered = false;
    bool releaseHook = false;
    bool readerFinished = false;
    lockIsolationEngine.setCommitHook([&](const MeasurementSample& candidate) {
        assert(candidate.sequence == 1);
        assert(lockIsolationEngine.history().empty());
        std::unique_lock<std::mutex> lock(hookMutex);
        hookEntered = true;
        hookEnteredCondition.notify_one();
        releaseHookCondition.wait(lock, [&] { return releaseHook; });
        return true;
    });

    MeasurementSample isolatedSample;
    std::thread slowProducer([&] {
        assert(lockIsolationEngine.ingest(concurrentInput, isolatedSample));
    });
    {
        std::unique_lock<std::mutex> lock(hookMutex);
        hookEnteredCondition.wait(lock, [&] { return hookEntered; });
    }

    std::thread historyReader([&] {
        (void)lockIsolationEngine.history();
        {
            std::lock_guard<std::mutex> lock(hookMutex);
            readerFinished = true;
        }
        readerFinishedCondition.notify_one();
    });
    bool readerWasUnblocked = false;
    {
        std::unique_lock<std::mutex> lock(hookMutex);
        readerWasUnblocked = readerFinishedCondition.wait_for(
            lock, std::chrono::milliseconds(500), [&] { return readerFinished; });
        releaseHook = true;
    }
    releaseHookCondition.notify_one();
    slowProducer.join();
    historyReader.join();
    assert(readerWasUnblocked);
    assert(isolatedSample.sequence == 1);
    assert(lockIsolationEngine.history().size() == 1);


    // Clearing/replacing a commit hook is a lifecycle barrier: it must wait
    // for a hook already captured by an ingest producer to finish.
    MeasurementEngine hookBarrierEngine;
    std::mutex barrierMutex;
    std::condition_variable barrierEnteredCondition;
    std::condition_variable barrierReleaseCondition;
    bool barrierEntered = false;
    bool barrierRelease = false;
    std::atomic<bool> hookReplacementReturned{false};
    hookBarrierEngine.setCommitHook([&](const MeasurementSample&) {
        std::unique_lock<std::mutex> lock(barrierMutex);
        barrierEntered = true;
        barrierEnteredCondition.notify_one();
        barrierReleaseCondition.wait(lock, [&] { return barrierRelease; });
        return true;
    });
    std::thread barrierProducer([&] { hookBarrierEngine.ingest(concurrentInput); });
    {
        std::unique_lock<std::mutex> lock(barrierMutex);
        barrierEnteredCondition.wait(lock, [&] { return barrierEntered; });
    }
    std::thread hookReplacer([&] {
        hookBarrierEngine.setCommitHook({});
        hookReplacementReturned.store(true, std::memory_order_release);
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(25));
    assert(!hookReplacementReturned.load(std::memory_order_acquire));
    {
        std::lock_guard<std::mutex> lock(barrierMutex);
        barrierRelease = true;
    }
    barrierReleaseCondition.notify_one();
    barrierProducer.join();
    hookReplacer.join();
    assert(hookReplacementReturned.load(std::memory_order_acquire));
    assert(hookBarrierEngine.history().size() == 1);

    return 0;
}
