# CacheScope architecture

## 1. Single-cache geometry and address mapping

Let C be capacity in bytes, B line size in bytes, and A associativity (ways).

    number_of_lines = C / B
    number_of_sets  = number_of_lines / A

For byte address a and set count S:

    line_address = a / B
    set_index    = line_address % S
    tag          = line_address / S

A valid configuration requires positive values, a power-of-two line size, capacity divisible by line size, and associativity dividing the line count.

## 2. Replacement policies

Each set stores valid cache lines and metadata:
- LRU: monotonically increasing last-access timestamp; evict minimum timestamp.
- FIFO: insertion timestamp; hits do not change insertion age.
- Random: seeded xorshift32 generator; reproducible victim selection.

Invalid ways are always filled before replacement.

## 3. Multilevel access path

CacheHierarchy owns an ordered vector of cache levels. For each trace access:

1. Probe L1 and add its configured lookup latency.
2. On a miss, probe L2; continue in order through L3.
3. A last-level miss adds the configured DRAM penalty and one line read to DRAM traffic.
4. A dirty victim is sent to the next level; a dirty last-level victim increments DRAM write transactions and bytes.
5. The hierarchy reports each level's counters, DRAM transactions/bytes and mean modeled latency per original trace access.

Default CLI parameters are illustrative: L1 32 KiB/1 cycle, L2 256 KiB/8 cycles, L3 8 MiB/30 cycles, DRAM penalty 120 cycles. The model assumes serial lookup and write-back/write-allocate behavior. Dirty upper-level writebacks are represented as writes to the next cache, using that cache's normal write-allocate access path.

This is not a cycle-accurate model. It omits MSHRs, overlap, bank conflicts, queueing, inclusive/exclusive eviction rules, coherence, prefetching, TLBs, page walks, speculative execution and out-of-order execution. Traffic is the result of the stated simplified policy.

## 4. Latency and traffic equations

For a simple single-level cache:

    AMAT = hit_time + miss_rate * miss_penalty

The hierarchy instead accumulates each serial cache lookup and any DRAM penalty encountered, then divides by the number of original trace accesses:

    average_modeled_latency = accumulated_modeled_cycles / trace_accesses

DRAM traffic counters count modeled line fills and dirty last-level writebacks:

    DRAM read bytes  = DRAM read transactions  * last-level line size
    DRAM write bytes = DRAM write transactions * last-level line size

These are model counters, not measured memory-controller transactions.

## 5. Workloads and controlled comparisons

The matrix trace uses C/C++ row-major layout:

    address(i, j) = (i * dimension + j) * element_size

Row-major and column-major traces touch the same elements in different orders. The CLI replays an identical row-major trace across multiple capacities and LRU/FIFO/Random policies so the workload remains controlled.

## 6. Hardware validation

The hardware benchmark allocates a real C++ matrix, warms up row/column loops, and measures five runs with a monotonic wall clock. It reports median elapsed time and simulated per-level miss rates for the same access order.

On Linux, optional perf stat counters can be collected:

    perf stat -e cache-references,cache-misses ./build/cachescope_hardware_bench 2048

Wall-clock time and hardware counters depend on the CPU, compiler, frequency scaling, thermal state, OS scheduling and background load. The simulator omits important hardware mechanisms, so compare qualitative trends rather than expecting exact agreement.

## 7. Validation

The test executable covers:
- Basic hit/miss behavior and dirty writeback accounting.
- LRU, FIFO and deterministic seeded Random replacement.
- Write-through behavior, reset and invalid geometry.
- L2 hits, DRAM line-fill traffic and hierarchy latency.
- Matrix trace ordering and AMAT edge cases.

CI configures and builds with CMake, runs unit tests, then smoke-tests both the simulator and hardware benchmark executables.
