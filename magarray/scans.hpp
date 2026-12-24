// Bytes to scans: what the boards measured, as they send it.
#pragma once

#include <magarray/frames.hpp>

#include <algorithm>
#include <array>
#include <bitset>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <ratio>
#include <span>
#include <vector>

namespace magarray {

constexpr std::size_t kSensors = 25;

/// A moment on the PC's steady clock.
using Time = std::chrono::steady_clock::time_point;

/// 8000 counts are 1 gauss (100 uT). docs/protocol.md says how this is known.
constexpr double kCountsPerGauss = 8000;

/// The clock of a board, which begins at 0 when the board starts.
struct BoardClock {
    using duration = std::chrono::duration<std::int64_t, std::ratio<1, 960>>;
    using rep = duration::rep;
    using period = duration::period;
    using time_point = std::chrono::time_point<BoardClock>;
};

/// A moment on the board's clock. It cannot be mixed up with one on the PC's.
using BoardTime = BoardClock::time_point;

/// The time from one scan to the next.
constexpr BoardClock::duration kScanPeriod{12};

/// One reading: x, y, z along the sensor's own axes.
using Counts = std::array<std::int16_t, 3>;

/// From this size on (3.4 gauss) a number has two meanings. The chips count up to 32768, and the
/// board multiplies that by 8000 / 6842. What no longer fits into 16 bits comes out 65536 lower or
/// higher, with the other sign.
constexpr int kAmbiguousCount = 65536 - 32768 * 8000 / 6842;

/// A reading with such a number says no more than that the field is stronger than 3.4 gauss.
constexpr bool is_ambiguous(const Counts& reading) {
    return std::ranges::any_of(
        reading, [](int count) { return count >= kAmbiguousCount || count <= -kAmbiguousCount; });
}

/// The 25 readings that a board sends together.
///
/// The board does not wait for its sensors: it sends the last reading of each, so that most readings
/// come twice.
struct Scan {
    std::uint8_t board;    ///< the id that the board gives itself
    std::uint8_t channel;  ///< the central board's socket, counted from 1
    Time arrival;          ///< when its last byte was there
    BoardTime time;
    std::array<Counts, kSensors> readings;
    std::bitset<kSensors> updated;  ///< the readings that differ from those in the scan before
};

/// What came over the line, and what of it was of no use.
struct LineReport {
    FrameErrors frames;
    std::uint64_t bytes = 0;
    std::uint64_t scans = 0;
    std::uint64_t malformed_scans = 0;
    std::uint64_t other_messages = 0;
    std::uint64_t lost_scans = 0;  ///< missing between two scans of a board, by its clock
    std::uint64_t restarts = 0;    ///< a board's clock went back
};

/// Takes a stream in pieces of any size, from any number of boards.
class ScanDecoder {
public:
    /// The scans that these bytes complete, in the order of the stream. `arrival` is the time at
    /// which all of the bytes were there.
    std::vector<Scan> decode(Time arrival, std::span<const std::byte> bytes);

    LineReport report() const;

private:
    void compare_with_last(Scan& scan);

    FrameParser parser_;
    std::vector<Scan> last_;  // of each board
    LineReport report_;       // without `frames`, which the parser counts
};

}  // namespace magarray
