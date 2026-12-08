#include "analysis/analysis_cache.h"
#include "core/application_info.h"
#include "core/platform_path.h"

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <mutex>
#include <set>
#include <sstream>
#include <unordered_map>

namespace fpga::analysis {
namespace {

void hashBytes(std::uint64_t& h, std::string_view data) noexcept {
    for (const unsigned char c : data) {
        h ^= c;
        h *= 1099511628211ULL;
    }
    h ^= 0xffU;
    h *= 1099511628211ULL;
}

struct CacheEntry {
    std::uint64_t key{0};
    CachedFileAnalysis data;
};

struct CacheStorage {
    mutable std::mutex mutex;
    std::unordered_map<std::string, CacheEntry> entries;
};

CacheStorage& storage() {
    static CacheStorage instance;
    return instance;
}

} // namespace

std::uint64_t computeFileCacheKey(
    const core::SourceFile& source,
    const AnalysisOptions& options) {
    std::uint64_t h = 14695981039346656037ULL;
    hashBytes(h, core::pathToGenericUtf8(source.path()));
    hashBytes(h, source.content());
    hashBytes(h, std::to_string(static_cast<int>(source.language())));
    hashBytes(h, options.standardId);
    if (options.topModule) hashBytes(h, *options.topModule);
    hashBytes(h, options.countOnly ? "1" : "0");
    hashBytes(h, options.mandatoryOnly ? "1" : "0");
    hashBytes(h, std::to_string(static_cast<int>(options.powerOnPolicy.technology)));
    hashBytes(h, !options.powerOnPolicy.acceptInitialBlocks ? "u" :
                 (*options.powerOnPolicy.acceptInitialBlocks ? "1" : "0"));
    for (const auto& inc : options.includeDirectories) hashBytes(h, core::pathToGenericUtf8(inc));
    for (const auto& def : options.defines) hashBytes(h, def);
    for (const auto& dis : options.disabledRules) hashBytes(h, dis);
    for (const auto& bb : options.blackBoxes) hashBytes(h, bb);
    return h;
}

IncrementalAnalysisCache& IncrementalAnalysisCache::global() {
    static IncrementalAnalysisCache instance;
    return instance;
}

std::optional<CachedFileAnalysis> IncrementalAnalysisCache::lookup(
    const std::filesystem::path& file, std::uint64_t key) const {
    auto& st = storage();
    std::lock_guard lock(st.mutex);
    const auto it = st.entries.find(core::pathToGenericUtf8(file.lexically_normal()));
    if (it == st.entries.end() || it->second.key != key) return std::nullopt;
    return it->second.data;
}

void IncrementalAnalysisCache::store(
    const std::filesystem::path& file, std::uint64_t key,
    const CachedFileAnalysis& entry) {
    auto& st = storage();
    std::lock_guard lock(st.mutex);
    if (st.entries.size() > 2048) st.entries.clear();
    st.entries[core::pathToGenericUtf8(file.lexically_normal())] = CacheEntry{key, entry};
}

void IncrementalAnalysisCache::clear() {
    auto& st = storage();
    std::lock_guard lock(st.mutex);
    st.entries.clear();
}

std::size_t IncrementalAnalysisCache::size() const {
    auto& st = storage();
    std::lock_guard lock(st.mutex);
    return st.entries.size();
}

namespace {

bool hashFileContents(std::uint64_t& h, const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    hashBytes(h, core::pathToGenericUtf8(path.lexically_normal()));
    char buf[8192];
    while (in) {
        in.read(buf, sizeof(buf));
        const auto got = in.gcount();
        if (got > 0) hashBytes(h, std::string_view(buf, static_cast<std::size_t>(got)));
    }
    return true;
}

std::string hexFingerprint(std::uint64_t fp) {
    std::ostringstream ss;
    ss << std::hex << std::setfill('0') << std::setw(16) << fp;
    return ss.str();
}

std::filesystem::path diskCacheFilePath(const std::filesystem::path& cacheDir,
                                        std::uint64_t fingerprint,
                                        std::string_view format) {
    return cacheDir / (hexFingerprint(fingerprint) + "_" + std::string(format) + ".cache");
}

} // namespace

std::optional<std::uint64_t> computeProjectDiskFingerprint(
    const std::vector<std::filesystem::path>& inputs,
    const AnalysisOptions& options,
    std::string_view format,
    std::string_view failOn,
    bool failOnRegression,
    const std::optional<std::filesystem::path>& baselinePath,
    const std::optional<std::filesystem::path>& compareReportPath) {
    std::uint64_t h = 14695981039346656037ULL;
    const auto info = application_info();
    hashBytes(h, info.version);
    hashBytes(h, format);
    hashBytes(h, failOn);
    hashBytes(h, failOnRegression ? "1" : "0");
    hashBytes(h, options.standardId);
    if (options.topModule) hashBytes(h, *options.topModule);
    hashBytes(h, options.countOnly ? "1" : "0");
    hashBytes(h, options.mandatoryOnly ? "1" : "0");
    hashBytes(h, std::to_string(static_cast<int>(options.fsmOptimizationPriority)));
    hashBytes(h, std::to_string(static_cast<int>(options.powerOnPolicy.technology)));
    hashBytes(h, !options.powerOnPolicy.acceptInitialBlocks ? "u" :
                 (*options.powerOnPolicy.acceptInitialBlocks ? "1" : "0"));
    for (const auto& d : options.defines) hashBytes(h, d);
    for (const auto& dis : options.disabledRules) hashBytes(h, dis);
    for (const auto& bb : options.blackBoxes) hashBytes(h, bb);
    for (const auto& ex : options.excludePatterns) hashBytes(h, ex);
    for (const auto& ov : options.severityOverrides) {
        hashBytes(h, ov.ruleId);
        hashBytes(h, std::to_string(static_cast<int>(ov.severity)));
    }
    for (const auto& w : options.waivers) {
        hashBytes(h, w.ruleId);
        hashBytes(h, w.filePattern);
        hashBytes(h, w.reason);
        hashBytes(h, w.author);
        hashBytes(h, w.approver);
        hashBytes(h, w.createdAt);
        if (w.line) hashBytes(h, std::to_string(*w.line));
        if (w.signal) hashBytes(h, *w.signal);
    }

    // Collect & hash all HDL inputs deterministically
    std::vector<std::filesystem::path> files;
    std::set<std::filesystem::path> seen;
    std::error_code ec;
    for (const auto& input : inputs) {
        if (std::filesystem::is_regular_file(input, ec)) {
            if (Analyzer::languageFromPath(input) != core::HdlLanguage::Unknown && seen.insert(input).second) {
                files.push_back(input);
            }
        } else if (std::filesystem::is_directory(input, ec)) {
            std::vector<std::filesystem::path> dirFiles;
            for (const auto& ent : std::filesystem::recursive_directory_iterator(
                     input, std::filesystem::directory_options::skip_permission_denied, ec)) {
                if (ent.is_regular_file(ec) &&
                    Analyzer::languageFromPath(ent.path()) != core::HdlLanguage::Unknown) {
                    dirFiles.push_back(ent.path());
                }
            }
            std::ranges::sort(dirFiles);
            for (const auto& f : dirFiles) {
                if (seen.insert(f).second) files.push_back(f);
            }
        } else {
            return std::nullopt;
        }
    }
    if (files.empty()) return std::nullopt;
    for (const auto& f : files) {
        if (!hashFileContents(h, f)) return std::nullopt;
    }

    // Hash headers in include directories so `include edits always invalidate cache
    for (const auto& incDir : options.includeDirectories) {
        hashBytes(h, core::pathToGenericUtf8(incDir));
        if (!std::filesystem::is_directory(incDir, ec)) continue;
        std::vector<std::filesystem::path> headers;
        for (const auto& ent : std::filesystem::recursive_directory_iterator(
                 incDir, std::filesystem::directory_options::skip_permission_denied, ec)) {
            if (ent.is_regular_file(ec) &&
                Analyzer::languageFromPath(ent.path()) != core::HdlLanguage::Unknown) {
                headers.push_back(ent.path());
            }
        }
        std::ranges::sort(headers);
        for (const auto& hf : headers) {
            if (!hashFileContents(h, hf)) return std::nullopt;
        }
    }

    for (const auto& cf : options.constraintFiles) {
        if (!hashFileContents(h, cf)) return std::nullopt;
    }
    if (baselinePath && !hashFileContents(h, *baselinePath)) return std::nullopt;
    if (compareReportPath && !hashFileContents(h, *compareReportPath)) return std::nullopt;

    return h;
}

std::optional<DiskReportCacheEntry> tryLoadDiskReportCache(
    const std::filesystem::path& cacheDir,
    std::uint64_t fingerprint,
    std::string_view format) {
    const auto path = diskCacheFilePath(cacheDir, fingerprint, format);
    std::ifstream in(path, std::ios::binary);
    if (!in) return std::nullopt;
    std::string magic, fpLine, rcLine;
    if (!std::getline(in, magic) || magic != "FPGACACHE2") return std::nullopt;
    if (!std::getline(in, fpLine) || fpLine != hexFingerprint(fingerprint)) return std::nullopt;
    if (!std::getline(in, rcLine)) return std::nullopt;
    DiskReportCacheEntry entry;
    try {
        entry.exitCode = std::stoi(rcLine);
    } catch (...) {
        return std::nullopt;
    }
    std::ostringstream rest;
    rest << in.rdbuf();
    entry.payload = rest.str();
    return entry;
}

void saveDiskReportCache(
    const std::filesystem::path& cacheDir,
    std::uint64_t fingerprint,
    std::string_view format,
    const DiskReportCacheEntry& entry) {
    std::error_code ec;
    std::filesystem::create_directories(cacheDir, ec);
    if (ec) return;
    const auto path = diskCacheFilePath(cacheDir, fingerprint, format);
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) return;
    out << "FPGACACHE2\n" << hexFingerprint(fingerprint) << '\n' << entry.exitCode << '\n';
    out.write(entry.payload.data(), static_cast<std::streamsize>(entry.payload.size()));
}

} // namespace fpga::analysis
