// Bytes to frames: finds the boards' messages in a stream of bytes and checks them.
//
// The central board puts every message into an envelope. docs/protocol.md describes both.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace magarray {

/// No frame has a longer payload. This is the one of a scan.
constexpr std::size_t kLongestPayload = 229;

/// One message of a sensor board, with its sums checked.
struct Frame {
    std::uint8_t type;
    std::uint8_t board;                  ///< the id that the board gives itself
    std::uint8_t channel;                ///< the central board's socket, counted from 1
    std::span<const std::byte> payload;  ///< valid until the parser gets more bytes
};

/// What a parser could not use.
struct FrameErrors {
    std::uint64_t checksum = 0;   ///< envelopes with a wrong sum
    std::uint64_t malformed = 0;  ///< envelopes with a right sum around something that is no frame
    std::uint64_t skipped_bytes = 0;  ///< bytes that belong to no envelope
};

/// Takes a stream in pieces of any size.
class FrameParser {
public:
    /// The frames that these bytes complete, in the order of the stream.
    std::vector<Frame> parse(std::span<const std::byte> bytes);

    const FrameErrors& errors() const { return errors_; }

private:
    std::vector<std::byte> buffer_;
    std::ptrdiff_t used_ = 0;  // bytes at the start of the buffer that are done with
    FrameErrors errors_;
};

}  // namespace magarray
