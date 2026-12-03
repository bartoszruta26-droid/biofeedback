#include "data/AcquisitionJournal.hpp"
#include "data/Encryption.hpp"
#include <QJsonArray>
#include <QJsonDocument>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonObject>
#include <QTemporaryDir>

#include <cassert>

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QTemporaryDir temporary;
    assert(temporary.isValid());
    const QString key(64, QLatin1Char('K'));
    const QString path = temporary.filePath(QStringLiteral("journal"));

    {
        biofeedback::data::AcquisitionJournal journal(path, key);
        assert(journal.isReady());
        assert(journal.lastSequence() == 0);
        QString error;
        for (quint64 sequence = 1; sequence <= 300; ++sequence) {
            assert(journal.append(sequence,
                QJsonObject{{"sequence", static_cast<qint64>(sequence)}, {"value", 12.5}}, &error));
        }
        assert(journal.lastSequence() == 300);
        assert(journal.pendingCount() == 44);
        assert(!journal.append(302, QJsonObject{{"sequence", 302}}, &error));
        assert(journal.flush(&error));
        assert(journal.pendingCount() == 0);
        assert(QDir(path).entryList({QStringLiteral("*.bfj")}, QDir::Files).size() == 2);
    }
    {
        biofeedback::data::AcquisitionJournal recovered(path, key);
        assert(recovered.isReady());
        assert(recovered.lastSequence() == 300);
        QString error;
        const auto records = recovered.readAfter(299, &error);
        assert(error.isEmpty());
        assert(records.size() == 1);
        assert(records.front().sequence == 300);
        assert(records.front().payload.value("value").toDouble() == 12.5);
        assert(recovered.readAfter(300, &error).isEmpty());
    }
    {
        biofeedback::data::AcquisitionJournal wrongKey(path, QString(64, QLatin1Char('Z')));
        assert(!wrongKey.isReady());
    }
    {
        QDir directory(path);
        const QString record = directory.filePath(QStringLiteral("00000000000000000001-00000000000000000256.bfj"));
        QFile file(record);
        assert(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write("corrupt");
        file.close();
        biofeedback::data::AcquisitionJournal corrupted(path, key);
        assert(!corrupted.isReady());
    }
    // Two individually valid records must not create an oversized batch.
    {
        const QString largePath = temporary.filePath(QStringLiteral("large"));
        biofeedback::data::AcquisitionJournal journal(largePath, key);
        assert(journal.isReady());
        QString error;
        const QString value(180 * 1024, QLatin1Char('x'));
        assert(journal.append(1, QJsonObject{{"sequence", 1}, {"value", value}}, &error));
        assert(journal.append(2, QJsonObject{{"sequence", 2}, {"value", value}}, &error));
        assert(journal.flush(&error));
        assert(QDir(largePath).entryList({QStringLiteral("*.bfj")}, QDir::Files).size() == 2);
        const auto entries = journal.readAfter(0, &error);
        assert(error.isEmpty() && entries.size() == 2);
        assert(entries.at(0).sequence == 1 && entries.at(1).sequence == 2);
    }
    // A read must not silently return a partial history if a committed
    // batch disappears after the journal instance recovered.
    {
        const QString gapPath = temporary.filePath(QStringLiteral("gap"));
        biofeedback::data::AcquisitionJournal journal(gapPath, key);
        QString error;
        for (int seq = 1; seq <= 3; ++seq) {
            assert(journal.append(seq, QJsonObject{{"sequence", seq}}, &error));
            assert(journal.flush(&error));
        }
        QDir dir(gapPath);
        const auto names = dir.entryList({QStringLiteral("*.bfj")}, QDir::Files, QDir::Name);
        assert(names.size() == 3);
        assert(dir.remove(names.at(1)));
        assert(journal.readAfter(0, &error).isEmpty());
        assert(error == QStringLiteral("JOURNAL_SEQUENCE_INVALID"));
    }
    {
        const QString tailPath = temporary.filePath(QStringLiteral("tail"));
        biofeedback::data::AcquisitionJournal journal(tailPath, key);
        QString error;
        assert(journal.append(1, QJsonObject{{"sequence", 1}}, &error));
        assert(journal.flush(&error));
        QDir dir(tailPath);
        const auto names = dir.entryList({QStringLiteral("*.bfj")}, QDir::Files);
        assert(names.size() == 1 && dir.remove(names.front()));
        assert(journal.readAfter(0, &error).isEmpty());
        assert(error == QStringLiteral("JOURNAL_SEQUENCE_INVALID"));
    }
    // Unsupported format versions are rejected even for a correctly
    // encrypted synthetic fixture generated with the test key.
    {
        const QString formatPath = temporary.filePath(QStringLiteral("format"));
        {
            biofeedback::data::AcquisitionJournal journal(formatPath, key);
            assert(journal.isReady());
        }
        const QJsonObject root{{"format_version", 2}, {"first_sequence", 1},
            {"last_sequence", 1}, {"samples", QJsonArray{QJsonObject{{"sequence", 1}}}}};
        const auto encrypted = Encryption::encrypt(
            QJsonDocument(root).toJson(QJsonDocument::Compact).toStdString(), key.toStdString());
        QFile file(QDir(formatPath).filePath(QStringLiteral("00000000000000000001-00000000000000000001.bfj")));
        assert(file.open(QIODevice::WriteOnly));
        assert(file.write(encrypted.data(), static_cast<qint64>(encrypted.size())) == static_cast<qint64>(encrypted.size()));
        file.close();
        biofeedback::data::AcquisitionJournal rejected(formatPath, key);
        assert(!rejected.isReady());
        assert(rejected.initializationError() == QStringLiteral("JOURNAL_AUTHENTICATION_OR_FORMAT_FAILED"));
    }
    return 0;
}
