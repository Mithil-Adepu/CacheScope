#include "cachescope/cache.hpp"

#include <algorithm>
#include <stdexcept>

namespace cachescope {

std::uint64_t CacheStats::accesses() const noexcept { return reads + writes; }
std::uint64_t CacheStats::hits() const noexcept { return read_hits + write_hits; }
std::uint64_t CacheStats::misses() const noexcept { return read_misses + write_misses; }

double CacheStats::hit_rate() const noexcept {
    return accesses() == 0 ? 0.0 : static_cast<double>(hits()) / accesses();
}

double CacheStats::miss_rate() const noexcept {
    return accesses() == 0 ? 0.0 : static_cast<double>(misses()) / accesses();
}

double CacheStats::amat(double hit_time_cycles, double miss_penalty_cycles) const noexcept {
    return hit_time_cycles + miss_rate() * miss_penalty_cycles;
}

Cache::Cache(CacheConfig config) : config_(config), random_state_(config.random_seed) {
    validate_config();
    const auto lines = config_.capacity_bytes / config_.line_size_bytes;
    const auto count = lines / config_.associativity;
    sets_.resize(count, std::vector<Line>(config_.associativity));
    if (random_state_ == 0) random_state_ = 1;
}

void Cache::validate_config() const {
    if (config_.capacity_bytes == 0 || config_.line_size_bytes == 0 || config_.associativity == 0) {
        throw std::invalid_argument("Cache capacity, line size and associativity must be positive");
    }
    if ((config_.line_size_bytes & (config_.line_size_bytes - 1)) != 0) {
        throw std::invalid_argument("Cache line size must be a power of two");
    }
    if (config_.capacity_bytes % config_.line_size_bytes != 0) {
        throw std::invalid_argument("Cache capacity must be divisible by line size");
    }
    const auto lines = config_.capacity_bytes / config_.line_size_bytes;
    if (config_.associativity > lines || lines % config_.associativity != 0) {
        throw std::invalid_argument("Associativity must divide the number of cache lines");
    }
}

std::size_t Cache::set_index(std::uint64_t line_address) const noexcept {
    return static_cast<std::size_t>(line_address % sets_.size());
}

std::uint64_t Cache::tag_of(std::uint64_t line_address) const noexcept {
    return line_address / sets_.size();
}

std::uint32_t Cache::next_random() noexcept {
    // xorshift32: deterministic and dependency-free for reproducible experiments.
    random_state_ ^= random_state_ << 13;
    random_state_ ^= random_state_ >> 17;
    random_state_ ^= random_state_ << 5;
    return random_state_;
}

AccessResult Cache::access(std::uint64_t byte_address, AccessType type) {
    ++clock_;
    const bool is_write = type == AccessType::Write;
    if (is_write) ++stats_.writes;
    else ++stats_.reads;

    const std::uint64_t line_address = byte_address / config_.line_size_bytes;
    auto& set = sets_[set_index(line_address)];
    const auto tag = tag_of(line_address);

    auto found = std::find_if(set.begin(), set.end(), [tag](const Line& line) {
        return line.valid && line.tag == tag;
    });

    if (found != set.end()) {
        found->last_used = clock_;
        if (is_write && config_.write_policy == WritePolicy::WriteBack) found->dirty = true;
        if (is_write) ++stats_.write_hits;
        else ++stats_.read_hits;
        return {true, false, false, 0};
    }

    if (is_write) ++stats_.write_misses;
    else ++stats_.read_misses;

    auto victim = std::find_if(set.begin(), set.end(), [](const Line& line) { return !line.valid; });
    AccessResult result;
    if (victim == set.end()) {
        if (config_.replacement_policy == ReplacementPolicy::Random) {
            victim = set.begin() + (next_random() % set.size());
        } else if (config_.replacement_policy == ReplacementPolicy::FIFO) {
            victim = std::min_element(set.begin(), set.end(), [](const Line& a, const Line& b) {
                return a.inserted_at < b.inserted_at;
            });
        } else {
            victim = std::min_element(set.begin(), set.end(), [](const Line& a, const Line& b) {
                return a.last_used < b.last_used;
            });
        }
        result.evicted = true;
        result.evicted_line_address = victim->line_address;
        ++stats_.evictions;
        if (victim->dirty && config_.write_policy == WritePolicy::WriteBack) {
            result.wrote_back = true;
            ++stats_.writebacks;
        }
    }

    victim->valid = true;
    victim->tag = tag;
    victim->line_address = line_address;
    victim->last_used = clock_;
    victim->inserted_at = clock_;
    victim->dirty = is_write && config_.write_policy == WritePolicy::WriteBack;
    return result;
}

void Cache::reset() {
    for (auto& set : sets_) for (auto& line : set) line = Line{};
    stats_ = CacheStats{};
    clock_ = 0;
    random_state_ = config_.random_seed == 0 ? 1 : config_.random_seed;
}

} // namespace cachescope
