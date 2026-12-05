#include "tab/SampleJournalWriter.hpp"

#include <QFile>
#include <QFileDevice>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonArray>

#include <cerrno>
#include <cstring>
#include <cmath>

#ifdef Q_OS_UNIX
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#endif

#include <algorithm>
#include <utility>

namespace tab {
namespace {

constexpr qint64 MaximumHeaderBytes = 64 * 1024;

bool validJournalHeader(const QByteArray& line)
{
    if (line.isEmpty() || line.size() > MaximumHeaderBytes || !line.endsWith('\n'))
        return false;
    QJsonParseError parseError;
    const auto document = QJsonDocument::fromJson(line, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject())
        return false;
    const auto header = document.object();
    const double sequence = header.value(QStringLiteral("firstSequence")).toDouble(-1.0);
    return header.value(QStringLiteral("recordType")).toString() == QStringLiteral("header") &&
        header.value(QStringLiteral("schemaVersion")).toDouble(-1.0) == 1.0 &&
        std::isfinite(sequence) && sequence >= 1.0 && std::floor(sequence) == sequence &&
        sequence < std::ldexp(1.0, 63);
}

bool validateExistingJournal(QFile& file, QString& error)
{
    if (!file.seek(0) || !validJournalHeader(file.readLine(MaximumHeaderBytes + 1))) {
        error = QStringLiteral("Existing sample journal has an invalid or oversized header");
        return false;
    }
    const auto size = file.size();
    if (size <= 0 || !file.seek(size - 1) || file.read(1) != QByteArray(1, '\n') ||
        !file.seek(size)) {
        error = QStringLiteral("Existing sample journal has an incomplete trailing record");
        return false;
    }
    return true;
}

// Conservative payload/structure charge, not a process-RSS measurement.
// Limit recursion before copying; never retain an unbounded shared JSON backing store.
bool consume(std::size_t& remaining, std::size_t amount)
{
    if (amount > remaining)
        return false;
    remaining -= amount;
    return true;
}

bool chargeString(const QString& value, std::size_t& remaining)
{
    const auto length = static_cast<std::size_t>(value.size());
    if (length > remaining / 6)
        return false;
    return consume(remaining, length * 6);
}

bool boundedCopy(const QJsonValue& value, QJsonValue& result,
                 std::size_t& remaining, unsigned depth)
{
    if (depth > 32 || !consume(remaining, 64))
        return false;
    if (value.isObject()) {
        QJsonObject copy;
        const auto source = value.toObject();
        for (auto it = source.constBegin(); it != source.constEnd(); ++it) {
            const QString key = it.key();
            if (!chargeString(key, remaining))
                return false;
            QJsonValue child;
            if (!boundedCopy(it.value(), child, remaining, depth + 1))
                return false;
            copy.insert(QString(key.constData(), key.size()), child);
        }
        result = copy;
    } else if (value.isArray()) {
        QJsonArray copy;
        const auto source = value.toArray();
        for (const auto& item : source) {
            QJsonValue child;
            if (!boundedCopy(item, child, remaining, depth + 1))
                return false;
            copy.append(child);
        }
        result = copy;
    } else if (value.isString()) {
        const auto string = value.toString();
        if (!chargeString(string, remaining))
            return false;
        result = QString(string.constData(), string.size());
    } else if (value.isUndefined()) {
        return false;
    } else {
        result = value;
    }
    return true;
}
} // namespace

SampleJournalWriter::SampleJournalWriter(std::size_t capacity,
                                         std::size_t recordByteLimit,
                                         std::size_t pendingByteLimit)
    : m_capacity(std::max<std::size_t>(1, capacity)),
      m_recordByteLimit(std::max<std::size_t>(1, recordByteLimit)),
      m_pendingByteLimit(std::max<std::size_t>(1, pendingByteLimit))
{
}

SampleJournalWriter::~SampleJournalWriter()
{
    finish();
}

bool SampleJournalWriter::open(const QString& path, const QByteArray& headerLine,
                               QString* error)
{
    finish();
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_queue.clear();
        m_pendingBytes = 0;
        m_path = path;
        m_headerLine = headerLine;
        m_error.clear();
        m_openComplete = false;
        m_opened = false;
        m_accepting = false;
        m_stopRequested = false;
        m_failed = false;
        m_nextTicket = 0;
        m_completedTicket = 0;
    }

    try {
        m_thread = std::thread(&SampleJournalWriter::run, this);
    } catch (...) {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_openComplete = true;
        m_failed = true;
        m_error = QStringLiteral("Unable to start sample journal writer thread");
        if (error)
            *error = m_error;
        return false;
    }
    {
        std::unique_lock<std::mutex> lock(m_mutex);
        m_openCompleted.wait(lock, [this]() { return m_openComplete; });
        if (error)
            *error = m_error;
        if (m_opened)
            return true;
    }

    if (m_thread.joinable())
        m_thread.join();
    return false;
}

bool SampleJournalWriter::append(const QByteArray& line)
{
    return enqueue(line, false);
}

bool SampleJournalWriter::appendDurably(const QByteArray& line)
{
    return enqueue(line, true);
}

bool SampleJournalWriter::appendJson(const QJsonObject& record)
{
    return enqueueJson(record, false);
}

bool SampleJournalWriter::appendJsonDurably(const QJsonObject& record)
{
    return enqueueJson(record, true);
}

bool SampleJournalWriter::rejectBudgetLocked()
{
    m_failed = true;
    m_accepting = false;
    m_stopRequested = true;
    m_error = QStringLiteral("Sample journal byte or nesting limit exceeded; acquisition must stop");
    m_changed.notify_one();
    m_completed.notify_all();
    return false;
}

bool SampleJournalWriter::enqueueJson(const QJsonObject& record, bool durable)
{
    std::unique_lock<std::mutex> lock(m_mutex);
    if (!m_accepting || m_failed || record.isEmpty())
        return false;
    if (m_queue.size() >= m_capacity) {
        m_failed = true;
        m_accepting = false;
        m_stopRequested = true;
        m_error = QStringLiteral("Sample journal queue capacity exceeded; acquisition must stop");
        m_changed.notify_one();
        m_completed.notify_all();
        return false;
    }
    const std::uint64_t ticket = ++m_nextTicket;
    try {
        PendingRecord pending;
        pending.ticket = ticket;
        pending.durable = durable;
        const auto budget = std::min(m_recordByteLimit, m_pendingByteLimit - m_pendingBytes);
        auto remaining = budget;
        QJsonValue boundedRecord;
        if (!consume(remaining, 1) ||
            !boundedCopy(QJsonValue(record), boundedRecord, remaining, 0))
            return rejectBudgetLocked();
        const auto charge = budget - remaining;
        pending.jsonObject = boundedRecord.toObject();
        pending.isJsonObject = true;
        pending.byteCharge = charge;
        m_queue.push_back(std::move(pending));
        m_pendingBytes += charge;
    } catch (...) {
        m_failed = true;
        m_accepting = false;
        m_stopRequested = true;
        m_error = QStringLiteral("Unable to allocate sample journal queue entry");
        m_changed.notify_one();
        m_completed.notify_all();
        return false;
    }
    m_changed.notify_one();
    if (!durable)
        return true;
    m_completed.wait(lock, [this, ticket] {
        return m_completedTicket >= ticket || m_failed;
    });
    return m_completedTicket >= ticket && !m_failed;
}

bool SampleJournalWriter::enqueue(const QByteArray& line, bool durable)
{
    if (line.isEmpty())
        return false;

    std::unique_lock<std::mutex> lock(m_mutex);
    if (!m_accepting || m_failed)
        return false;
    if (m_queue.size() >= m_capacity) {
        m_failed = true;
        m_accepting = false;
        m_stopRequested = true;
        m_error = QStringLiteral("Sample journal queue capacity exceeded; acquisition must stop");
        m_changed.notify_one();
        m_completed.notify_all();
        return false;
    }

    const std::uint64_t ticket = ++m_nextTicket;
    try {
        const auto budget = std::min(m_recordByteLimit, m_pendingByteLimit - m_pendingBytes);
        const auto charge = static_cast<std::size_t>(line.size());
        if (charge > budget)
            return rejectBudgetLocked();
        PendingRecord pending;
        pending.line = QByteArray(line.constData(), line.size());
        pending.byteCharge = charge;
        pending.ticket = ticket;
        pending.durable = durable;
        m_queue.push_back(std::move(pending));
        m_pendingBytes += charge;
    } catch (...) {
        m_failed = true;
        m_accepting = false;
        m_stopRequested = true;
        m_error = QStringLiteral("Unable to allocate sample journal queue entry");
        m_changed.notify_one();
        m_completed.notify_all();
        return false;
    }
    m_changed.notify_one();

    if (!durable)
        return true;

    m_completed.wait(lock, [this, ticket] {
        return m_completedTicket >= ticket || m_failed;
    });
    return m_completedTicket >= ticket && !m_failed;
}

bool SampleJournalWriter::finish()
{
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (!m_thread.joinable())
            return !m_failed;
        m_accepting = false;
        m_stopRequested = true;
    }
    m_changed.notify_one();
    m_thread.join();

    std::lock_guard<std::mutex> lock(m_mutex);
    return !m_failed;
}

bool SampleJournalWriter::isAccepting() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_accepting && !m_failed;
}

QString SampleJournalWriter::errorString() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_error;
}

bool SampleJournalWriter::syncParentDirectory(const QString& path, QString& error)
{
#ifdef Q_OS_UNIX
    const QByteArray directoryPath =
        QFile::encodeName(QFileInfo(path).absolutePath());
    const int directoryFd = ::open(directoryPath.constData(), O_RDONLY);
    if (directoryFd < 0) {
        error = QStringLiteral("Unable to open journal directory for fsync: %1")
                    .arg(QString::fromLocal8Bit(std::strerror(errno)));
        return false;
    }

    const int result = ::fsync(directoryFd);
    const int savedErrno = errno;
    ::close(directoryFd);
    if (result != 0) {
        error = QStringLiteral("Unable to fsync journal directory: %1")
                    .arg(QString::fromLocal8Bit(std::strerror(savedErrno)));
        return false;
    }
#else
    Q_UNUSED(path);
    Q_UNUSED(error);
#endif
    return true;
}

bool SampleJournalWriter::flushDurably(QFile& file, QString& error)
{
    if (!file.flush()) {
        error = file.errorString();
        return false;
    }
#ifdef Q_OS_UNIX
    if (::fsync(file.handle()) != 0) {
        error = QStringLiteral("fsync failed for sample journal");
        return false;
    }
#endif
    return true;
}

bool SampleJournalWriter::writeDurably(QFile& file, const QByteArray& bytes,
                                       QString& error)
{
    if (file.write(bytes) != bytes.size()) {
        error = file.errorString();
        return false;
    }
    return flushDurably(file, error);
}

void SampleJournalWriter::run()
{
    QFile file(m_path);
    QString error;
    bool newFile = false;
    bool opened = false;

#ifdef Q_OS_UNIX
    // Open the actual file descriptor without following a final-component
    // symlink. Nonblocking avoids waiting on a hostile special file; fstat
    // below restricts the descriptor to a private regular file.
    const QByteArray encodedPath = QFile::encodeName(m_path);
    const int flags = O_RDWR | O_APPEND | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK;
    int fd = ::open(encodedPath.constData(), flags);
    if (fd < 0 && errno == ENOENT) {
        if (!validJournalHeader(m_headerLine)) {
            error = QStringLiteral("New sample journal requires a valid bounded header");
        } else {
            fd = ::open(encodedPath.constData(), flags | O_CREAT | O_EXCL,
                        S_IRUSR | S_IWUSR);
            if (fd >= 0) newFile = true;
            else if (errno == EEXIST) fd = ::open(encodedPath.constData(), flags);
        }
    }
    if (fd >= 0) {
        struct stat metadata {};
        if (::fstat(fd, &metadata) != 0 || !S_ISREG(metadata.st_mode) ||
            metadata.st_uid != ::geteuid() ||
            (metadata.st_mode & (S_IRWXG | S_IRWXO)) != 0 ||
            (metadata.st_mode & (S_IRUSR | S_IWUSR)) != (S_IRUSR | S_IWUSR)) {
            error = QStringLiteral("Sample journal is not a private regular file owned by the current user");
            ::close(fd);
        } else if (!file.open(fd, QIODevice::ReadWrite | QIODevice::Append,
                             QFileDevice::AutoCloseHandle)) {
            error = QStringLiteral("Unable to attach sample journal descriptor");
            ::close(fd);
        } else {
            opened = true;
        }
    } else if (error.isEmpty()) {
        error = QStringLiteral("Unable to safely open sample journal");
    }
#else
    // Qt's portable file metadata cannot establish Windows ACL equivalence.
    // Validate regular-file/header integrity here; native ACL audit is separate.
    const QFileInfo info(m_path);
    newFile = !info.exists();
    if (info.isSymLink() || (!newFile && !info.isFile())) {
        error = QStringLiteral("Sample journal is not a regular file");
    } else if (newFile && !validJournalHeader(m_headerLine)) {
        error = QStringLiteral("New sample journal requires a valid bounded header");
    } else {
        opened = file.open(QIODevice::ReadWrite | QIODevice::Append);
        if (!opened) error = file.errorString();
        if (opened && newFile && !QFile::setPermissions(m_path,
                QFileDevice::ReadOwner | QFileDevice::WriteOwner)) {
            error = QStringLiteral("Unable to restrict sample journal file permissions");
            opened = false;
        }
    }
#endif

    if (opened && newFile) {
        if (!writeDurably(file, m_headerLine, error) ||
            !syncParentDirectory(m_path, error)) opened = false;
    } else if (opened) {
        opened = validateExistingJournal(file, error);
    }

    if (!opened && file.isOpen()) {
        file.close();
    }

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_openComplete = true;
        m_opened = opened;
        m_accepting = opened;
        if (!opened) {
            m_failed = true;
            m_error = error.isEmpty()
                ? QStringLiteral("Unable to open sample journal") : error;
            m_stopRequested = true;
        }
    }
    m_openCompleted.notify_all();

    if (!opened)
        return;

    unsigned int pendingSinceSync = 0;
    for (;;) {
        PendingRecord record;
        {
            std::unique_lock<std::mutex> lock(m_mutex);
            m_changed.wait(lock, [this]() {
                return m_stopRequested || !m_queue.empty();
            });
            if (m_queue.empty() && m_stopRequested)
                break;
            if (m_queue.empty())
                continue;
            record = std::move(m_queue.front());
            m_queue.pop_front();
        }

        QByteArray line = record.isJsonObject
            ? QJsonDocument(record.jsonObject).toJson(QJsonDocument::Compact) + '\n'
            : std::move(record.line);
        if (file.write(line) != line.size()) {
            error = file.errorString();
            std::lock_guard<std::mutex> lock(m_mutex);
            m_failed = true;
            m_accepting = false;
            m_stopRequested = true;
            m_error = error;
            m_queue.clear();
            m_pendingBytes = 0;
            m_completed.notify_all();
            break;
        }

        const bool syncRequired = record.durable || ++pendingSinceSync >= 8;
        if (syncRequired) {
            if (!flushDurably(file, error)) {
                std::lock_guard<std::mutex> lock(m_mutex);
                m_failed = true;
                m_accepting = false;
                m_stopRequested = true;
                m_error = error;
                m_queue.clear();
                m_pendingBytes = 0;
                m_completed.notify_all();
                break;
            }
            pendingSinceSync = 0;
        }
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_pendingBytes -= record.byteCharge;
            m_completedTicket = std::max(m_completedTicket, record.ticket);
            m_completed.notify_all();
        }
    }

    if (!flushDurably(file, error)) {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_failed = true;
        m_error = error;
    }
    file.close();

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_accepting = false;
        m_completed.notify_all();
    }
}

} // namespace tab
