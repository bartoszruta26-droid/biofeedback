#include "tab/MeasurementJson.hpp"
#include "tab/MeasurementView.hpp"
#include <QVector>
#include <QString>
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

    // UTF-8 JSON bytes can be persisted directly, without a QString round-trip.
    QJsonObject unicodeFixture = good;
    unicodeFixture.insert(QStringLiteral("sessionId"), QStringLiteral("Zażółć — 測定"));
    const QByteArray payload = QJsonDocument(unicodeFixture).toJson(QJsonDocument::Indented);
    assert(payload == QString::fromUtf8(payload).toUtf8());
    assert(QJsonDocument::fromJson(payload).object() == unicodeFixture);
    assert(validSession(QJsonDocument::fromJson(payload).object()));

    // Compare the bounded presentation window to the original full scan.
    struct Sample { QString unit; };
    using tab::measurementview::visibleSuffixStart;
    QVector<Sample> samples;
    assert(visibleSuffixStart(samples, 10000) == 0);
    samples.append(Sample{QStringLiteral("N")});
    assert(visibleSuffixStart(samples, 0) == 1);
    assert(visibleSuffixStart(samples, 10000) == 0);
    samples.resize(20001);
    for (auto& sample : samples) sample.unit = QStringLiteral("N");
    for (int boundary : {0, 100, 9999, 10000, 10001, 19999}) {
        for (auto& sample : samples) sample.unit = QStringLiteral("N");
        samples[boundary].unit = QStringLiteral("count");
        const auto snapshot = samples;
        int original = samples.size() - 1;
        while (original > 0 && snapshot.at(original - 1).unit == snapshot.constLast().unit)
            --original;
        const int expected = std::max(original, samples.size() - 10000);
        const auto* buffer = snapshot.constData();
        assert(visibleSuffixStart(samples, 10000) == expected);
        assert(samples.constData() == buffer); // no implicit-sharing detach
        assert(std::max(expected, samples.size() - 100) ==
               std::max(original, samples.size() - 100));
    }
}
