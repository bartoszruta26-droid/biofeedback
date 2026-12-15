#include "application/MeasurementService.hpp"

#include <atomic>
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <memory>

using namespace biofeedback;

int main() {
    auto engine = std::make_shared<measurement::MeasurementEngine>();
    application::MeasurementService service(engine);

    measurement::MeasurementInput input;
    input.deviceTimestampMs = 42;
    input.hasTimestamp = true;
    input.rawValue = 125;
    input.value = 1.25;
    input.sensorValid = true;
    input.unit = "N";
    input.source = "service-regression";

    measurement::MeasurementSample output;
    assert(!service.isRunning());
    assert(!service.ingest(input, output));
    assert(service.history().empty());

    std::atomic<int> callbacks{0};
    const auto token = service.subscribe([&callbacks](const measurement::MeasurementSample&) {
        callbacks.fetch_add(1, std::memory_order_relaxed);
    });
    assert(token != 0);

    service.start();
    assert(service.isRunning());
    assert(service.ingest(input, output));
    assert(output.isValid());
    assert(output.sequence == 1);
    assert(callbacks.load() == 1);
    assert(service.history().size() == 1);

    input.unit = "unsupported";
    assert(service.ingest(input, output));
    assert(!output.isValid());
    assert(output.quality == measurement::Quality::InvalidUnit);
    assert(callbacks.load() == 2);
    assert(service.history().size() == 2);

    service.stop();
    assert(!service.isRunning());
    assert(!service.ingest(input, output));
    assert(service.history().size() == 2);
    assert(output.sequence == 0 && !output.isValid());
    service.start();
    service.setCommitHook([](const measurement::MeasurementSample&) { return false; });
    assert(!service.ingest(input, output));
    assert(service.ingressRejectionCounts().commitRejected == 1);
    service.setCommitHook({});
    service.stop();
    assert(service.ingressRejectionCounts().publicationFull == 0);
    assert(service.ingressRejectionCounts().sequenceExhausted == 0);

    // Repeated start/stop must not duplicate subscriptions, reset history,
    // or admit samples while stopped. This is a sequential lifecycle test,
    // not a claim about a concurrent stop barrier.
    service.stop();
    service.stop();
    assert(!service.isRunning());
    assert(!service.ingest(input, output));
    assert(service.history().size() == 2);
    assert(callbacks.load() == 2);
    assert(output.sequence == 0 && !output.isValid());

    service.start();
    service.start();
    assert(service.isRunning());
    input.unit = "N";
    input.deviceTimestampMs = 43;
    assert(service.ingest(input, output) && output.isValid());
    assert(service.history().size() == 3);
    assert(callbacks.load() == 3);
    service.stop();
    service.stop();
    assert(!service.ingest(input, output));
    assert(service.history().size() == 3 && callbacks.load() == 3);
    service.start();
    input.deviceTimestampMs = 44;
    assert(service.ingest(input, output) && output.isValid());
    assert(service.history().size() == 4 && callbacks.load() == 4);
    service.stop();
    assert(service.ingressRejectionCounts().commitRejected == 1);

    service.unsubscribe(token);
    service.unsubscribe(token);
    service.clearHistory();
    assert(service.history().empty());

    // Clearing retained history and removing a subscription are independent
    // from starting the service again. Only the new subscriber receives data.
    int freshCallbacks = 0;
    const auto freshToken = service.subscribe([&](const measurement::MeasurementSample&) {
        ++freshCallbacks;
    });
    assert(freshToken != 0 && freshToken != token);
    service.start();
    input.deviceTimestampMs = 45;
    assert(service.ingest(input, output) && output.isValid());
    assert(service.history().size() == 1);
    assert(callbacks.load() == 4 && freshCallbacks == 1);
    service.clearHistory();
    assert(service.isRunning() && service.history().empty());
    input.deviceTimestampMs = 46;
    assert(service.ingest(input, output) && output.isValid());
    assert(service.history().size() == 1);
    assert(callbacks.load() == 4 && freshCallbacks == 2);
    service.unsubscribe(freshToken);
    service.stop();
    return 0;
}
