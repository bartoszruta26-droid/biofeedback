#include "application/AcquisitionService.hpp"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>
#include <string>
#include <future>
#include <cstdlib>

int main() {
    using namespace biofeedback;
    auto engine = std::make_shared<measurement::MeasurementEngine>();
    auto measurementService = std::make_shared<application::MeasurementService>(engine);
    application::AcquisitionService acquisition(measurementService);

    // BF-RPI-C22: release two synthetic session starts from one barrier.
    {
        application::AcquisitionSession first{"race-a", "fixture-a", "fixture-device", "fixture", false};
        application::AcquisitionSession second{"race-b", "fixture-b", "fixture-device", "fixture", false};
        std::promise<void> firstReady, secondReady, start;
        auto firstReadyFuture = firstReady.get_future();
        auto secondReadyFuture = secondReady.get_future();
        auto gate = start.get_future().share();
        std::string firstError, secondError;
        auto a = std::async(std::launch::async, [&] {
            firstReady.set_value();
            gate.wait();
            return acquisition.startSession(first, firstError);
        });
        auto b = std::async(std::launch::async, [&] {
            secondReady.set_value();
            gate.wait();
            return acquisition.startSession(second, secondError);
        });
        using namespace std::chrono_literals;
        if (firstReadyFuture.wait_for(3s) != std::future_status::ready ||
            secondReadyFuture.wait_for(3s) != std::future_status::ready) std::abort();
        start.set_value();
        if (a.wait_for(3s) != std::future_status::ready ||
            b.wait_for(3s) != std::future_status::ready) std::abort();
        const bool firstWon = a.get();
        const bool secondWon = b.get();
        assert(firstWon != secondWon);
        assert((firstWon ? firstError : secondError).empty());
        assert((firstWon ? secondError : firstError) == "ACQUISITION_ALREADY_ACTIVE");
        application::AcquisitionSession active;
        assert(acquisition.activeSession(active));
        assert(active.id == (firstWon ? first.id : second.id));
        assert(measurementService->isRunning());
        std::string stopError;
        assert(acquisition.stopSession(active.id, stopError));
        assert(!acquisition.activeSession(active) && !measurementService->isRunning());
    }

    std::string error;
    application::AcquisitionSession invalid;
    assert(!acquisition.startSession(invalid, error));
    assert(error == "INVALID_SESSION");

    application::AcquisitionSession session;
    session.id = "session-1";
    session.patientId = "patient-1";
    session.deviceId = "hx711-1";
    session.protocolId = "strength-test";
    assert(acquisition.startSession(session, error));
    assert(error.empty());
    assert(measurementService->isRunning());

    application::AcquisitionSession active;
    assert(acquisition.activeSession(active));
    assert(active.id == "session-1");
    assert(active.patientId == "patient-1");

    application::AcquisitionSession competing = session;
    competing.id = "session-2";
    assert(!acquisition.startSession(competing, error));
    assert(error == "ACQUISITION_ALREADY_ACTIVE");

    measurement::MeasurementInput input;
    input.hasTimestamp = true;
    input.deviceTimestampMs = 10;
    input.rawValue = 120;
    input.value = 12.0;
    input.sensorValid = true;
    input.unit = "N";
    input.source = "hx711-1";
    measurement::MeasurementSample sample;
    assert(!acquisition.ingest("other-device", input, sample));
    assert(acquisition.ingest("hx711-1", input, sample));
    assert(sample.isValid());
    assert(!acquisition.ingest("other-device", input, sample));
    assert(sample.sequence == 0 && !sample.isValid());

    assert(!acquisition.stopSession("wrong-session", error));
    assert(error == "ACTIVE_SESSION_NOT_FOUND");

    // stopSession must wait for an ingest already admitted to the pipeline.
    std::mutex callbackMutex;
    std::condition_variable callbackCondition;
    bool callbackEntered = false;
    bool releaseCallback = false;
    measurementService->subscribe([&](const measurement::MeasurementSample&) {
        std::unique_lock<std::mutex> lock(callbackMutex);
        callbackEntered = true;
        callbackCondition.notify_all();
        callbackCondition.wait(lock, [&]() { return releaseCallback; });
    });
    std::thread ingestThread([&]() {
        measurement::MeasurementSample concurrentSample;
        assert(acquisition.ingest("hx711-1", input, concurrentSample));
    });
    {
        std::unique_lock<std::mutex> lock(callbackMutex);
        callbackCondition.wait(lock, [&]() { return callbackEntered; });
    }
    std::atomic<bool> stopReturned{false};
    std::thread stopThread([&]() {
        std::string stopError;
        assert(acquisition.stopSession("session-1", stopError));
        stopReturned.store(true, std::memory_order_release);
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    assert(!stopReturned.load(std::memory_order_acquire));
    {
        std::lock_guard<std::mutex> lock(callbackMutex);
        releaseCallback = true;
    }
    callbackCondition.notify_all();
    ingestThread.join();
    stopThread.join();
    assert(stopReturned.load(std::memory_order_acquire));

    assert(acquisition.startSession(competing, error)); // session can be restarted after stop

    // A subscriber runs inside ingest on the dispatch owner. Attempting to
    // synchronously stop its own acquisition must fail, not wait on itself.
    bool stopAttempted = false;
    const auto reentrantToken = measurementService->subscribe(
        [&](const measurement::MeasurementSample&) {
            std::string nestedError;
            if (acquisition.stopSession("session-2", nestedError) ||
                nestedError != "ACQUISITION_STOP_FROM_INGEST") std::abort();
            stopAttempted = true;
        });
    auto reentrant = std::async(std::launch::async, [&] {
        measurement::MeasurementSample next;
        return acquisition.ingest("hx711-1", input, next);
    });
    if (reentrant.wait_for(std::chrono::seconds(3)) != std::future_status::ready ||
        !reentrant.get() || !stopAttempted) std::abort();
    measurementService->unsubscribe(reentrantToken);
    assert(acquisition.activeSession(active) && active.id == "session-2");
    assert(acquisition.stopSession("session-2", error));
    assert(!measurementService->isRunning());
    assert(!acquisition.activeSession(active));
    assert(!acquisition.ingest("hx711-1", input, sample));
    return 0;
}
