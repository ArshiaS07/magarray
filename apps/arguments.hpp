// The command line that the programs without a window share: [--counts-per-gauss 8000] FILE.bsr
#pragma once

#include <magarray/scans.hpp>

#include <optional>
#include <span>
#include <string>

struct Options {
    std::string file;
    double counts_per_gauss = magarray::kCountsPerGauss;
};

/// `arguments` are those of main. Nothing if they are not as above.
std::optional<Options> parse_options(std::span<char*> arguments);
