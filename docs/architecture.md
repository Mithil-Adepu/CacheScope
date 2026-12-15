# CacheScope architecture notes

## Cache geometry

Let C be cache capacity in bytes, B cache-line size in bytes, and A associativity (ways).

```text
number_of_lines = C / B
number_of_sets  = number_of_lines / A
```

The configuration is valid only when all values are positive, the line size is a power of two, capacity is divisible by line size, and associativity divides the line count.

## Address mapping

For a byte address:

```text
line_address = byte_address / line_size
set_index    = line_address % number_of_sets
tag          = line_address / number_of_sets
```

The simulator stores the line address and tag for clarity. A hit occurs when a valid line with the requested tag exists in the selected set.

## Replacement

Each cache line stores a monotonically increasing last-used counter. Every access increments the global logical clock. On a miss, the simulator selects an invalid way if one exists; otherwise, it evicts the valid line with the smallest last-used counter. This is an exact LRU policy for the simulated access sequence.

## Writes

The default policy is write-back with write allocation:
- A write hit marks the resident line dirty.
- A write miss brings the line into cache and marks it dirty.
- Evicting a dirty line increments the writeback counter.

Write-through mode leaves lines clean. The current model does not count individual write-through memory transactions or model their timing.

## Statistics and AMAT

Hit and miss counters are separated by read and write. The aggregate miss rate is:

```text
miss_rate = total_misses / total_accesses
```

The reported average memory access time is:

```text
AMAT = hit_time + miss_rate * miss_penalty
```

This is a simplified single-level estimate. Hit time and miss penalty are inputs to the formula, not measured values.

## Trace generator

A C/C++ two-dimensional array is row-major. For a matrix with n columns and element size s:

```text
address(i, j) = (i * n + j) * s
```

Row-major traversal increments j in the inner loop. Column-major traversal increments i in the inner loop. Both traces visit every matrix element exactly once, but in a different order.
