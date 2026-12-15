#include "sensor/ProtocolParser.hpp"
#include "sensor/SerialProtocolConfig.hpp"

#include <algorithm>
#include <array>
#include <limits>

namespace sensor {
namespace {
constexpr std::size_t kPayloadSize = protocol::MeasurementPayloadSize;
constexpr std::size_t kFrameSize = protocol::MeasurementFrameSize;
constexpr std::size_t kMaximumBufferedBytes = 4096;

constexpr auto makeCrcTable() {
    std::array<uint8_t, 256> table{};
    for (std::size_t i = 0; i < table.size(); ++i) {
        auto crc = static_cast<uint8_t>(i);
        for (unsigned bit = 0; bit < 8; ++bit) {
            crc = (crc & 0x80) ? static_cast<uint8_t>((crc << 1) ^ protocol::Crc8Polynomial)
                              : static_cast<uint8_t>(crc << 1);
        }
        table[i] = crc;
    }
    return table;
}
constexpr auto kCrcTable = makeCrcTable();

void addSaturating(std::size_t& counter, std::size_t count) noexcept {
    counter += std::min(count, std::numeric_limits<std::size_t>::max() - counter);
}

uint32_t readU32Le(const uint8_t* p) noexcept {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}
}

uint8_t ProtocolParser::calculateCrc8(const uint8_t* data, std::size_t length) noexcept {
    if (data == nullptr && length != 0) return 0xFF;
    uint8_t crc = protocol::Crc8InitialValue;
    for (std::size_t i = 0; i < length; ++i) {
        crc = kCrcTable[crc ^ data[i]];
    }
    return crc;
}

void ProtocolParser::feed(const uint8_t* data, std::size_t length) {
    if (data == nullptr || length == 0) return;
    // A block is compacted only once, keeping at most one incomplete frame.
    static_assert(kMaximumBufferedBytes >= kFrameSize);
    static_assert(kPayloadSize + 2 == kFrameSize);
    std::size_t cursor = 0;
    while (true) {
        if (m_buffer.size() - cursor < kFrameSize) {
            if (cursor != 0) {
                m_buffer.erase(m_buffer.begin(), m_buffer.begin() + static_cast<std::ptrdiff_t>(cursor));
                cursor = 0;
            }
            if (length == 0) return;
            const auto count = std::min(length, kMaximumBufferedBytes - m_buffer.size());
            m_buffer.insert(m_buffer.end(), data, data + count);
            data += count;
            length -= count;
            if (m_buffer.size() < kFrameSize) return;
        }

        // Skip candidates until the trailer matches. On a bad CRC advance
        // only one byte, as another candidate may overlap the rejected one.
        const auto start = cursor;
        const auto last = m_buffer.size() - kFrameSize;
        while (cursor <= last &&
               (m_buffer[cursor + kPayloadSize] != protocol::FrameTrailerFirst ||
                m_buffer[cursor + kPayloadSize + 1] != protocol::FrameTrailerSecond)) {
            ++cursor;
        }
        addSaturating(m_discardedBytes, cursor - start);
        if (cursor > last) continue;

        const auto* packet = m_buffer.data() + cursor;
        if (calculateCrc8(packet, kPayloadSize - 1) != packet[kPayloadSize - 1]) {
            ++cursor;
            addSaturating(m_crcErrors, 1);
            addSaturating(m_discardedBytes, 1);
            continue;
        }

        ProtocolFrame frame;
        frame.timestampMs = readU32Le(packet);
        const uint32_t rawBits = readU32Le(packet + 4);
        if (rawBits <= static_cast<uint32_t>(std::numeric_limits<int32_t>::max())) {
            frame.rawValue = static_cast<int32_t>(rawBits);
        } else {
            frame.rawValue = static_cast<int32_t>(static_cast<int64_t>(rawBits) - 0x100000000LL);
        }
        frame.crc = packet[kPayloadSize - 1];
        // A large feed may itself exceed the queue. Retain the newest window.
        try {
            m_frames.push_back(frame);
        } catch (...) {
            // A retry must not replay samples already delivered to the queue.
            m_buffer.erase(m_buffer.begin(), m_buffer.begin() + static_cast<std::ptrdiff_t>(cursor));
            throw;
        }
        if (m_frames.size() > MaximumQueuedFrames) {
            m_frames.pop_front();
            addSaturating(m_droppedFrames, 1);
        }
        cursor += kFrameSize;
    }
}

std::optional<ProtocolFrame> ProtocolParser::takeFrame() {
    if (m_frames.empty()) return std::nullopt;
    ProtocolFrame frame = m_frames.front();
    m_frames.pop_front();
    return frame;
}

void ProtocolParser::reset() noexcept {
    m_buffer.clear();
    m_frames.clear();
    m_crcErrors = 0;
    m_discardedBytes = 0;
    m_droppedFrames = 0;
}

} // namespace sensor
