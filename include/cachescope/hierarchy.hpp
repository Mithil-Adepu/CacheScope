#pragma once

#include "cachescope/cache.hpp"
#include "cachescope/trace.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace cachescope {

struct CacheLevelConfig {
    CacheConfig cache;
    double hit_latency_cycles{1.0};
};

struct HierarchyConfig {
    std::vector<CacheLevelConfig> levels;
    double memory_latency_cycles{120.0};
};

struct HierarchyStats {
    std::vector<CacheStats> levels;
    std::uint64_t memory_reads{0};
    std::uint64_t memory_writes{0};
    std::uint64_t memory_bytes_read{0};
    std::uint64_t memory_bytes_written{0};
    std::uint64_t total_accesses{0};
    double total_access_latency_cycles{0.0};

    [[nodiscard]] double average_access_latency_cycles() const noexcept {
        return total_accesses == 0 ? 0.0 : total_access_latency_cycles / total_accesses;
    }
};

class CacheHierarchy {
public:
    explicit CacheHierarchy(HierarchyConfig config);
    void access(std::uint64_t byte_address, AccessType type);
    void run(const std::vector<MemoryAccess>& trace);
    void reset();

    [[nodiscard]] const HierarchyStats& stats() const noexcept { return stats_; }
    [[nodiscard]] const HierarchyConfig& config() const noexcept { return config_; }

private:
    HierarchyConfig config_;
    std::vector<Cache> caches_;
    HierarchyStats stats_;

    void access_level(std::size_t level, std::uint64_t byte_address, AccessType type,
                      double& access_latency);
};

} // namespace cachescope
