#include "data/AcquisitionJournal.hpp"
#include "data/Encryption.hpp"
#include <QJsonDocument>
#include <QJsonArray>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonObject>
#include <QTemporaryDir>

#include <cassert>
#ifdef NDEBUG
#error "Acquisition journal regression requires active assertions"
#endif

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
        biofeedback::data::AcquisitionJournal competing(path,key);
        assert(!competing.isReady());
        assert(competing.initializationError()==QStringLiteral("JOURNAL_BUSY"));
        assert(!competing.append(1,QJsonObject{{"sequence",1}}));
        assert(!journal.append(1,QJsonObject{{"sequence",1.4}}));
        assert(!journal.append(1,QJsonObject{{"sequence",QStringLiteral("1")}}));
        QString error;
        for (quint64 sequence = 1; sequence <= 300; ++sequence) {
            assert(journal.append(sequence,
                QJsonObject{{"sequence", static_cast<qint64>(sequence)}, {"value", 12.5}}, &error));
        }
        assert(journal.lastSequence() == 300);
        assert(journal.pendingCount() == 44);
        assert(journal.persistedSequence()==256);
        assert(!journal.append(302, QJsonObject{{"sequence", 302}}, &error));
        assert(journal.flush(&error));
        assert(journal.pendingCount() == 0);
        assert(journal.persistedSequence()==300);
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
        bool more=false;
        const auto page1=recovered.readAfterPage(0,128,more,&error);
        assert(error.isEmpty() && more && page1.size()==128 && page1.back().sequence==128);
        const auto page2=recovered.readAfterPage(128,128,more,&error);
        assert(error.isEmpty() && more && page2.front().sequence==129 && page2.back().sequence==256);
        const auto page3=recovered.readAfterPage(256,128,more,&error);
        assert(error.isEmpty() && !more && page3.size()==44 && page3.back().sequence==300);
        assert(recovered.readAfterPage(0,0,more,&error).isEmpty() && !error.isEmpty());
    }
    {
        const QString collisionPath=temporary.filePath(QStringLiteral("collision"));
        biofeedback::data::AcquisitionJournal journal(collisionPath,key);
        assert(journal.append(1,QJsonObject{{"sequence",1}}));
        const QString target=QDir(collisionPath).filePath(QStringLiteral("00000000000000000001-00000000000000000001.bfj"));
        QFile existing(target);
        assert(existing.open(QIODevice::WriteOnly));
        assert(existing.write("sentinel")==8);existing.close();
        QString error;
        assert(!journal.flush(&error) && error==QStringLiteral("JOURNAL_BATCH_ALREADY_EXISTS"));
        assert(journal.pendingCount()==1);
        assert(existing.open(QIODevice::ReadOnly));
        assert(existing.readAll()==QByteArray("sentinel"));existing.close();
        assert(existing.remove());
        assert(journal.flush(&error));
    }
    {
        const QString largePath=temporary.filePath(QStringLiteral("large"));
        biofeedback::data::AcquisitionJournal large(largePath,key);
        const QString blob(180*1024, QLatin1Char('x'));
        QString error;
        assert(large.append(1,QJsonObject{{"sequence",1},{"blob",blob}},&error));
        assert(large.append(2,QJsonObject{{"sequence",2},{"blob",blob}},&error));
        assert(large.flush(&error));
        assert(large.readAfter(0,&error).size()==2);
        const auto files=QDir(largePath).entryList({QStringLiteral("*.bfj")},QDir::Files,QDir::Name);
        assert(files.size()==2);
        assert(QFile::remove(QDir(largePath).filePath(files.front())));
        assert(large.readAfter(0,&error).isEmpty() && !error.isEmpty());
    }
    {
        const QString versionPath=temporary.filePath(QStringLiteral("version"));
        QDir().mkpath(versionPath);
        QFile file(QDir(versionPath).filePath(QStringLiteral("00000000000000000001-00000000000000000001.bfj")));
        const QByteArray wrongVersion=R"({"format_version":2,"first_sequence":1,"last_sequence":1,"samples":[{"sequence":1}]})";
        const auto encrypted=Encryption::encrypt(wrongVersion.toStdString(),key.toStdString());
        assert(file.open(QIODevice::WriteOnly));
        assert(file.write(encrypted.data(),static_cast<qint64>(encrypted.size()))==static_cast<qint64>(encrypted.size()));
        file.close();
        biofeedback::data::AcquisitionJournal invalidVersion(versionPath,key);
        assert(!invalidVersion.isReady());
    }
    {
        const QString budgetPath=temporary.filePath(QStringLiteral("decode-budget"));
        QDir().mkpath(budgetPath);
        const QJsonObject sample{{"sequence",1},{"blob",QString(300*1024,QLatin1Char('x'))}};
        const QJsonObject root{{"format_version",1},{"first_sequence",1},{"last_sequence",1},
                               {"samples",QJsonArray{sample}}};
        const auto cipher=Encryption::encrypt(QJsonDocument(root).toJson(QJsonDocument::Compact).toStdString(),key.toStdString());
        QFile file(QDir(budgetPath).filePath(QStringLiteral("00000000000000000001-00000000000000000001.bfj")));
        assert(file.open(QIODevice::WriteOnly));
        assert(file.write(cipher.data(),static_cast<qint64>(cipher.size()))==static_cast<qint64>(cipher.size()));
        file.close();
        biofeedback::data::AcquisitionJournal invalidBudget(budgetPath,key);
        assert(!invalidBudget.isReady());
    }
    {
        const QString invalidPath = temporary.filePath(QStringLiteral("nonregular-batch"));
        const QString batch = QDir(invalidPath).filePath(
            QStringLiteral("00000000000000000001-00000000000000000001.bfj"));
        {
            biofeedback::data::AcquisitionJournal journal(invalidPath, key);
            assert(journal.isReady());
            assert(QDir().mkpath(batch));
            QString error;
            bool more = true;
            assert(journal.readAfterPage(0, 1, more, &error).isEmpty());
            assert(error == QStringLiteral("JOURNAL_BATCH_INVALID") && !more);
        }
        biofeedback::data::AcquisitionJournal reopened(invalidPath, key);
        assert(!reopened.isReady());
        assert(reopened.initializationError() == QStringLiteral("JOURNAL_BATCH_INVALID"));
        assert(QFileInfo(batch).isDir());
    }
#ifdef Q_OS_UNIX
    {
        const QString actual = temporary.filePath(QStringLiteral("real-journal-directory"));
        const QString alias = temporary.filePath(QStringLiteral("journal-alias"));
        assert(QDir().mkpath(actual));
        assert(QFile::link(actual, alias));
        assert(QFileInfo(alias).isSymLink());
        biofeedback::data::AcquisitionJournal aliased(alias, key);
        assert(!aliased.isReady());
        assert(aliased.initializationError() == QStringLiteral("JOURNAL_DIRECTORY_UNAVAILABLE"));
        assert(!QFileInfo(QDir(actual).filePath(QStringLiteral(".journal-writer.lock"))).exists());
    }
    {
        const QString invalidPath = temporary.filePath(QStringLiteral("dangling-batch"));
        assert(QDir().mkpath(invalidPath));
        const QString link = QDir(invalidPath).filePath(
            QStringLiteral("00000000000000000001-00000000000000000001.bfj"));
        const QString missing = temporary.filePath(QStringLiteral("absent-batch-target"));
        // Create the link while its target exists, then make it dangling.
        QFile target(missing);
        assert(target.open(QIODevice::WriteOnly));
        target.close();
        assert(QFile::link(missing, link));
        assert(target.remove());
        assert(QFileInfo(link).isSymLink());
        biofeedback::data::AcquisitionJournal journal(invalidPath, key);
        assert(!journal.isReady());
        assert(journal.initializationError() == QStringLiteral("JOURNAL_BATCH_INVALID"));
    }
#endif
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
    return 0;
}
