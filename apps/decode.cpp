// magarray-decode: a recording as a table, and what of it is not in the table.

#include "arguments.hpp"
#include "recording.hpp"
#include "table.hpp"

#include <chrono>
#include <cstddef>
#include <cstdio>
#include <iostream>
#include <print>

using namespace magarray;

namespace {

constexpr double kTeslaPerGauss = 1e-4;

using Seconds = std::chrono::duration<double>;

/// Lines of a name and a value, which are also YAML.
void print_report(Recording& recording, const Tally& tally) {
    const LineReport line = recording.report();
    std::println(stderr, "started: {:%F %T} UTC",
                 std::chrono::floor<std::chrono::seconds>(recording.file().started_at()));
    std::println(stderr, "scans: {}", line.scans);
    std::println(stderr, "lost scans: {}", line.lost_scans);
    std::println(stderr, "damaged messages: {}",
                 line.frames.checksum + line.frames.malformed + line.malformed_scans);
    std::println(stderr, "rows: {}", tally.rows);
    std::println(stderr, "clipped: {}", tally.clipped);
    std::println(stderr, "repeated: {}", tally.repeated);
    std::println(stderr, "torn: {}", tally.torn);
    if (recording.file().damaged()) {
        std::println(stderr, "unreadable bytes at the end: {}", recording.unread_bytes());
    }
}

}  // namespace

int main(int argc, char** argv) {
    const auto options = parse_options({argv, static_cast<std::size_t>(argc)});
    if (!options) {
        std::println(stderr,
                     "usage: magarray-decode [--counts-per-gauss 8000] FILE.bsr > TABLE.csv");
        return 2;
    }
    auto recording = Recording::open(options->file);
    if (!recording) {
        std::println(stderr, "{}", recording.error());
        return 1;
    }
    if (recording->boards().empty()) {
        std::println(stderr, "{}: no scan in {} bytes", options->file, recording->report().bytes);
        return 1;
    }

    write_header(std::cout);
    Tally total;
    for (const auto& [board, all] : recording->boards()) {
        const auto scans = before_restart(all);
        const Tally tally =
            write_rows(std::cout, scans, kTeslaPerGauss / options->counts_per_gauss);
        total.rows += tally.rows;
        total.clipped += tally.clipped;
        total.repeated += tally.repeated;
        total.torn += tally.torn;
        if (scans.size() < all.size()) {
            std::println(stderr, "board {} ends at its restart after [s]: {:.1f}", board,
                         Seconds(scans.back().arrival - scans.front().arrival).count());
        }
    }
    if (!std::cout.flush()) {
        std::println(stderr, "the table cannot be written, it is not complete");
        return 1;
    }
    print_report(*recording, total);
    return 0;
}
