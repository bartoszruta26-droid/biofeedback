#include "tab/SampleJournalWriter.hpp"
#include "measurement/MeasurementEngine.hpp"

#include <QFile>
#include <QTemporaryDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QFileInfo>
#ifdef Q_OS_UNIX
#include <unistd.h>
#include <sys/stat.h>
#endif

#include <cstdlib>
#include <iostream>
#include <type_traits>

namespace {
void require(bool condition, const char* message)
{
    if (!condition) {
        std::cerr << message << std::endl;
        std::exit(1);
    }
}
template <typename Writer>
void checkPendingBudget(const QString& path, const QByteArray& header)
{
    if constexpr (std::is_constructible_v<Writer, std::size_t, std::size_t, std::size_t>) {
        // This payload fits the per-record budget but not the aggregate budget.
        // No scheduling race is necessary to exercise the second gate.
        Writer writer(8192, 1024, 256);
        require(writer.open(path, header), "pending-byte journal open failed");
        require(!writer.append(QByteArray(512, 'x') + '\n'),
                "BF-042: aggregate byte budget not enforced");
        require(!writer.isAccepting() && !writer.finish(),
                "BF-042: aggregate overflow not propagated");
        QFile original(path);
        require(original.open(QIODevice::ReadOnly), "pending-byte journal reopen failed");
        require(original.readAll() == header, "BF-042: aggregate-rejected record reached disk");
    } else {
        require(false, "BF-042: configurable pending byte budget unavailable");
    }
}
}

int main()
{
    QTemporaryDir directory;
    require(directory.isValid(), "temporary directory creation failed");

    const QString path = directory.filePath(QStringLiteral("session.jsonl"));
    const QByteArray header =
        "{\"recordType\":\"header\",\"schemaVersion\":1,"
        "\"firstSequence\":1}\n";

    {
        tab::SampleJournalWriter writer;
        QString error;
        require(writer.open(path, header, &error), "journal open failed");
        require(writer.isAccepting(), "writer did not accept after open");

        constexpr int sampleCount = 4000;
        for (int sequence = 1; sequence <= sampleCount; ++sequence) {
            const QByteArray line =
                QByteArray("{\"recordType\":\"sample\",\"sequence\":") +
                QByteArray::number(sequence) + "}\n";
            require(writer.append(line), "sample enqueue unexpectedly failed");
        }
        require(writer.finish(), "writer failed while draining accepted samples");
        require(!writer.isAccepting(), "writer still accepts after finish");
        require(!writer.append("{\"sequence\":4001}\n"),
                "writer accepted a sample after finish");
    }

    QFile file(path);
    require(file.open(QIODevice::ReadOnly | QIODevice::Text), "journal reopen failed");
    const QList<QByteArray> lines = file.readAll().split('\n');
    require(lines.size() == 4002, "journal line count mismatch");
    require(lines.first().contains("\"schemaVersion\":1"),
            "schema-v1 header was not preserved");
    for (int i = 1; i <= 4000; ++i) {
        const QByteArray expected =
            QByteArray("\"sequence\":") + QByteArray::number(i);
        require(lines.at(i).contains(expected.constData()),
                "journal sequence continuity failure");
    }
    file.close();

    // Reopening an existing journal must append records without duplicating its header.
    {
        tab::SampleJournalWriter writer;
        require(writer.open(path, header), "existing journal reopen failed");
        require(writer.append("{\"recordType\":\"sample\",\"sequence\":4001}\n"),
                "append after reopen failed");
        require(writer.finish(), "reopened writer failed to finish");
    }
    require(file.open(QIODevice::ReadOnly | QIODevice::Text), "journal final read failed");
    require(file.readAll().count('\n') == 4002,
            "reopening duplicated the header or lost the final record");
    file.close();

    // BF-041: an existing journal must be a private regular file with a valid
    // bounded header and complete newline-delimited records. Failed admission
    // must not rewrite the existing data.
    const auto writeFixture = [&](const QString& name, const QByteArray& bytes) {
        const QString fixture = directory.filePath(name);
        QFile output(fixture);
        require(output.open(QIODevice::WriteOnly | QIODevice::Truncate), "fixture open failed");
        require(output.write(bytes) == bytes.size(), "fixture write failed");
        output.close();
        require(QFile::setPermissions(fixture, QFileDevice::ReadOwner | QFileDevice::WriteOwner),
                "fixture permissions failed");
        return fixture;
    };
    const auto rejectUnchanged = [&](const QString& fixture, const QByteArray& before) {
        tab::SampleJournalWriter writer;
        require(!writer.open(fixture, QByteArray{}), "BF-041: unsafe existing journal accepted");
        require(!writer.isAccepting(), "BF-041: rejected journal is accepting");
        QFile original(fixture);
        require(original.open(QIODevice::ReadOnly), "fixture reopen failed");
        require(original.readAll() == before, "BF-041: rejected journal was modified");
    };
    const QByteArray malformed = "not-a-json-header\n";
    rejectUnchanged(writeFixture("bad-header.jsonl", malformed), malformed);
    const QByteArray wrongSchema = "{\"recordType\":\"header\",\"schemaVersion\":2,\"firstSequence\":1}\n";
    rejectUnchanged(writeFixture("wrong-schema.jsonl", wrongSchema), wrongSchema);
    const QByteArray wrongSequence = "{\"recordType\":\"header\",\"schemaVersion\":1,\"firstSequence\":0}\n";
    rejectUnchanged(writeFixture("wrong-sequence.jsonl", wrongSequence), wrongSequence);
    const QByteArray tornTail = header + "{\"sequence\":1";
    rejectUnchanged(writeFixture("torn-tail.jsonl", tornTail), tornTail);
    const QByteArray longHeader = QByteArray(65537, 'x') + '\n';
    rejectUnchanged(writeFixture("long-header.jsonl", longHeader), longHeader);

#ifdef Q_OS_UNIX
    const auto exposed = writeFixture("exposed.jsonl", header);
    require(::chmod(QFile::encodeName(exposed).constData(), 0644) == 0, "fixture chmod failed");
    rejectUnchanged(exposed, header);
    const auto symlinkTarget = writeFixture("link-target.jsonl", header);
    const auto symlinkPath = directory.filePath("link.jsonl");
    require(::symlink(QFile::encodeName(symlinkTarget).constData(),
                      QFile::encodeName(symlinkPath).constData()) == 0, "fixture symlink failed");
    rejectUnchanged(symlinkPath, header);
#endif

    // A real resumed session passes an empty expected header for an existing
    // file. The validated original header must remain intact.
    const auto validResume = writeFixture("valid-resume.jsonl", header);
    {
        tab::SampleJournalWriter writer;
        require(writer.open(validResume, QByteArray{}), "BF-041: valid existing journal rejected");
        require(writer.finish(), "BF-041: valid existing journal did not finish");
    }

    // The durable commit hook runs before subscribers. Even if the GUI
    // subscriber intentionally discards every update, the archive remains complete.
    const QString committedPath = directory.filePath(QStringLiteral("committed.jsonl"));
    tab::SampleJournalWriter committedWriter;
    const QByteArray committedHeader =
        "{\"recordType\":\"header\",\"schemaVersion\":1,\"firstSequence\":1}\n";
    require(committedWriter.open(committedPath, committedHeader),
            "commit journal open failed");

    biofeedback::measurement::MeasurementEngine engine;
    engine.setCommitHook([&](const biofeedback::measurement::MeasurementSample& sample) {
        if (!sample.isValid()) return true;
        const QJsonObject record{
            {QStringLiteral("recordType"), QStringLiteral("sample")},
            {QStringLiteral("sequence"), static_cast<qint64>(sample.sequence)},
            {QStringLiteral("value"), sample.value},
            {QStringLiteral("unit"), QString::fromStdString(sample.unit)}
        };
        return committedWriter.appendJsonDurably(record);
    });
    engine.subscribe([&](const biofeedback::measurement::MeasurementSample&) {
        // Simulate a GUI presentation queue that cannot display this frame.
    });

    constexpr int committedCount = 200;
    for (int i = 0; i < committedCount; ++i) {
        biofeedback::measurement::MeasurementInput input;
        input.deviceTimestampMs = static_cast<std::uint32_t>(i * 12);
        input.hasTimestamp = true;
        input.rawValue = i;
        input.value = 10.0;
        input.sensorValid = true;
        input.unit = "g";
        input.source = "journal-regression";
        biofeedback::measurement::MeasurementSample sample;
        require(engine.ingest(input, sample), "durable engine ingest was rejected");
    }
    require(committedWriter.finish(), "commit journal failed to finish");
    QFile committedFile(committedPath);
    require(committedFile.open(QIODevice::ReadOnly | QIODevice::Text),
            "commit journal could not be reopened");
    const QList<QByteArray> committedLines = committedFile.readAll().split('\n');
    require(committedLines.size() == committedCount + 2,
            "GUI subscriber backlog changed durable archive sample count");
    for (int i = 1; i <= committedCount; ++i) {
        const QJsonDocument document = QJsonDocument::fromJson(committedLines.at(i));
        require(document.isObject(), "committed journal record is invalid JSON");
        require(document.object().value(QStringLiteral("sequence")).toInt() == i,
                "commit hook did not preserve sequence order");
    }
    committedFile.close();

    // BF-042: queue admission must enforce a byte budget, not just record count.
    // Already accepted records must still drain; the rejected oversized record
    // must not reach disk or leave acquisition silently accepting.
    for (const bool jsonRecord : {false, true}) {
        const auto boundedPath = directory.filePath(jsonRecord ?
            QStringLiteral("bounded-json.jsonl") : QStringLiteral("bounded-raw.jsonl"));
        tab::SampleJournalWriter boundedWriter;
        require(boundedWriter.open(boundedPath, header), "bounded journal open failed");
        const QByteArray small = "{\"sequence\":1}\n";
        require(boundedWriter.append(small), "small record rejected unexpectedly");
        const bool accepted = jsonRecord
            ? boundedWriter.appendJson(QJsonObject{{QStringLiteral("payload"),
                  QString(65537, QLatin1Char('x'))}})
            : boundedWriter.append(QByteArray(65537, 'x') + '\n');
        require(!accepted, "BF-042: oversized record accepted by journal");
        require(!boundedWriter.isAccepting(), "BF-042: journal still accepting after byte overflow");
        require(!boundedWriter.finish(), "BF-042: byte overflow not reported by finish");
        QFile boundedFile(boundedPath);
        require(boundedFile.open(QIODevice::ReadOnly), "bounded journal reopen failed");
        require(boundedFile.readAll() == header + small,
                "BF-042: rejected oversized record reached disk or accepted record was lost");
    }

    checkPendingBudget<tab::SampleJournalWriter>(
        directory.filePath(QStringLiteral("pending-byte-limit.jsonl")), header);

    // Reject pathological nesting even when the serialized payload is small.
    QJsonObject nested{{QStringLiteral("leaf"), 1}};
    for (int level = 0; level < 40; ++level)
        nested = QJsonObject{{QStringLiteral("nested"), nested}};
    {
        tab::SampleJournalWriter writer;
        const auto nestedPath = directory.filePath(QStringLiteral("nested-limit.jsonl"));
        require(writer.open(nestedPath, header), "nested journal open failed");
        require(!writer.appendJson(nested), "BF-042: excessive JSON nesting accepted");
        require(!writer.finish(), "BF-042: nesting failure not reported");
    }

    // A failed open must close admission, but must not poison the next
    // session created with the same writer.
    tab::SampleJournalWriter retryWriter;
    const auto unavailablePath = directory.filePath(QStringLiteral("missing/subdir/journal.jsonl"));
    QString openError;
    require(!retryWriter.open(unavailablePath, header, &openError),
            "writer unexpectedly opened a path with a missing parent");
    require(!openError.isEmpty(), "failed open did not provide an error");
    require(!retryWriter.isAccepting(), "failed open left journal accepting records");
    require(!retryWriter.append("{\"sequence\":99}\n"),
            "writer accepted a record after failed open");
    require(!QFile::exists(unavailablePath), "failed open created an unexpected journal");

    const auto retryPath = directory.filePath(QStringLiteral("retry.jsonl"));
    const QByteArray firstRetryRecord = "{\"recordType\":\"sample\",\"sequence\":1}\n";
    require(retryWriter.open(retryPath, header, &openError), "writer did not recover after failed open");
    require(openError.isEmpty() && retryWriter.isAccepting(),
            "a successful retry did not clear the previous error and reopen admission");
    require(retryWriter.appendDurably(firstRetryRecord), "recovered journal did not accept a durable record");
    require(retryWriter.finish(), "recovered journal did not finish");
    QFile retryFile(retryPath);
    require(retryFile.open(QIODevice::ReadOnly), "recovered journal could not be read");
    require(retryFile.readAll() == header + firstRetryRecord,
            "recovered journal contains a stale record or lost accepted data");

    std::cout << "Sample journal writer regression passed" << std::endl;
    return 0;
}
