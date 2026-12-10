#include "tab/MeasurementJson.hpp"
#include <QJsonDocument>
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>

int main()
{
    using tab::measurementjson::validSession;
    const auto fixture = [](const char* json) {
        return QJsonDocument::fromJson(json).object();
    };
    const auto good = fixture(R"({"sessionId":"synthetic","patientId":"test","samples":[{"value":0,"elapsedTimeSeconds":0,"unit":"N"}],"series":[{"seriesNumber":1,"repetitions":[{"repNumber":1,"peakForce":0}]}]})");
    assert(validSession(good));
    const auto legacy = fixture(R"({"sessionId":"old","patientId":"test","series":[{"seriesNumber":2,"repetitions":[{"repNumber":8,"peakForce":0}]}]})");
    assert(validSession(legacy));
    for (const char* json : {
        R"({"sessionId":"x","patientId":"test","series":[]})",
        R"({"sessionId":"x","patientId":"test","series":{}})",
        R"({"sessionId":"x","patientId":"test","samples":[{"elapsedTimeSeconds":0,"unit":"N"}],"series":[]})",
        R"({"sessionId":"x","patientId":"test","samples":[{"value":"12","elapsedTimeSeconds":0,"unit":"N"}],"series":[]})",
        R"({"sessionId":"x","patientId":"test","samples":[{"value":12,"elapsedTimeSeconds":-1,"unit":"N"}],"series":[]})",
        R"({"sessionId":"x","patientId":"test","samples":[{"value":12,"elapsedTimeSeconds":0,"unit":"unknown"}],"series":[]})",
        R"({"sessionId":"x","patientId":"test","series":[{"seriesNumber":1.5,"repetitions":[]}]})",
        R"({"sessionId":"x","patientId":"test","series":[{"seriesNumber":1,"repetitions":[]},{"seriesNumber":1,"repetitions":[]}]})",
        R"({"sessionId":"x","patientId":"test","series":[{"seriesNumber":1,"repetitions":[{"repNumber":1,"peakForce":1},{"repNumber":1,"peakForce":2}]}]})",
        R"({"sessionId":"x","patientId":"test","series":[{"seriesNumber":1,"repetitions":[{"repNumber":9,"peakForce":1}]}]})",
        R"({"sessionId":"x","patientId":"test","series":[{"seriesNumber":1,"repetitions":[{"repNumber":1,"peakForce":null}]}]})"
    }) assert(!validSession(fixture(json)));
}
