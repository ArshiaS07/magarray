// The scans of a board as a table: text with commas, a row for each measurement.
//
// docs/table.md describes it.
#pragma once

#include <magarray/scans.hpp>

#include <cstdint>
#include <ostream>
#include <span>

/// The readings of a board, by what became of them.
struct Tally {
    std::uint64_t rows = 0;
    std::uint64_t clipped = 0;  ///< rows with an axis beyond 3.4 gauss
    std::uint64_t repeated = 0;
    std::uint64_t torn = 0;
};

/// The scans up to the first restart of the board, where its clock begins again.
std::span<const magarray::Scan> before_restart(std::span<const magarray::Scan> scans);

void write_header(std::ostream& out);

/// `scans` are those of one board, in their order.
Tally write_rows(std::ostream& out, std::span<const magarray::Scan> scans, double tesla_per_count);
