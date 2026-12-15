#include "cachescope/hierarchy.hpp"
#include "cachescope/trace.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <vector>

namespace {
using Clock = std::chrono::steady_clock;

double run_traversal(const std::vector<float>& matrix, std::size_t n, bool row_major) {
    const auto start = Clock::now();
    double sum = 0.0;
    if (row_major) {
        for (std::size_t i = 0; i < n; ++i)
            for (std::size_t j = 0; j < n; ++j) sum += matrix[i * n + j];
    } else {
        for (std::size_t j = 0; j < n; ++j)
            for (std::size_t i = 0; i < n; ++i) sum += matrix[i * n + j];
    }
    const auto stop = Clock::now();
    static volatile double sink = 0.0;
    sink += sum;
    return std::chrono::duration<double, std::nano>(stop - start).count();
}

double median(std::vector<double> values) {
    std::sort(values.begin(), values.end());
    return values[values.size() / 2];
}
} // namespace

int main(int argc, char** argv) {
    std::size_t n = 2048;
    if (argc > 1) {
        try { n = static_cast<std::size_t>(std::stoull(argv[1])); }
        catch (...) {
            std::cerr << "Usage: cachescope_hardware_bench [matrix_dimension]\n";
            return EXIT_FAILURE;
        }
    }
    if (n == 0 || n > 4096 || n > static_cast<std::size_t>(-1) / n) {
        std::cerr << "Dimension must be between 1 and 4096.\n";
        return EXIT_FAILURE;
    }

    std::vector<float> matrix(n * n);
    for (std::size_t i = 0; i < matrix.size(); ++i)
        matrix[i] = static_cast<float>((i * 17u) % 101u) / 101.0f;

    (void)run_traversal(matrix, n, true);
    (void)run_traversal(matrix, n, false);
    std::vector<double> row, column;
    for (int repetition = 0; repetition < 5; ++repetition) {
        row.push_back(run_traversal(matrix, n, true));
        column.push_back(run_traversal(matrix, n, false));
    }
    const double row_ns = median(row), col_ns = median(column);
    const double elements = static_cast<double>(n) * static_cast<double>(n);

    const auto row_trace = cachescope::make_matrix_trace(n, sizeof(float), true);
    const auto col_trace = cachescope::make_matrix_trace(n, sizeof(float), false);
    cachescope::HierarchyConfig model{
        {
            {{32 * 1024, 64, 8, cachescope::WritePolicy::WriteBack}, 1.0},
            {{256 * 1024, 64, 8, cachescope::WritePolicy::WriteBack}, 8.0},
            {{8 * 1024 * 1024, 64, 16, cachescope::WritePolicy::WriteBack}, 30.0}
        }, 120.0
    };
    cachescope::CacheHierarchy row_model(model), col_model(model);
    row_model.run(row_trace);
    col_model.run(col_trace);

    std::cout << "CacheScope hardware validation: model versus real CPU\n"
              << "Matrix: " << n << " x " << n << " floats ("
              << std::fixed << std::setprecision(2)
              << (matrix.size() * sizeof(float) / (1024.0 * 1024.0)) << " MiB)\n"
              << "Real CPU timing: median wall-clock time over 5 runs\n"
              << std::left << std::setw(18) << "Traversal"
              << std::right << std::setw(14) << "Time (ms)"
              << std::setw(14) << "L1 miss %"
              << std::setw(14) << "L2 miss %"
              << std::setw(14) << "L3 miss %\n";

    const auto print = [](const char* label, double ns, const cachescope::HierarchyStats& stats) {
        std::cout << std::left << std::setw(18) << label
                  << std::right << std::setw(14) << ns / 1e6
                  << std::setw(14) << stats.levels[0].miss_rate() * 100.0
                  << std::setw(14) << stats.levels[1].miss_rate() * 100.0
                  << std::setw(14) << stats.levels[2].miss_rate() * 100.0 << '\n';
    };
    print("Row-major", row_ns, row_model.stats());
    print("Column-major", col_ns, col_model.stats());

    std::cout << "Measured column/row time ratio: " << col_ns / row_ns << "x\n"
              << "Modeled DRAM bytes (row/column): "
              << row_model.stats().memory_bytes_read << " / "
              << col_model.stats().memory_bytes_read << '\n'
              << "\nCompare directional trends, not exact values. The model omits prefetching, "
                 "TLBs, coherence, out-of-order execution and OS noise.\n"
              << "Linux counters if permitted: perf stat -e cache-references,cache-misses "
                 "./build/cachescope_hardware_bench " << n << '\n';
    return EXIT_SUCCESS;
}
