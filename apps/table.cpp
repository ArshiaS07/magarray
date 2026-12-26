#include "table.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <print>

using namespace magarray;

namespace {

/// The numbers of the sensors of board 1 begin here. Five bits are enough for the 25 of a board.
constexpr std::size_t kNumbersPerBoard = 32;

template <class TimePoint>
std::int64_t to_nanoseconds(TimePoint time) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(time.time_since_epoch()).count();
}

}  // namespace

std::span<const Scan> before_restart(std::span<const Scan> scans) {
    return {scans.begin(), std::ranges::is_sorted_until(scans, {}, &Scan::time)};
}

void write_header(std::ostream& out) {
    std::println(out, "sent [ns],received [ns],sensor,field_x [T],field_y [T],field_z [T],clipped");
}

Tally write_rows(std::ostream& out, std::span<const Scan> scans, double tesla_per_count) {
    Tally tally;
    for (std::size_t i = 0; i < scans.size(); ++i) {
        const Scan& scan = scans[i];
        // The first scan has none before it. Its readings may be old, and count as repeated.
        const Scan& before = scans[i == 0 ? i : i - 1];
        const Scan& after = scans[i + 1 == scans.size() ? i : i + 1];
        for (std::size_t sensor = 0; sensor < kSensors; ++sensor) {
            const Counts& reading = scan.readings[sensor];
            switch (kind_of(before.readings[sensor], reading, after.readings[sensor])) {
            case ReadingKind::repeated:
                ++tally.repeated;
                continue;
            case ReadingKind::torn:
                ++tally.torn;
                continue;
            case ReadingKind::whole:
                break;
            }
            const auto clipped = ambiguous_axes(reading);
            ++tally.rows;
            tally.clipped += clipped.any() ? 1 : 0;
            // Seven digits hold every count exactly: the largest is 4.095875e-04 T.
            std::println(out, "{},{},{},{:.7g},{:.7g},{:.7g},{}", to_nanoseconds(scan.time),
                         to_nanoseconds(scan.arrival), kNumbersPerBoard * scan.board + sensor,
                         reading[0] * tesla_per_count, reading[1] * tesla_per_count,
                         reading[2] * tesla_per_count, clipped.to_ulong());
        }
    }
    return tally;
}
