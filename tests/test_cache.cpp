#include "cachescope/cache.hpp"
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
    require(first_eviction.evicted, "second line must evict in a one-line cache");
    require(first_eviction.wrote_back, "dirty victim must be written back");
    const auto second_eviction = cache.access(128, cachescope::AccessType::Read);
    require(second_eviction.evicted, "third line must cause another eviction");
    require(!second_eviction.wrote_back, "clean victim must not be written back");
    require(cache.stats().evictions == 2, "two evictions expected");
    require(cache.stats().writebacks == 1, "one dirty writeback expected");
}

void test_lru_selects_least_recently_used() {
    cachescope::Cache cache({128, 64, 2, cachescope::WritePolicy::WriteBack});
    cache.access(0, cachescope::AccessType::Read);
    cache.access(64, cachescope::AccessType::Read);
    cache.access(0, cachescope::AccessType::Read); // line 0 becomes most recent
    cache.access(128, cachescope::AccessType::Read); // evicts line 1
    require(cache.access(0, cachescope::AccessType::Read).hit, "recent line should remain");
    require(!cache.access(64, cachescope::AccessType::Read).hit, "least recent line should be evicted");
}

void test_write_through_does_not_mark_dirty() {
    cachescope::Cache cache({64, 64, 1, cachescope::WritePolicy::WriteThrough});
    cache.access(0, cachescope::AccessType::Write);
    const auto eviction = cache.access(64, cachescope::AccessType::Read);
    require(eviction.evicted, "write-through line should be evicted");
    require(!eviction.wrote_back, "write-through eviction must not trigger dirty writeback");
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
    try {
        cachescope::Cache invalid({100, 64, 1, cachescope::WritePolicy::WriteBack});
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    require(threw, "capacity not divisible by line size must be rejected");
}

void test_amat_and_empty_stats() {
    cachescope::CacheStats stats;
    require(stats.hit_rate() == 0.0, "empty hit rate must be zero");
    stats.reads = 10;
    stats.read_hits = 8;
    stats.read_misses = 2;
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
        test_write_through_does_not_mark_dirty();
        test_reset_clears_cache_and_statistics();
        test_invalid_configuration_is_rejected();
        test_amat_and_empty_stats();
        test_matrix_trace_order();
        std::cout << "All CacheScope tests passed.\n";
    } catch (const std::exception& error) {
        std::cerr << "TEST FAILURE: " << error.what() << '\n';
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
