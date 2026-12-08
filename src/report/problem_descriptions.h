#pragma once
#include "analysis/analyzer.h"
#include <iosfwd>
#include <span>
#include <string>
#include <string_view>
namespace fpga::report {
// Binary OOXML document; only the explicitly selected diagnostic indices are
// included. Excerpts use immutable analysis-time physical source snapshots.
void writeProblemDescriptions(const analysis::AnalysisResult&, std::span<const std::size_t>, std::ostream&);

// Returns valid UTF-8 text; if raw is not valid UTF-8, attempts GB18030/GBK
// decoding before falling back to raw bytes.
[[nodiscard]] std::string decodeSourceToUtf8(std::string_view raw);
}
