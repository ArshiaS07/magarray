#include <magarray/scans.hpp>

#include <magarray/little_endian.hpp>

#include <algorithm>
#include <optional>
#include <ranges>
#include <span>

namespace magarray {
namespace {

constexpr std::uint8_t kScanType = 0x54;
constexpr std::size_t kTimeSize = 4;
constexpr std::size_t kRecordSize = 9;  // sensor (1), x, y, z (2 each), and 2 bytes of no use here
constexpr std::size_t kScanSize = kTimeSize + kSensors * kRecordSize;
static_assert(kScanSize == kLongestPayload);

/// A scan without its arrival and what is new in it, or nothing if the payload is no scan.
std::optional<Scan> read_scan(const Frame& frame) {
    if (frame.payload.size() != kScanSize) {
        return std::nullopt;
    }
    const BoardClock::duration ticks(read_little_endian<std::uint32_t>(frame.payload));
    Scan scan{.board = frame.board,
              .channel = frame.channel,
              .arrival = {},
              .time = BoardTime(ticks),
              .readings = {},
              .updated = {}};
    std::bitset<kSensors> seen;
    for (const std::span<const std::byte> record :
         frame.payload.subspan(kTimeSize) | std::views::chunk(kRecordSize)) {
        const auto sensor = std::to_integer<std::size_t>(record[0]);
        if (sensor >= kSensors || seen[sensor]) {
            return std::nullopt;
        }
        seen.set(sensor);
        const auto count = [&](std::size_t position) {
            return read_little_endian<std::int16_t>(record.subspan(position));
        };
        scan.readings[sensor] = {count(1), count(3), count(5)};
    }
    return scan;
}

}  // namespace

/// The board reads x, y, z in this order. A measurement that becomes ready in between leaves an old
/// x beside a new z, and in the next scan a new x beside the same z. y is new in one of the two.
ReadingKind kind_of(const Counts& before, const Counts& reading, const Counts& after) {
    if (reading == before) {
        return ReadingKind::repeated;
    }
    const bool x_is_old = reading[0] == before[0];
    const bool z_was_new = after[2] == reading[2];
    const bool y_changed_once = reading[1] == before[1] || after[1] == reading[1];
    const bool is_completed = after != reading;
    return x_is_old && z_was_new && y_changed_once && is_completed ? ReadingKind::torn
                                                                   : ReadingKind::whole;
}

std::vector<Scan> ScanDecoder::decode(Time arrival, std::span<const std::byte> bytes) {
    report_.bytes += bytes.size();
    std::vector<Scan> scans;
    for (const Frame& frame : parser_.parse(bytes)) {
        if (frame.type != kScanType) {
            ++report_.other_messages;
        } else if (auto scan = read_scan(frame)) {
            ++report_.scans;
            scan->arrival = arrival;
            compare_with_last(*scan);
            scans.push_back(*scan);
        } else {
            ++report_.malformed_scans;
        }
    }
    return scans;
}

LineReport ScanDecoder::report() const {
    LineReport report = report_;
    report.frames = parser_.errors();
    return report;
}

/// Carries the time past the end of its 32 bits, and finds what is new and what is missing.
void ScanDecoder::compare_with_last(Scan& scan) {
    const auto last = std::ranges::find(last_, scan.board, &Scan::board);
    if (last == last_.end()) {
        last_.push_back(scan);
        return;
    }
    // The difference modulo 2^32, read as a signed number, is right for steps of up to 25 days.
    const BoardClock::duration step(
        static_cast<std::int32_t>(static_cast<std::uint32_t>((scan.time - last->time).count())));
    if (step < BoardClock::duration::zero()) {
        ++report_.restarts;
    } else {
        scan.time = last->time + step;
        if (step > kScanPeriod) {
            report_.lost_scans += static_cast<std::uint64_t>(step / kScanPeriod - 1);
        }
    }
    for (std::size_t sensor = 0; sensor < kSensors; ++sensor) {
        scan.updated[sensor] = scan.readings[sensor] != last->readings[sensor];
    }
    *last = scan;
}

}  // namespace magarray
