// Bytes to scans: what the boards measured, as they send it.
#pragma once

#include <magarray/frames.hpp>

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

/// The axes x, y, z with such a number, which says no more than that the field is stronger than
/// 3.4 gauss.
constexpr std::bitset<3> ambiguous_axes(const Counts& reading) {
    std::bitset<3> axes;
    for (std::size_t axis = 0; axis < reading.size(); ++axis) {
        axes[axis] = reading[axis] >= kAmbiguousCount || reading[axis] <= -kAmbiguousCount;
    }
    return axes;
}

constexpr bool is_ambiguous(const Counts& reading) {
    return ambiguous_axes(reading).any();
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

/// What a reading is. Only the scans around it can tell.
enum class ReadingKind : std::uint8_t {
    repeated,  ///< the one of the scan before, sent again
    torn,      ///< partly of the scan before, partly new. The next scan has the new one whole
    whole,     ///< a new measurement
};

/// `before` and `after` are what the same sensor has in the scans next to that of `reading`.
ReadingKind kind_of(const Counts& before, const Counts& reading, const Counts& after);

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
