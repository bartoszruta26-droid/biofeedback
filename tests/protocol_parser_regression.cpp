#include "sensor/ProtocolParser.hpp"

#include <limits>
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstdlib>
#include <cstdint>
#include <iostream>
#include <vector>

using sensor::ProtocolParser;

static std::vector<uint8_t> frame(uint32_t timestamp, int32_t raw) {
    std::vector<uint8_t> bytes(11);
    for (int i=0;i<4;++i) bytes[i]=static_cast<uint8_t>(timestamp>>(8*i));
    const uint32_t bits=static_cast<uint32_t>(raw);
    for (int i=0;i<4;++i) bytes[4+i]=static_cast<uint8_t>(bits>>(8*i));
    bytes[8]=ProtocolParser::calculateCrc8(bytes.data(),8);
    bytes[9]=0xAA; bytes[10]=0x55;
    return bytes;
}

int main() {
    const auto low = std::numeric_limits<int32_t>::min();
    const auto high = std::numeric_limits<int32_t>::max();
    // BF-RPI-C03: a full read must still complete the previous partial frame.
    constexpr std::size_t block = 4096;
    for (std::size_t split = 1; split < 11; ++split) {
        ProtocolParser stream;
        std::vector<uint8_t> bytes;
        for (uint32_t i = 0; i < 374; ++i) {
            const auto packet = frame(i, i % 2 ? high : low);
            bytes.insert(bytes.end(), packet.begin(), packet.end());
        }
        stream.feed(bytes.data(), split);
        stream.feed(bytes.data() + split, block);
        const auto complete = (split + block) / 11;
        for (std::size_t i = 0; i < complete; ++i) {
            const auto item = stream.takeFrame();
            assert(item && item->timestampMs == i);
            assert(item->rawValue == (i % 2 ? high : low));
            assert(item->crc == bytes[i * 11 + 8]);
        }
        assert(!stream.takeFrame());
        stream.feed(bytes.data() + split + block, bytes.size() - split - block);
        for (std::size_t i = complete; i < 374; ++i) {
            const auto item = stream.takeFrame();
            assert(item && item->timestampMs == i);
            assert(item->rawValue == (i % 2 ? high : low));
        }
        assert(!stream.takeFrame());
        assert(stream.discardedByteCount() == 0 && stream.crcErrorCount() == 0);
        assert(stream.droppedFrameCount() == 0);
    }

    // No marker in the first block. The next block ends with part of a bad CRC
    // followed by a valid frame in the final block.
    {
        ProtocolParser stream;
        std::vector<uint8_t> bytes(block * 2 - 5, 0);
        auto bad = frame(17, 1);
        bad[8] ^= 1;
        bytes.insert(bytes.end(), bad.begin(), bad.end());
        const auto valid = frame(0xFFFEu, -1);
        bytes.insert(bytes.end(), valid.begin(), valid.end());
        stream.feed(bytes.data(), bytes.size());
        const auto recovered = stream.takeFrame();
        assert(recovered && recovered->timestampMs == 0xFFFEu && recovered->rawValue == -1);
        assert(!stream.takeFrame());
        assert(stream.crcErrorCount() == 1);
        assert(stream.discardedByteCount() == bytes.size() - valid.size());
        assert(stream.droppedFrameCount() == 0);
    }

    // A single oversized read uses the same newest-window policy as
    // repeated reads. Queue drops are not synchronization errors.
    {
        ProtocolParser stream;
        std::vector<uint8_t> bytes;
        constexpr auto total = ProtocolParser::MaximumQueuedFrames + 7;
        for (uint32_t i = 0; i < total; ++i) {
            const auto packet = frame(i, -1);
            bytes.insert(bytes.end(), packet.begin(), packet.end());
        }
        stream.feed(bytes.data(), bytes.size());
        assert(stream.droppedFrameCount() == 7);
        assert(stream.discardedByteCount() == 0 && stream.crcErrorCount() == 0);
        for (uint32_t i = 7; i < total; ++i) {
            const auto item = stream.takeFrame();
            assert(item && item->timestampMs == i && item->rawValue == -1);
        }
        assert(!stream.takeFrame());
    }

    for (const int32_t raw : {low, high}) {
        const auto packet = frame(123u, raw);
        for (std::size_t split = 1; split < packet.size(); ++split) {
            ProtocolParser fragmented;
            fragmented.feed(packet.data(), split);
            assert(!fragmented.takeFrame());
            fragmented.feed(packet.data() + split, packet.size() - split);
            const auto result = fragmented.takeFrame();
            assert(result && result->timestampMs == 123u && result->rawValue == raw);
            assert(!fragmented.takeFrame() && fragmented.crcErrorCount() == 0);
            assert(fragmented.discardedByteCount() == 0 && fragmented.droppedFrameCount() == 0);
        }
    }
    auto pair = frame(124u, low);
    const auto nextFrame = frame(125u, high);
    pair.insert(pair.end(), nextFrame.begin(), nextFrame.end());
    for (std::size_t split = 1; split < pair.size(); ++split) {
        ProtocolParser fragmented;
        fragmented.feed(pair.data(), split);
        auto first = fragmented.takeFrame();
        if (split < 11) assert(!first);
        else assert(first && first->timestampMs == 124u && first->rawValue == low);
        fragmented.feed(pair.data() + split, pair.size() - split);
        if (!first) first = fragmented.takeFrame();
        const auto second = fragmented.takeFrame();
        assert(first && first->timestampMs == 124u && first->rawValue == low);
        assert(second && second->timestampMs == 125u && second->rawValue == high);
        assert(!fragmented.takeFrame() && fragmented.crcErrorCount() == 0);
        assert(fragmented.discardedByteCount() == 0 && fragmented.droppedFrameCount() == 0);
    }

    ProtocolParser parser;
    auto good=frame(0x12345678u,-123456);
    parser.feed(good.data(),4);
    assert(!parser.takeFrame());
    parser.feed(good.data()+4,good.size()-4);
    auto parsed=parser.takeFrame();
    assert(parsed && parsed->timestampMs==0x12345678u && parsed->rawValue==-123456);

    // Noise before a valid frame must be discarded while preserving synchronization.
    const uint8_t noise[]={0x00,0xFF,0x12,0xAA};
    parser.feed(noise,sizeof(noise));
    auto second=frame(42,987);
    parser.feed(second.data(),second.size());
    parsed=parser.takeFrame();
    assert(parsed && parsed->timestampMs==42 && parsed->rawValue==987);
    assert(parser.discardedByteCount()>=sizeof(noise));

    // A corrupted CRC is rejected; the next intact frame is still recovered.
    auto corrupt=frame(77,111);
    corrupt[5]^=0x40;
    parser.feed(corrupt.data(),corrupt.size());
    parser.feed(second.data(),second.size());
    parsed=parser.takeFrame();
    assert(parsed && parsed->timestampMs==42);
    assert(parser.crcErrorCount()>=1);

    // Multiple frames in one read are delivered in order.
    auto third=frame(43,-1);
    std::vector<uint8_t> batch=second;
    batch.insert(batch.end(),third.begin(),third.end());
    parser.feed(batch.data(),batch.size());
    parsed=parser.takeFrame(); assert(parsed && parsed->timestampMs==42);
    parsed=parser.takeFrame(); assert(parsed && parsed->timestampMs==43 && parsed->rawValue==-1);

    parser.reset();
    assert(!parser.takeFrame());
    assert(parser.crcErrorCount() == 0);
    assert(parser.discardedByteCount() == 0);
    parser.feed(nullptr, 0);
    assert(!parser.takeFrame());

    // BF-025/BF-026: repeated feed without a consumer retains a bounded
    // newest-frame window, in wire order. Explicit checks also run in Release.
    constexpr uint32_t capacity = static_cast<uint32_t>(ProtocolParser::MaximumQueuedFrames);
    static_assert(capacity == 1024, "review queue policy before changing capacity");
    constexpr uint32_t count = 3 * capacity;
    for (uint32_t i = 1; i <= count; ++i) {
        const auto packet = frame(i, 0);
        parser.feed(packet.data(), packet.size());
    }
    if (parser.droppedFrameCount() != count - capacity) std::abort();
    for (uint32_t expected = count - capacity + 1; expected <= count; ++expected) {
        const auto next = parser.takeFrame();
        if (!next || next->timestampMs != expected) {
            std::cerr << "BF-025: bounded FIFO newest window violated\n";
            std::abort();
        }
    }
    if (parser.takeFrame()) std::abort();
    parser.reset();
    if (parser.droppedFrameCount() != 0) std::abort();
    parser.feed(good.data(), good.size());
    const auto recovered = parser.takeFrame();
    if (!recovered || recovered->timestampMs != 0x12345678u || parser.droppedFrameCount() != 0) std::abort();

    std::cout << "protocol_parser_regression: PASS\n";
}
