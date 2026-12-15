#include <stdexcept>
#include "application/AcquisitionService.hpp"

#include <utility>

namespace biofeedback::application {
namespace {
// A synchronous stop from an ingest callback would wait for that very
// invocation to return. Reject even cross-service stops in this context:
// callbacks on two services could otherwise wait for each other.
thread_local bool insideAcquisitionIngest = false;
class IngestContext final {
public:
    IngestContext() : previous(insideAcquisitionIngest) { insideAcquisitionIngest = true; }
    ~IngestContext() { insideAcquisitionIngest = previous; }
private:
    bool previous;
};
} // namespace

AcquisitionService::AcquisitionService(std::shared_ptr<MeasurementService> measurements)
    : m_measurements(std::move(measurements)) {
    if (!m_measurements) {
        throw std::invalid_argument("AcquisitionService requires MeasurementService");
    }
}

bool AcquisitionService::startSession(AcquisitionSession session, std::string& error) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (session.id.empty() || session.patientId.empty() || session.deviceId.empty()) {
        error = "INVALID_SESSION";
        return false;
    }
    if (m_session.active || m_stopping) {
        error = "ACQUISITION_ALREADY_ACTIVE";
        return false;
    }
    session.active = true;
    m_session = std::move(session);
    m_measurements->clearHistory();
    m_measurements->start();
    error.clear();
    return true;
}

bool AcquisitionService::stopSession(const std::string& sessionId, std::string& error) {
    if (insideAcquisitionIngest) {
        error = "ACQUISITION_STOP_FROM_INGEST";
        return false;
    }
    std::unique_lock<std::mutex> lock(m_mutex);
    if (!m_session.active || sessionId.empty() || m_session.id != sessionId || m_stopping) {
        error = "ACTIVE_SESSION_NOT_FOUND";
        return false;
    }
    // Close the ingest gate first, then drain callbacks already admitted. This
    // prevents a sample from being accepted after stopSession() has returned.
    m_stopping = true;
    m_session = AcquisitionSession{};
    m_ingestIdle.wait(lock, [this]() { return m_inFlightIngests == 0; });
    m_measurements->stop();
    m_stopping = false;
    error.clear();
    return true;
}

bool AcquisitionService::ingest(const std::string& deviceId,
                                const measurement::MeasurementInput& input,
                                measurement::MeasurementSample& output) {
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (!m_session.active || m_stopping || deviceId.empty() || deviceId != m_session.deviceId) {
            output = measurement::MeasurementSample{};
            return false;
        }
        ++m_inFlightIngests;
    }

    IngestContext context;
    bool accepted;
    try {
        accepted = m_measurements->ingest(input, output);
    } catch (...) {
        // Preserve the original exception; a failed invocation must not
        // strand the session's drain counter.
        finishIngest();
        throw;
    }
    finishIngest();
    return accepted;
}

void AcquisitionService::finishIngest() {
    std::lock_guard<std::mutex> lock(m_mutex);
    --m_inFlightIngests;
    if (m_inFlightIngests == 0) m_ingestIdle.notify_all();
}

bool AcquisitionService::activeSession(AcquisitionSession& output) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_session.active) {
        output = AcquisitionSession{};
        return false;
    }
    output = m_session;
    return true;
}

std::shared_ptr<MeasurementService> AcquisitionService::measurementService() const noexcept {
    return m_measurements;
}

} // namespace biofeedback::application
