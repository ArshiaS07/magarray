// magarray-info: what is in a recording, and how each sensor did.

#include "arguments.hpp"
#include "recording.hpp"

#include <magarray/monitor.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <format>
#include <map>
#include <optional>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <vector>

using namespace magarray;
using namespace std::chrono_literals;

namespace {

constexpr std::string_view kUsage = "usage: magarray-info [--counts-per-gauss 8000] FILE.bsr";
constexpr double kMicroteslaPerGauss = 100;

struct Options {
    std::string file;
    double counts_per_gauss = kCountsPerGauss;
};

std::optional<Options> parse(std::span<char*> arguments) {
    Options options;
    for (std::size_t i = 1; i < arguments.size(); ++i) {
        const std::string_view argument = arguments[i];
        if (argument == "--counts-per-gauss" && i + 1 < arguments.size()) {
            const auto number = positive_number(arguments[++i]);
            if (!number) {
                return std::nullopt;
            }
            options.counts_per_gauss = *number;
        } else if (options.file.empty() && !argument.starts_with("--")) {
            options.file = argument;
        } else {
            return std::nullopt;
        }
    }
    return options.file.empty() ? std::nullopt : std::optional(options);
}

/// The scans in equal parts of up to 5 s, which is what the monitor wants.
std::vector<std::span<const Scan>> parts_of(std::span<const Scan> scans) {
    const Time start = scans.front().arrival;
    const auto length = scans.back().arrival - start;
    const auto parts = length / 5s + 1;
    return std::views::iota(0, parts) | std::views::transform([=](auto part) {
               return between(scans, start + length * part / parts,
                              start + length * (part + 1) / parts);
           }) |
           std::ranges::to<std::vector>();
}

/// One sensor over a whole recording.
struct Summary {
    std::size_t readings = 0;
    int largest = 0;  ///< counts

    // By part of the recording:
    std::array<std::vector<double>, 3> noise;  ///< counts rms, where the field did not change
    std::map<std::string, int> findings;       ///< and in how many parts
};

std::array<Summary, kSensors> summarize(std::span<const Scan> scans) {
    std::array<Summary, kSensors> summaries;
    for (const Scan& scan : scans) {
        for (std::size_t sensor = 0; sensor < kSensors; ++sensor) {
            Summary& summary = summaries[sensor];
            summary.readings += scan.updated[sensor] ? 1 : 0;
            for (const int count : scan.readings[sensor]) {
                summary.largest = std::max(summary.largest, std::abs(count));
            }
        }
    }
    for (const std::span<const Scan> part : parts_of(scans)) {
        const BoardCheck board = check_board(part);
        for (auto&& [summary, check] : std::views::zip(summaries, board.sensors)) {
            if (check.at_rest) {
                for (auto&& [all, noise] : std::views::zip(summary.noise, check.noise)) {
                    all.push_back(noise);
                }
            }
            if (check.state != SensorState::ok) {
                ++summary.findings[to_string(check)];
            }
        }
    }
    return summaries;
}

/// "0.46", or "-" if there are no values.
std::string median(std::vector<double> values, double unit) {
    if (values.empty()) {
        return "-";
    }
    const auto middle = values.begin() + std::ssize(values) / 2;
    std::ranges::nth_element(values, middle);
    return std::format("{:.2f}", *middle * unit);
}

void print_board(int board, std::span<const Scan> scans, double microtesla_per_count) {
    const std::chrono::duration<double> length = scans.back().arrival - scans.front().arrival;
    const std::size_t parts = parts_of(scans).size();
    std::println("\nboard {} on channel {}: {} scans in {:.1f} s, judged in {} part{}", board,
                 scans.front().channel, scans.size(), length.count(), parts, parts == 1 ? "" : "s");
    std::println("\nsensor  readings   noise at rest [uT]   largest");
    std::println("         per s       x     y     z       [uT]");
    for (const auto& [sensor, summary] : std::views::enumerate(summarize(scans))) {
        std::print("{:6}  {:7.1f}  ", sensor,
                   static_cast<double>(summary.readings) / length.count());
        for (const auto& noise : summary.noise) {
            std::print("{:>6}", median(noise, microtesla_per_count));
        }
        std::print("  {:8.1f}", summary.largest * microtesla_per_count);
        for (const auto& [finding, times] : summary.findings) {
            std::print("   {} in {}", finding, times);
        }
        std::println("");
    }
}

}  // namespace

int main(int argc, char** argv) {
    const auto options = parse({argv, static_cast<std::size_t>(argc)});
    if (!options) {
        std::println(stderr, "{}", kUsage);
        return 2;
    }
    auto recording = Recording::open(options->file);
    if (!recording) {
        std::println(stderr, "{}", recording.error());
        return 1;
    }

    const LineReport report = recording->report();
    std::println("{}", options->file);
    std::println("started {:%F %T} UTC",
                 std::chrono::floor<std::chrono::seconds>(recording->file().started_at()));
    std::println("{}", recording->file().note());
    std::println("{} bytes, {} scans", report.bytes, report.scans);
    std::println("lost scans {}, restarts {}, checksum errors {}, malformed {}, other messages {}",
                 report.lost_scans, report.restarts, report.frames.checksum,
                 report.frames.malformed + report.malformed_scans, report.other_messages);
    std::println("bytes outside of any message {}, bytes after the last whole read {}",
                 report.frames.skipped_bytes, recording->unread_bytes());
    if (report.scans == 0) {
        std::println("\nNo board: check the wires, the ground and the board's power supply.");
    }
    for (const auto& [board, scans] : recording->boards()) {
        print_board(board, scans, kMicroteslaPerGauss / options->counts_per_gauss);
    }
    return 0;
}
