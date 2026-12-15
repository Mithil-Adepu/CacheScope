#include "cachescope/cache.hpp"
#include "cachescope/trace.hpp"

#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <string>

namespace {

void print_result(const std::string& name, const cachescope::CacheStats& stats,
                  double hit_time, double miss_penalty) {
    std::cout << std::left << std::setw(22) << name
              << " accesses=" << std::setw(9) << stats.accesses()
              << " hits=" << std::setw(9) << stats.hits()
              << " misses=" << std::setw(9) << stats.misses()
              << " evictions=" << std::setw(9) << stats.evictions
              << " hit_rate=" << std::fixed << std::setprecision(2)
              << stats.hit_rate() * 100.0 << "%"
              << " AMAT=" << stats.amat(hit_time, miss_penalty) << " cycles\n";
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
        const cachescope::CacheConfig config{
            32 * 1024,  // 32 KiB cache
            64,         // 64-byte cache line
            8,          // 8-way set associative
            cachescope::WritePolicy::WriteBack
        };
        constexpr double hit_time_cycles = 4.0;
        constexpr double miss_penalty_cycles = 100.0;

        const auto row_trace = cachescope::make_matrix_trace(dimension, sizeof(float), true);
        const auto col_trace = cachescope::make_matrix_trace(dimension, sizeof(float), false);

        cachescope::Cache row_cache(config);
        cachescope::Cache col_cache(config);
        for (const auto& access : row_trace) row_cache.access(access.address, access.type);
        for (const auto& access : col_trace) col_cache.access(access.address, access.type);

        std::cout << "CacheScope - educational cache hierarchy simulator\n"
                  << "Cache: " << config.capacity_bytes / 1024 << " KiB, "
                  << config.line_size_bytes << "-byte lines, "
                  << config.associativity << "-way set associative\n"
                  << "Trace: " << dimension << "x" << dimension
                  << " float matrix, one read per element\n\n";
        print_result("Row-major traversal", row_cache.stats(),
                     hit_time_cycles, miss_penalty_cycles);
        print_result("Column-major traversal", col_cache.stats(),
                     hit_time_cycles, miss_penalty_cycles);
        std::cout << "\nAMAT is an illustrative estimate using configured hit/miss costs; "
                     "it is not measured hardware latency.\n";
    } catch (const std::exception& error) {
        std::cerr << "CacheScope error: " << error.what() << '\n';
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
