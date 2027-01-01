#include "tab/MeasurementJson.hpp"
#include "tab/MeasurementView.hpp"
#include <QVector>
#include <QString>
#include <QJsonDocument>
#include <QTemporaryFile>
#include <QTextCodec>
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
    const auto countsOnly = fixture(R"({"sessionId":"raw","patientId":"test","samples":[{"value":-4,"elapsedTimeSeconds":0,"unit":"count"}],"series":[]})");
    assert(validSession(countsOnly));
    const auto missingValue = fixture(R"({"sessionId":"raw","patientId":"test","samples":[{"elapsedTimeSeconds":0,"unit":"count"}],"series":[]})");
    assert(!validSession(missingValue));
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

    // Exercise the highest accepted complete archive and the first rejected
    // series/repetition numbers using synthetic objects, without fixture files.
    QJsonArray repetitionsAtLimit;
    for (int rep = 1; rep <= 8; ++rep)
        repetitionsAtLimit.append(QJsonObject{{"repNumber", rep}, {"peakForce", 0}});
    QJsonArray seriesAtLimit;
    for (int number = 1; number <= 3; ++number)
        seriesAtLimit.append(QJsonObject{{"seriesNumber", number},
                                         {"repetitions", repetitionsAtLimit}});
    QJsonObject atLimit = good;
    atLimit.insert("series", seriesAtLimit);
    assert(validSession(atLimit));

    QJsonArray extraSeries = seriesAtLimit;
    extraSeries.append(QJsonObject{{"seriesNumber", 4}, {"repetitions", QJsonArray{}}});
    QJsonObject outsideLimit = atLimit;
    outsideLimit.insert("series", extraSeries);
    assert(!validSession(outsideLimit));

    QJsonArray invalidRepetitions = repetitionsAtLimit;
    invalidRepetitions.replace(7, QJsonObject{{"repNumber", 9}, {"peakForce", 0}});
    QJsonArray invalidSeries = seriesAtLimit;
    invalidSeries.replace(2, QJsonObject{{"seriesNumber", 3}, {"repetitions", invalidRepetitions}});
    outsideLimit.insert("series", invalidSeries);
    assert(!validSession(outsideLimit));
    assert(validSession(atLimit));

    // UTF-8 JSON bytes can be persisted directly, without a QString round-trip.
    QJsonObject unicodeFixture = good;
    unicodeFixture.insert(QStringLiteral("sessionId"), QStringLiteral("Zażółć — 測定"));
    const QByteArray payload = QJsonDocument(unicodeFixture).toJson(QJsonDocument::Indented);
    assert(payload == QString::fromUtf8(payload).toUtf8());
    assert(QJsonDocument::fromJson(payload).object() == unicodeFixture);
    assert(validSession(QJsonDocument::fromJson(payload).object()));

    // Exercise the actual archive reader with native UTF-8, BOM and
    // explicitly encoded legacy Unicode files, using only synthetic data.
    using tab::measurementjson::readArchiveJson;
    QTemporaryFile archive;
    QByteArray decoded;
    assert(!readArchiveJson(archive, decoded));
    assert(archive.open());
    const auto verifyArchive = [&](const QByteArray& encoded) {
        assert(archive.resize(0));
        assert(archive.seek(0));
        assert(archive.write(encoded) == encoded.size());
        assert(archive.flush());
        assert(archive.seek(0));
        assert(readArchiveJson(archive, decoded));
        assert(decoded == payload);
        assert(QJsonDocument::fromJson(decoded).object() == unicodeFixture);
    };
    verifyArchive(payload);
    verifyArchive(QByteArray::fromHex("efbbbf") + payload);
    // Remove only the transport marker, never U+FEFF inside a JSON string.
    QJsonObject interiorMarkerFixture = unicodeFixture;
    interiorMarkerFixture.insert(QStringLiteral("sessionId"),
                                 QStringLiteral("synthetic\uFEFFmarker"));
    const QByteArray interiorPayload = QJsonDocument(interiorMarkerFixture).toJson();
    const QByteArray utf8Marker = QByteArray::fromHex("efbbbf");
    assert(interiorPayload.contains(utf8Marker) && !interiorPayload.startsWith(utf8Marker));
    for (const QByteArray& encoded : {interiorPayload, utf8Marker + interiorPayload}) {
        assert(archive.resize(0));
        assert(archive.seek(0));
        assert(archive.write(encoded) == encoded.size());
        assert(archive.flush() && archive.seek(0));
        assert(readArchiveJson(archive, decoded));
        assert(decoded == interiorPayload);
        assert(QJsonDocument::fromJson(decoded).object() == interiorMarkerFixture);
    }

    const QString unicodeText = QString::fromUtf8(payload);
    const auto legacyArchive = [&](const char* codecName, const char* bom) {
        auto* codec = QTextCodec::codecForName(codecName);
        assert(codec);
        QTextCodec::ConverterState state(QTextCodec::IgnoreHeader);
        return QByteArray::fromHex(bom) +
            codec->fromUnicode(unicodeText.constData(), unicodeText.size(), &state);
    };
    verifyArchive(legacyArchive("UTF-16LE", "fffe"));
    verifyArchive(legacyArchive("UTF-16BE", "feff"));
    verifyArchive(legacyArchive("UTF-32LE", "fffe0000"));
    verifyArchive(legacyArchive("UTF-32BE", "0000feff"));

    // A failed read must not leave the previous successful payload visible.
    // Retry using the original fixture file, without opening any real archive.
    QFile unopened(archive.fileName());
    assert(!decoded.isEmpty());
    assert(!readArchiveJson(unopened, decoded));
    assert(decoded.isEmpty());
    verifyArchive(payload);

    // An open write-only handle differs from an unopened file. It must also
    // clear the caller's old bytes and must not be accepted for reading.
    QTemporaryFile emptyArchive;
    assert(emptyArchive.open());
    emptyArchive.close();
    QFile writeOnly(emptyArchive.fileName());
    assert(writeOnly.open(QIODevice::WriteOnly));
    assert(!decoded.isEmpty() && !writeOnly.isReadable());
    assert(!readArchiveJson(writeOnly, decoded));
    assert(decoded.isEmpty());
    writeOnly.close();

    // Reading an empty file can succeed as I/O without yielding a valid
    // session. Do not use data from the preceding successful archive.
    verifyArchive(payload);
    assert(emptyArchive.open());
    assert(emptyArchive.size() == 0);
    assert(emptyArchive.seek(0));
    assert(readArchiveJson(emptyArchive, decoded));
    assert(decoded.isEmpty());
    assert(QJsonDocument::fromJson(decoded).isNull());
    emptyArchive.close();
    verifyArchive(payload);

    // Finalized history must not accept duplicate session IDs or data from
    // a different patient, even when archive filenames are misplaced.
    QSet<QString> seen;
    using tab::measurementjson::admitHistorySession;
    assert(!admitHistorySession("same", "other", "selected", seen));
    assert(!admitHistorySession("same", "", "selected", seen));
    assert(!admitHistorySession("same", "", "", seen));
    assert(!admitHistorySession("  ", "selected", "selected", seen));
    assert(seen.isEmpty());
    assert(admitHistorySession("same", "selected", "selected", seen));
    assert(!admitHistorySession("same", "selected", "selected", seen));
    assert(admitHistorySession("next", "selected", "selected", seen));
    assert(seen.size() == 2);
    seen.clear();
    assert(admitHistorySession("same", "other", "other", seen));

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
