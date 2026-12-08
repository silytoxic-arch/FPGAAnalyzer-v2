#pragma once

#include "analysis/analyzer.h"
#include "core/source.h"
#include "parser/design_parser.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace fpga::analysis {

struct CachedFileAnalysis {
    AnalysisResult result;
    std::vector<parser::DesignUnitInfo> bound;
    std::optional<core::SourceFile> preprocessedVhdl;
};

struct DiskReportCacheEntry {
    int exitCode{0};
    std::string payload;
};

// Computes a deterministic 64-bit FNV-1a fingerprint over source content + analysis options.
[[nodiscard]] std::uint64_t computeFileCacheKey(
    const core::SourceFile& source,
    const AnalysisOptions& options);

// Computes a deterministic 64-bit fingerprint over all project HDL inputs, include headers,
// constraints, waivers, baseline/comparison files, options, and report format.
[[nodiscard]] std::optional<std::uint64_t> computeProjectDiskFingerprint(
    const std::vector<std::filesystem::path>& inputs,
    const AnalysisOptions& options,
    std::string_view format,
    std::string_view failOn,
    bool failOnRegression,
    const std::optional<std::filesystem::path>& baselinePath,
    const std::optional<std::filesystem::path>& compareReportPath);

[[nodiscard]] std::optional<DiskReportCacheEntry> tryLoadDiskReportCache(
    const std::filesystem::path& cacheDir,
    std::uint64_t fingerprint,
    std::string_view format);

void saveDiskReportCache(
    const std::filesystem::path& cacheDir,
    std::uint64_t fingerprint,
    std::string_view format,
    const DiskReportCacheEntry& entry);

// Thread-safe in-memory per-file cache for instantaneous re-analysis when only a subset
// of files in a large FPGA project changes (e.g., GUI interactive editing / re-run).
class IncrementalAnalysisCache {
public:
    static IncrementalAnalysisCache& global();

    [[nodiscard]] std::optional<CachedFileAnalysis> lookup(
        const std::filesystem::path& file, std::uint64_t key) const;

    void store(const std::filesystem::path& file, std::uint64_t key,
               const CachedFileAnalysis& entry);

    void clear();
    [[nodiscard]] std::size_t size() const;

private:
    IncrementalAnalysisCache() = default;
};

} // namespace fpga::analysis
