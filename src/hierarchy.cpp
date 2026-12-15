#include "cachescope/hierarchy.hpp"
#include "cachescope/trace.hpp"

#include <stdexcept>

namespace cachescope {

CacheHierarchy::CacheHierarchy(HierarchyConfig config) : config_(std::move(config)) {
    if (config_.levels.empty()) throw std::invalid_argument("A hierarchy needs at least one cache level");
    if (config_.memory_latency_cycles <= 0.0) throw std::invalid_argument("Memory latency must be positive");
    caches_.reserve(config_.levels.size());
    stats_.levels.resize(config_.levels.size());
    for (const auto& level : config_.levels) {
        if (level.hit_latency_cycles <= 0.0) throw std::invalid_argument("Cache hit latency must be positive");
        caches_.emplace_back(level.cache);
    }
}

void CacheHierarchy::access_level(std::size_t level, std::uint64_t address, AccessType type,
                                  double& latency) {
    latency += config_.levels[level].hit_latency_cycles;
    const auto result = caches_[level].access(address, type);

    if (!result.hit) {
        if (level + 1 < caches_.size()) {
            access_level(level + 1, address, type, latency);
        } else {
            const auto bytes = config_.levels[level].cache.line_size_bytes;
            ++stats_.memory_reads;
            stats_.memory_bytes_read += bytes;
            latency += config_.memory_latency_cycles;
        }
    }

    // A dirty victim is propagated to the next level. At the last level it
    // becomes a write to main memory. This models write-back, write-allocate.
    if (result.wrote_back) {
        if (level + 1 < caches_.size()) {
            access_level(level + 1,
                         result.evicted_line_address * config_.levels[level].cache.line_size_bytes,
                         AccessType::Write, latency);
        } else {
            ++stats_.memory_writes;
            stats_.memory_bytes_written += config_.levels[level].cache.line_size_bytes;
            latency += config_.memory_latency_cycles;
        }
    }
}

void CacheHierarchy::access(std::uint64_t address, AccessType type) {
    double latency = 0.0;
    access_level(0, address, type, latency);
    ++stats_.total_accesses;
    stats_.total_access_latency_cycles += latency;
    for (std::size_t i = 0; i < caches_.size(); ++i) stats_.levels[i] = caches_[i].stats();
}

void CacheHierarchy::run(const std::vector<MemoryAccess>& trace) {
    for (const auto& item : trace) access(item.address, item.type);
}

void CacheHierarchy::reset() {
    for (auto& cache : caches_) cache.reset();
    stats_ = HierarchyStats{};
    stats_.levels.resize(caches_.size());
}

} // namespace cachescope
