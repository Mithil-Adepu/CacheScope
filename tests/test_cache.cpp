#include "cachescope/cache.hpp"
#include "cachescope/hierarchy.hpp"
#include "cachescope/trace.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>

namespace {

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void test_basic_hit_and_miss() {
    cachescope::Cache cache({128, 64, 1, cachescope::WritePolicy::WriteBack});
    require(!cache.access(0, cachescope::AccessType::Read).hit, "first access must miss");
    require(cache.access(4, cachescope::AccessType::Read).hit, "same line must hit");
    require(cache.stats().misses() == 1, "expected one miss");
    require(cache.stats().hits() == 1, "expected one hit");
}

void test_lru_eviction_and_writeback() {
    cachescope::Cache cache({64, 64, 1, cachescope::WritePolicy::WriteBack});
    cache.access(0, cachescope::AccessType::Write);
    const auto first_eviction = cache.access(64, cachescope::AccessType::Read);
    require(first_eviction.evicted && first_eviction.wrote_back, "dirty victim must be written back");
    const auto second_eviction = cache.access(128, cachescope::AccessType::Read);
    require(second_eviction.evicted && !second_eviction.wrote_back, "clean victim must not be written back");
    require(cache.stats().evictions == 2 && cache.stats().writebacks == 1, "eviction counters incorrect");
}

void test_lru_selects_least_recently_used() {
    cachescope::Cache cache({128, 64, 2, cachescope::WritePolicy::WriteBack});
    cache.access(0, cachescope::AccessType::Read);
    cache.access(64, cachescope::AccessType::Read);
    cache.access(0, cachescope::AccessType::Read);
    cache.access(128, cachescope::AccessType::Read);
    require(cache.access(0, cachescope::AccessType::Read).hit, "LRU should retain recent line");
    require(!cache.access(64, cachescope::AccessType::Read).hit, "LRU should evict least recent line");
}

void test_fifo_ignores_recent_hits() {
    cachescope::Cache cache({128, 64, 2, cachescope::WritePolicy::WriteBack,
                             cachescope::ReplacementPolicy::FIFO});
    cache.access(0, cachescope::AccessType::Read);
    cache.access(64, cachescope::AccessType::Read);
    cache.access(0, cachescope::AccessType::Read); // does not change FIFO age
    cache.access(128, cachescope::AccessType::Read);
    require(!cache.access(0, cachescope::AccessType::Read).hit, "FIFO must evict oldest inserted line");
    require(cache.access(64, cachescope::AccessType::Read).hit, "FIFO must retain newer inserted line");
}

void test_random_policy_is_reproducible() {
    const cachescope::CacheConfig config{256, 64, 4, cachescope::WritePolicy::WriteBack,
                                          cachescope::ReplacementPolicy::Random, 12345};
    cachescope::Cache first(config), second(config);
    for (std::uint64_t address : {0, 64, 128, 192, 256, 320, 384, 448}) {
        const auto a = first.access(address, cachescope::AccessType::Read);
        const auto b = second.access(address, cachescope::AccessType::Read);
        require(a.hit == b.hit && a.evicted_line_address == b.evicted_line_address,
                "same random seed must produce identical replacement decisions");
    }
}

void test_write_through_does_not_mark_dirty() {
    cachescope::Cache cache({64, 64, 1, cachescope::WritePolicy::WriteThrough});
    cache.access(0, cachescope::AccessType::Write);
    const auto eviction = cache.access(64, cachescope::AccessType::Read);
    require(eviction.evicted && !eviction.wrote_back, "write-through must not dirty evicted line");
    require(cache.stats().writebacks == 0, "write-through mode has no dirty writebacks");
}

void test_reset_clears_cache_and_statistics() {
    cachescope::Cache cache({128, 64, 1, cachescope::WritePolicy::WriteBack});
    cache.access(0, cachescope::AccessType::Read);
    cache.access(0, cachescope::AccessType::Read);
    cache.reset();
    require(cache.stats().accesses() == 0, "reset must clear access counters");
    require(!cache.access(0, cachescope::AccessType::Read).hit, "reset must invalidate cache lines");
}

void test_invalid_configuration_is_rejected() {
    bool threw = false;
    try { cachescope::Cache invalid({100, 64, 1, cachescope::WritePolicy::WriteBack}); }
    catch (const std::invalid_argument&) { threw = true; }
    require(threw, "invalid cache geometry must be rejected");
}

void test_hierarchy_serves_l2_hit_without_dram_access() {
    cachescope::HierarchyConfig config{
        {
            {{64, 64, 1, cachescope::WritePolicy::WriteBack}, 1.0},
            {{128, 64, 2, cachescope::WritePolicy::WriteBack}, 8.0}
        }, 100.0
    };
    cachescope::CacheHierarchy hierarchy(config);
    hierarchy.access(0, cachescope::AccessType::Read);
    hierarchy.access(64, cachescope::AccessType::Read);
    hierarchy.access(0, cachescope::AccessType::Read);
    const auto& stats = hierarchy.stats();
    require(stats.levels[0].misses() == 3, "L1 should miss on each alternating conflict access");
    require(stats.levels[1].hits() == 1, "L2 should serve the third access");
    require(stats.memory_reads == 2 && stats.memory_bytes_read == 128,
            "only two cache-line fills should reach DRAM");
    require(std::abs(stats.average_access_latency_cycles() - (1.0 + 8.0 + 100.0 + 1.0 + 8.0 + 100.0 + 1.0 + 8.0) / 3.0) < 1e-9,
            "hierarchy latency accumulation incorrect");
}

void test_hierarchy_reset() {
    cachescope::HierarchyConfig config{
        {{{64, 64, 1, cachescope::WritePolicy::WriteBack}, 1.0}}, 100.0
    };
    cachescope::CacheHierarchy hierarchy(config);
    hierarchy.access(0, cachescope::AccessType::Read);
    hierarchy.reset();
    require(hierarchy.stats().total_accesses == 0, "hierarchy reset must clear total accesses");
    require(hierarchy.stats().levels[0].accesses() == 0, "hierarchy reset must clear level stats");
}

void test_amat_and_empty_stats() {
    cachescope::CacheStats stats;
    require(stats.hit_rate() == 0.0, "empty hit rate must be zero");
    stats.reads = 10; stats.read_hits = 8; stats.read_misses = 2;
    require(std::abs(stats.amat(4.0, 100.0) - 24.0) < 1e-9, "AMAT calculation incorrect");
}

void test_matrix_trace_order() {
    const auto row = cachescope::make_matrix_trace(2, 4, true);
    const auto col = cachescope::make_matrix_trace(2, 4, false);
    require(row.size() == 4 && col.size() == 4, "trace size incorrect");
    require(row[0].address == 0 && row[1].address == 4 &&
            row[2].address == 8 && row[3].address == 12, "row trace order incorrect");
    require(col[0].address == 0 && col[1].address == 8 &&
            col[2].address == 4 && col[3].address == 12, "column trace order incorrect");
}

} // namespace

int main() {
    try {
        test_basic_hit_and_miss();
        test_lru_eviction_and_writeback();
        test_lru_selects_least_recently_used();
        test_fifo_ignores_recent_hits();
        test_random_policy_is_reproducible();
        test_write_through_does_not_mark_dirty();
        test_reset_clears_cache_and_statistics();
        test_invalid_configuration_is_rejected();
        test_hierarchy_serves_l2_hit_without_dram_access();
        test_hierarchy_reset();
        test_amat_and_empty_stats();
        test_matrix_trace_order();
        std::cout << "All CacheScope tests passed.\n";
    } catch (const std::exception& error) {
        std::cerr << "TEST FAILURE: " << error.what() << '\n';
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
