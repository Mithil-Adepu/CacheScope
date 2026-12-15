#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace cachescope {

enum class AccessType { Read, Write };
enum class WritePolicy { WriteBack, WriteThrough };
enum class ReplacementPolicy { LRU, FIFO, Random };

struct CacheConfig {
    std::size_t capacity_bytes{32 * 1024};
    std::size_t line_size_bytes{64};
    std::size_t associativity{8};
    WritePolicy write_policy{WritePolicy::WriteBack};
    ReplacementPolicy replacement_policy{ReplacementPolicy::LRU};
    std::uint32_t random_seed{0xCACE5EEDu};
};

struct CacheStats {
    std::uint64_t reads{0};
    std::uint64_t writes{0};
    std::uint64_t read_hits{0};
    std::uint64_t write_hits{0};
    std::uint64_t read_misses{0};
    std::uint64_t write_misses{0};
    std::uint64_t evictions{0};
    std::uint64_t writebacks{0};

    [[nodiscard]] std::uint64_t accesses() const noexcept;
    [[nodiscard]] std::uint64_t hits() const noexcept;
    [[nodiscard]] std::uint64_t misses() const noexcept;
    [[nodiscard]] double hit_rate() const noexcept;
    [[nodiscard]] double miss_rate() const noexcept;
    [[nodiscard]] double amat(double hit_time_cycles, double miss_penalty_cycles) const noexcept;
};

struct AccessResult {
    bool hit{false};
    bool evicted{false};
    bool wrote_back{false};
    std::uint64_t evicted_line_address{0};
};

class Cache {
public:
    explicit Cache(CacheConfig config);
    AccessResult access(std::uint64_t byte_address, AccessType type);
    void reset();

    [[nodiscard]] const CacheConfig& config() const noexcept { return config_; }
    [[nodiscard]] const CacheStats& stats() const noexcept { return stats_; }
    [[nodiscard]] std::size_t set_count() const noexcept { return sets_.size(); }

private:
    struct Line {
        std::uint64_t tag{0};
        std::uint64_t line_address{0};
        bool valid{false};
        bool dirty{false};
        std::uint64_t last_used{0};
        std::uint64_t inserted_at{0};
    };

    CacheConfig config_;
    std::vector<std::vector<Line>> sets_;
    CacheStats stats_;
    std::uint64_t clock_{0};
    std::uint32_t random_state_{0};

    [[nodiscard]] std::size_t set_index(std::uint64_t line_address) const noexcept;
    [[nodiscard]] std::uint64_t tag_of(std::uint64_t line_address) const noexcept;
    [[nodiscard]] std::uint32_t next_random() noexcept;
    void validate_config() const;
};

} // namespace cachescope
