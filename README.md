# CacheScope

**A trace-driven, multilevel CPU cache simulator and hardware-validation toolkit in C++17.**

CacheScope models a configurable cache hierarchy (L1 → L2 → L3 → DRAM), compares replacement strategies, estimates access latency and memory traffic, and contrasts simulated locality behavior with timings measured on the CPU running the benchmark.

> **Scope and honesty:** This is an educational cache model, not a cycle-accurate CPU simulator, RTL implementation, or model of any vendor's proprietary hardware. Cache latencies are configurable assumptions. The hardware benchmark measures real wall-clock time; it does not claim to measure cache cycles unless external hardware counters are collected.

## Features

1. **Multilevel hierarchy:** configurable one-or-more cache levels; the default CLI uses L1 (32 KiB), L2 (256 KiB), L3 (8 MiB), then DRAM.
2. **Latency model:** configurable hit latency per cache and main-memory penalty; reports average modeled access latency.
3. **Memory traffic:** tracks DRAM read/write transactions and bytes transferred, including dirty-line writebacks.
4. **Replacement policies:** exact LRU, FIFO, and seeded deterministic Random replacement.
5. **Configuration experiments:** replays identical row-major traces across cache capacities, associativities and replacement policies.
6. **Hardware validation:** measures real row-major/column-major traversal time and prints modeled L1/L2/L3 miss rates beside the timings. On Linux, optional perf stat instructions expose available hardware counters.

Additional behavior:
- Configurable cache capacity, line size and associativity.
- Direct-mapped and N-way set-associative caches.
- Write-back and write-through policies in the single-cache model.
- Read/write hits, misses, evictions and dirty writebacks.
- Matrix trace generation with overflow validation.
- Deterministic unit tests and GitHub Actions CI.

## Build

Requirements: C++17 compiler and CMake 3.16+.

### Linux / macOS

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --parallel
    ctest --test-dir build --output-on-failure

### Windows (Visual Studio generator)

    cmake -S . -B build
    cmake --build build --config Release
    ctest --test-dir build -C Release --output-on-failure

## Run the simulator

    ./build/cachescope
    ./build/cachescope 512

The optional argument is the square matrix dimension (1–4096). The CLI:
- Generates row-major and column-major traces for the same matrix.
- Runs both through the configured L1/L2/L3 hierarchy.
- Reports per-level accesses, hits, misses and hit rates.
- Reports DRAM transactions/bytes and average modeled access latency.
- Replays the row-major trace against several cache capacities and LRU/FIFO/Random policies.

Default modeled parameters (illustrative, not universal hardware facts):

| Level | Capacity | Line | Ways | Hit latency |
|---|---:|---:|---:|---:|
| L1 | 32 KiB | 64 B | 8 | 1 cycle |
| L2 | 256 KiB | 64 B | 8 | 8 cycles |
| L3 | 8 MiB | 64 B | 16 | 30 cycles |
| DRAM | — | — | — | 120-cycle penalty |

The hierarchy searches levels serially: an L1 miss proceeds to L2, then L3, then DRAM. The model uses write-back/write-allocate behavior at hierarchy levels. It is intentionally simpler than a real processor's non-blocking, inclusive/exclusive, banked cache subsystem.

## Run hardware validation

    ./build/cachescope_hardware_bench
    ./build/cachescope_hardware_bench 2048

This executable allocates a real C++ matrix, warms up both traversal paths, measures five repetitions with a monotonic clock, and reports median wall-clock time alongside simulated miss rates for the same access order.

For additional hardware counters on Linux (if perf is installed and permissions allow):

    perf stat -e cache-references,cache-misses ./build/cachescope_hardware_bench 2048

Hardware timings depend on CPU model, cache sizes, compiler optimization, frequency scaling, thermal state, OS scheduling and background load. Run multiple times on an otherwise idle machine. Compare trends rather than expecting simulator miss rates and OS hardware counters to match exactly.

## Model details

### Address mapping

For byte address a, line size B, and set count S:

    line_address = a / B
    set_index    = line_address % S
    tag          = line_address / S

A cache hit occurs when a valid way in the indexed set contains the requested tag.

### Replacement

- **LRU:** evict the line with the oldest last-access timestamp.
- **FIFO:** evict the line that has been resident the longest; hits do not change insertion age.
- **Random:** choose a victim using a seeded xorshift32 generator, making runs reproducible.

### Latency and traffic

Every lookup adds that level's configured hit latency. A miss continues down the hierarchy. A last-level miss adds the configured DRAM penalty and one cache-line read to DRAM traffic. Dirty last-level evictions add a cache-line write. Dirty upper-level victims are propagated to the next level.

The reported average is total modeled lookup/fill/writeback latency divided by original trace accesses. It is a simplified estimate: no MSHRs, overlap, memory-controller queues, prefetching, coherence, TLB, page walks, speculative execution or out-of-order overlap are modeled. Writeback propagation uses the simplified write-allocate cache behavior, so interpret DRAM traffic as model output rather than a cycle-exact hardware prediction.

### Matrix locality

C/C++ two-dimensional arrays are row-major:

    address(i, j) = (i * dimension + j) * sizeof(element)

A row traversal accesses adjacent elements. A column traversal jumps by one row between adjacent accesses. With 64-byte lines and 4-byte floats, each line holds 16 adjacent elements, making row traversal a useful spatial-locality experiment.

## Repository layout

    include/cachescope/
      cache.hpp       Cache geometry, replacement policies and statistics
      trace.hpp       Memory-access trace API
      hierarchy.hpp   Multilevel hierarchy and DRAM traffic API
    src/
      cache.cpp       Cache lookup, replacement and write policies
      trace.cpp       Matrix access trace generation
      hierarchy.cpp  L1/L2/L3 lookup, latency and traffic accounting
      main.cpp        Simulator CLI and configuration comparisons
      hardware_bench.cpp  Real CPU traversal timing and model comparison
    tests/
      test_cache.cpp  Deterministic unit and hierarchy tests
    docs/
      architecture.md  Design, equations, assumptions and limitations

## Limitations and next steps

CacheScope is intended to make cache concepts observable and discussable. It does not implement coherence protocols (MESI), prefetchers, TLBs, virtual-to-physical translation, instruction caches, out-of-order execution, multi-core contention, or RTL. A future extension could add trace-file ingestion, inclusive/exclusive policies, no-write-allocate behavior, cache coherence, and integration with architecture-specific performance-counter tooling.
