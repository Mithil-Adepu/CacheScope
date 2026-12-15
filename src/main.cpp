#include "cachescope/cache.hpp"
#include "cachescope/hierarchy.hpp"
#include "cachescope/trace.hpp"

#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

namespace {

const char* policy_name(cachescope::ReplacementPolicy policy) {
    switch (policy) {
        case cachescope::ReplacementPolicy::LRU: return "LRU";
        case cachescope::ReplacementPolicy::FIFO: return "FIFO";
        case cachescope::ReplacementPolicy::Random: return "Random";
    }
    return "Unknown";
}

void compare_configurations(const std::vector<cachescope::MemoryAccess>& trace) {
    struct Candidate { const char* name; std::size_t capacity; std::size_t ways; cachescope::ReplacementPolicy policy; };
    const std::vector<Candidate> candidates{
        {"4 KiB direct LRU", 4 * 1024, 1, cachescope::ReplacementPolicy::LRU},
        {"32 KiB 8-way LRU", 32 * 1024, 8, cachescope::ReplacementPolicy::LRU},
        {"256 KiB 8-way LRU", 256 * 1024, 8, cachescope::ReplacementPolicy::LRU},
        {"32 KiB 8-way FIFO", 32 * 1024, 8, cachescope::ReplacementPolicy::FIFO},
        {"32 KiB 8-way Random", 32 * 1024, 8, cachescope::ReplacementPolicy::Random}
    };

    std::cout << "\nSame-trace cache configuration comparison (row-major workload)\n";
    std::cout << std::left << std::setw(24) << "Configuration"
              << std::right << std::setw(12) << "Hits"
              << std::setw(12) << "Misses"
              << std::setw(12) << "Miss rate" << '\n';
    for (const auto& candidate : candidates) {
        cachescope::Cache cache({candidate.capacity, 64, candidate.ways,
                                 cachescope::WritePolicy::WriteBack, candidate.policy});
        for (const auto& item : trace) cache.access(item.address, item.type);
        const auto& stats = cache.stats();
        std::cout << std::left << std::setw(24) << candidate.name
                  << std::right << std::setw(12) << stats.hits()
                  << std::setw(12) << stats.misses()
                  << std::setw(11) << std::fixed << std::setprecision(2)
                  << stats.miss_rate() * 100.0 << "%\n";
    }
}

void print_hierarchy(const char* name, const cachescope::HierarchyStats& stats) {
    std::cout << name << " hierarchy results\n";
    for (std::size_t i = 0; i < stats.levels.size(); ++i) {
        const auto& level = stats.levels[i];
        std::cout << "  L" << (i + 1) << ": accesses=" << level.accesses()
                  << " hits=" << level.hits() << " misses=" << level.misses()
                  << " hit_rate=" << std::fixed << std::setprecision(2)
                  << level.hit_rate() * 100.0 << "%\n";
    }
    std::cout << "  DRAM: reads=" << stats.memory_reads << " writes=" << stats.memory_writes
              << " bytes_read=" << stats.memory_bytes_read
              << " bytes_written=" << stats.memory_bytes_written << '\n'
              << "  Average modeled access latency: "
              << stats.average_access_latency_cycles() << " cycles\n";
}

} // namespace

int main(int argc, char** argv) {
    std::size_t dimension = 256;
    if (argc > 1) {
        try {
            const auto parsed = std::stoull(argv[1]);
            if (parsed == 0 || parsed > 4096) {
                std::cerr << "Dimension must be between 1 and 4096.\n";
                return EXIT_FAILURE;
            }
            dimension = static_cast<std::size_t>(parsed);
        } catch (const std::exception&) {
            std::cerr << "Usage: cachescope [matrix_dimension]\n";
            return EXIT_FAILURE;
        }
    }

    try {
        const auto row_trace = cachescope::make_matrix_trace(dimension, sizeof(float), true);
        const auto col_trace = cachescope::make_matrix_trace(dimension, sizeof(float), false);

        cachescope::HierarchyConfig hierarchy_config{
            {
                {{32 * 1024, 64, 8, cachescope::WritePolicy::WriteBack}, 1.0},
                {{256 * 1024, 64, 8, cachescope::WritePolicy::WriteBack}, 8.0},
                {{8 * 1024 * 1024, 64, 16, cachescope::WritePolicy::WriteBack}, 30.0}
            },
            120.0
        };
        cachescope::CacheHierarchy row_hierarchy(hierarchy_config);
        cachescope::CacheHierarchy col_hierarchy(hierarchy_config);
        row_hierarchy.run(row_trace);
        col_hierarchy.run(col_trace);

        std::cout << "CacheScope - multilevel CPU cache simulator\n"
                  << "Workload: " << dimension << "x" << dimension
                  << " float matrix, one read per element\n"
                  << "Modeled hierarchy: L1 32 KiB -> L2 256 KiB -> L3 8 MiB -> DRAM\n"
                  << "Configured lookup latencies: 1 / 8 / 30 / 120 cycles\n\n";
        print_hierarchy("Row-major", row_hierarchy.stats());
        std::cout << '\n';
        print_hierarchy("Column-major", col_hierarchy.stats());
        compare_configurations(row_trace);

        std::cout << "\nAll latency values are model inputs/estimates, not measured CPU cycles.\n";
    } catch (const std::exception& error) {
        std::cerr << "CacheScope error: " << error.what() << '\n';
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
