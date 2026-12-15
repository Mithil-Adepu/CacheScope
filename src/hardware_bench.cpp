#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;

double run_traversal(const std::vector<float>& matrix, std::size_t n, bool row_major) {
    const auto start = Clock::now();
    double sum = 0.0;
    if (row_major) {
        for (std::size_t i = 0; i < n; ++i)
            for (std::size_t j = 0; j < n; ++j)
                sum += matrix[i * n + j];
    } else {
        for (std::size_t j = 0; j < n; ++j)
            for (std::size_t i = 0; i < n; ++i)
                sum += matrix[i * n + j];
    }
    const auto stop = Clock::now();
    // Observable checksum prevents dead-code elimination without a volatile
    // operation inside the hot loop.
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
        try {
            n = static_cast<std::size_t>(std::stoull(argv[1]));
        } catch (...) {
            std::cerr << "Usage: cachescope_hardware_bench [matrix_dimension]\n";
            return EXIT_FAILURE;
        }
    }
    if (n == 0 || n > 8192 || n > static_cast<std::size_t>(-1) / n) {
        std::cerr << "Dimension must be between 1 and 8192.\n";
        return EXIT_FAILURE;
    }

    std::vector<float> matrix(n * n);
    for (std::size_t i = 0; i < matrix.size(); ++i)
        matrix[i] = static_cast<float>((i * 17u) % 101u) / 101.0f;

    // Warm up both paths, then report the median of five wall-clock samples.
    (void)run_traversal(matrix, n, true);
    (void)run_traversal(matrix, n, false);
    std::vector<double> row, column;
    for (int repetition = 0; repetition < 5; ++repetition) {
        row.push_back(run_traversal(matrix, n, true));
        column.push_back(run_traversal(matrix, n, false));
    }

    const double row_ns = median(row);
    const double col_ns = median(column);
    const double elements = static_cast<double>(n) * static_cast<double>(n);
    std::cout << "CacheScope hardware traversal benchmark\n"
              << "Matrix: " << n << " x " << n << " floats ("
              << std::fixed << std::setprecision(2)
              << (matrix.size() * sizeof(float) / (1024.0 * 1024.0)) << " MiB)\n"
              << "Metric: median wall-clock time over 5 runs; includes loop and load costs\n"
              << std::left << std::setw(20) << "Traversal"
              << std::right << std::setw(16) << "Median (ms)"
              << std::setw(18) << "ns / element\n"
              << std::left << std::setw(20) << "Row-major"
              << std::right << std::setw(16) << row_ns / 1e6
              << std::setw(18) << row_ns / elements << '\n'
              << std::left << std::setw(20) << "Column-major"
              << std::right << std::setw(16) << col_ns / 1e6
              << std::setw(18) << col_ns / elements << '\n'
              << "Observed ratio (column / row): " << col_ns / row_ns << "x\n"
              << "\nThese are real timings on the CPU running this executable, not simulated cycles.\n"
              << "For hardware counters on Linux, optionally run: perf stat -e cache-references,cache-misses "
                 "./build/cachescope_hardware_bench " << n << "\n"
              << "Timing varies with CPU, compiler, frequency scaling, background load and cache state.\n";
    return EXIT_SUCCESS;
}
