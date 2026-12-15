# CacheScope

**A trace-driven CPU cache simulator written in C++17.**

CacheScope is an educational systems project for exploring how memory-access patterns interact with a CPU cache. It models a configurable set-associative cache, uses least-recently-used (LRU) replacement, tracks hits, misses, evictions and dirty writebacks, and compares row-major and column-major matrix traversal traces.

> **Scope:** CacheScope is a software cache model, not a cycle-accurate CPU simulator and not a model of Tsavorite's proprietary hardware. Its AMAT output is an estimate based on user-supplied hit time and miss penalty.

## Why this matters

Processors access data through a hierarchy of small, fast caches backed by larger, slower memory. If requested data is already in cache, an access is a **hit**. Otherwise, it is a **miss**, and the cache loads the corresponding cache line. Access patterns with good spatial locality tend to reuse nearby data and can reduce misses.

CacheScope makes these effects observable with controlled memory traces.

## Features

- Configurable cache capacity, cache-line size and associativity.
- Direct-mapped caches (associativity = 1) and N-way set-associative caches.
- LRU replacement within each set.
- Read and write accesses.
- Write-back dirty-line tracking and writeback counting.
- Hit, miss, eviction and hit-rate statistics.
- AMAT estimate: hit_time + miss_rate * miss_penalty.
- Row-major versus column-major matrix traversal trace generator.
- Unit tests for cache lookup, LRU behavior, writebacks, AMAT and trace ordering.

## Build

Requirements: a C++17 compiler and CMake 3.16 or newer.

### Linux / macOS

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

### Windows (Visual Studio generator)

```powershell
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

## Run

The default matrix dimension is 256:

```bash
./build/cachescope
```

Pass a different dimension (1–4096):

```bash
./build/cachescope 512
```

On a multi-configuration Windows generator, the executable is typically under build/Release/cachescope.exe.

The program runs two independent traces against the same cache configuration:
1. Row-major traversal: consecutive elements in each row.
2. Column-major traversal: accesses separated by one full row.

It prints access counts, hits, misses, evictions, hit rate and an illustrative AMAT estimate.

## Model and assumptions

- Addresses are byte addresses.
- Cache capacity, line size and associativity must form a valid geometry.
- The number of sets is capacity / (line_size * associativity).
- A memory address maps to a cache line using integer division by line size.
- The set index is line_address modulo set_count; the remaining high bits form the tag.
- Each set independently applies LRU replacement.
- A write hit marks a line dirty under write-back policy.
- Evicting a dirty write-back line increments the writeback counter.
- The simulator uses write-allocate behavior on write misses.
- Write-through mode does not mark lines dirty; backing-memory traffic and write-through bus timing are not modeled.
- The trace generator models one read per matrix element. It does not model compiler vectorization, prefetching, TLBs, coherence, out-of-order execution or real CPU timing.

## Example interpretation

For a row-major C++ array, the address of element matrix[i][j] is proportional to i * dimension + j. Iterating j in the inner loop touches adjacent elements. Reversing the loops walks down a column and jumps by an entire row between accesses.

With 64-byte cache lines and 4-byte floats, one line can hold 16 adjacent elements. A row-wise traversal can use most of the values fetched in a line; a column-wise traversal may use only one value before moving elsewhere. The exact miss counts depend on matrix size and cache geometry.

## Repository layout

```text
include/cachescope/
  cache.hpp       Cache configuration, statistics and public API
  trace.hpp       Memory-access trace API
src/
  cache.cpp       Set lookup, LRU replacement and write policies
  trace.cpp       Matrix access trace generation
  main.cpp        CLI experiment and report
tests/
  test_cache.cpp  Deterministic unit tests
```

## Next experiments

- Add FIFO and random replacement policies.
- Add multi-level L1/L2 cache composition.
- Add configurable write-through and no-write-allocate behavior with memory-traffic counters.
- Add instruction/data cache separation.
- Add synthetic pointer-chasing and matrix-multiplication traces.
- Compare simulator predictions with hardware measurements from performance counters.

## Limitations

The simulator is deliberately small and transparent. It is useful for learning cache mapping and replacement behavior, but it should not be used to predict the exact runtime of a real processor. Real systems include prefetchers, cache coherence, TLBs, speculative execution, multiple cache levels and many other effects.

## License

MIT. See LICENSE.
