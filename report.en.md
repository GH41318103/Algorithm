<div align="right">

[中文](report.md) | **English**

</div>

# Data Structure and Algorithm Benchmark Report

> Documents: [README (home)](README.en.md) · **Benchmark report** · [Project specification](docs/specification.en.md) · [Test method](docs/test_method.en.md) · [Random numbers](docs/random_numbers.en.md) · [File guide](FILES.en.md)

## Summary

This project implements 8 data structures and algorithms in C++17 and compares their execution time, memory use and CPU energy on three data distributions, from 20,000 to 5 million items. The main conclusions are:

1. **Equal complexity can still mean very different speed.** Traversal is O(N) for both, yet at 5 million items the linked list is 4.6 times slower than the array. When its nodes are scattered in memory, the gap already reaches about 460 times at 1 million items.
2. **The hash table is fastest for pure lookups.** On 5 million random items it is 7.4 times faster than binary search and about 26 times faster than the red-black tree, but it uses 4.7 times as much memory as the sorted array.
3. **Each of the two hand-written sorts has its strengths.** Quicksort wins on random and highly duplicate data; merge sort is 4.6 times faster on nearly sorted data. The standard library's `std::sort` is never slower than either, so it should be preferred in practice (section 4.3).
4. **Input order matters as much as the algorithm.** Building a red-black tree from random data takes 11.6 times as long as from nearly sorted data. VTune shows that the main difference is time spent waiting for main memory.
5. **Faster usually also means less energy.** Mean power is about 19–37 W across operations, a far smaller spread than in execution time, so energy is mostly determined by time. On the lower-power E-core, the work takes 33% longer on average and uses about 9% more energy, while the best algorithm hardly changes (section 7.1). This can guide the choice of energy-saving algorithms on edge devices (section 10), but still needs to be verified on real devices.
6. **Automatic selection comes close to the best choice.** The selector in this project samples the data to estimate its characteristics, then picks an algorithm. Over 480 validation tasks, its mean cost is only about 2% above the best choice known in hindsight, and it avoids quicksort's degradation (section 9).
7. **Once the cause was found, binary search became 3.5 times faster.** VTune showed that it was slowed by branch mispredictions and waiting for memory. Rewriting it without branches and rearranging the data cut lookups on 5 million items from 21.4 to 6.2 ms (section 5.3).
8. **The red-black tree suits workloads that mix updates with range queries.** With 1 million items and 10% range queries, it is about 51 times faster than the sorted array and about 1,500 times faster than the hash table. Without range queries, the hash table is fastest (section 4.4).

## Motivation and aims

Textbooks compare algorithms by time complexity, yet algorithms of equal complexity can differ greatly in real speed. Complexity does not reflect where data sits in memory or the effects of caches and branch prediction, and it says nothing about energy. Energy matters especially in edge computing, where devices are often limited by battery life [[1]](#references).

This project therefore asks four questions:

1. How much do algorithms of equal complexity differ in real speed, and do data size and distribution change the rankings?
2. Where do the differences come from? Can the causes be found in the behaviour of the hardware and used to make improvements?
3. Do faster algorithms also use less energy, and does this still hold on lower-power cores?
4. Can a program pick a suitable algorithm automatically from the characteristics of the data?

They are answered in sections 2 to 4, section 5, section 7 and section 9 respectively.

## Related work

**Memory and caches.** Unrolled linked lists let several elements share one pointer, which saves space and speeds up traversal [[2]](#references). Chilimbi et al. showed that placing nodes carefully improves the cache behaviour of pointer-based programs [[3]](#references). LaMarca and Ladner restructured three sorting algorithms to suit caches, and total execution time fell for all three [[4]](#references). Khuong and Morin compared several array layouts and found that a sorted array with a good binary search is best for small data, while the Eytzinger layout is usually fastest for large data [[5]](#references).

**Sorting and search structures.** The quicksort in this project goes back to Hoare [[6]](#references). Introspective sorting switches to heapsort when recursion becomes too deep, which avoids degrading to O(N²) [[7]](#references). Work on adaptive sorting describes cost by the disorder of the data as well as its size [[8]](#references); nearly sorted data is included in this project to observe that effect. The red-black tree framework comes from Guibas and Sedgewick [[9]](#references).

**Energy use of algorithms.** On embedded and mobile devices, Bunse et al. found that sorting algorithms differ in energy use, with no direct correlation to time complexity [[10]](#references). Hasan et al. measured Java collections and found that a wrong choice can cost 300% more energy [[11]](#references).

**Energy-saving strategies of processors.** Finishing early to sleep early is not always best. Hoffmann found it close to optimal on an older machine, but on a newer one the optimal allocation did better by over 35% [[12]](#references). Processors that mix core types can save much energy in simulation [[13]](#references), but measurements on Intel hybrid processors are mixed and depend on the type of work [[14]](#references)[[15]](#references).

**Algorithm selection.** Rice set out a general model for choosing an algorithm from the characteristics of a problem [[16]](#references). The automatic selection in section 9 is a problem of this kind.

**Measurement methods.** RAPL readings have been found to correlate highly with power measured at the plug [[17]](#references), but to be inaccurate in low-power states [[14]](#references). The VTune metrics in section 5 follow the Top-Down method [[18]](#references). Seemingly harmless details of an experimental setup can also introduce bias [[19]](#references), which is why section 7.1 alternates the order in which the two core types are tested.

### Comparison with the results of this project

| Finding in the literature | Result in this project | Comparison |
| :--- | :--- | :--- |
| Binary search for small data, the Eytzinger layout for large data [[5]](#references) | Branchless is faster up to 100,000 items, Eytzinger fastest from 500,000 (section 5.3) | Consistent |
| Energy has no direct correlation with time complexity [[10]](#references) | Both sorts are O(N log N) on average, but differ about 2.6 times in energy on nearly sorted data (section 7) | Consistent |
| P-cores are 1.3–3.2 times faster than E-cores [[15]](#references) | 1.33 times faster on average, 0.62–2.48 times across items (section 7.1) | Similar on average, with the linked list as an exception |
| With baseline energy subtracted, E-cores save up to 17% on some work, while P-cores use less on other work [[15]](#references) | Idle power not subtracted; the E-core uses 9% more on average (section 7.1) | Energy is defined differently, so not directly comparable |
| By whole-system energy, P-cores are more efficient for memory-bound code [[14]](#references) | By whole-CPU energy, the P-core also uses less on average (section 7.1) | Same direction, but different work and measurement scope |

What sets this project apart from the studies above is that it compares execution time, memory use and energy with one program under the same test conditions, then uses the measurements to improve binary search and to select algorithms automatically.

## 1. Test method

### Environment

| Item | Details |
| :--- | :--- |
| CPU | Intel Core i7-12700H, pinned to one P-core (section 7.1 also tests an E-core) |
| Memory | 16 GB |
| System | Windows 11, plugged in, Turbo power profile |
| Compiler | GCC 13.2 (MinGW-w64), CMake Release configuration |

### Test data

The data consists of 64-bit integers generated in memory by [`std::mt19937_64`](docs/random_numbers.en.md#2-the-three-main-engine-families) with fixed seeds.

| Distribution | How it is generated |
| :--- | :--- |
| Random | Uniform over the whole 64-bit integer range |
| Nearly sorted | Sorted, then about 1% of the elements are swapped at random |
| Highly duplicate | Uniform from 0 to 100 |

### Measurement

- Five seeds are used (42, 100, 777, 2026, 99999). Each seed has [2 warm-up runs and 10 timed runs](docs/test_method.en.md#benchmark-workflow). The highest and lowest are dropped and the median is taken; the 5 medians are then averaged.
- Nodes of the linked list, hash table and red-black tree come from a preallocated memory pool, so the time the operating system takes to allocate memory is not measured.
- Half of the query keys exist and half do not. Search times in the tables are the **total for all queries**: 32 for linear structures and 100,000 for search structures.
- Algorithms in the same category must give the same result for the same input; otherwise the program stops. All benchmarks passed this check.

## 2. Execution time (5 million items)

Times are in milliseconds, and bold marks the fastest for each operation. Differences within 20% are too small to separate and are not marked.

### 2.1 Linear structures

| Operation | Algorithm | Random | Nearly sorted | Highly duplicate |
| :--- | :--- | ---: | ---: | ---: |
| Build | Array | **5.73** | **5.92** | **5.36** |
| Build | Unrolled linked list | 8.40 | 8.85 | 7.97 |
| Build | Linked list | 11.2 | 12.4 | 11.9 |
| Traverse | Array | **1.60** | **1.65** | **1.52** |
| Traverse | Unrolled linked list | 2.36 | 2.65 | 2.13 |
| Traverse | Linked list | 7.29 | 8.12 | 7.05 |
| 32 searches | Array | 44.9 | 51.0 | 29.2 |
| 32 searches | Unrolled linked list | 51.1 | 57.1 | 32.8 |
| 32 searches | Linked list | 169 | 187 | 112 |

The array is the fastest to traverse, with the unrolled linked list close behind. Each node of the latter stores 14 elements contiguously, which keeps most of the benefit of contiguous access.

### 2.2 Search structures

| Operation | Algorithm | Random | Nearly sorted | Highly duplicate |
| :--- | :--- | ---: | ---: | ---: |
| Build | Hash table | 383 | 408 | **27.4** |
| Build | Red-black tree | 3,629 | 312 | 124 |
| Build | Sorted array | **303** | **53.1** | 126 |
| 100,000 lookups | Hash table | **3.24** | **3.57** | **1.02** |
| 100,000 lookups | Red-black tree | 85.6 | 71.0 | 1.51 |
| 100,000 lookups | Sorted array | 24.0 | 27.0 | 3.71 |

- Hash table lookups are fastest on all three distributions, but its build time is not always the best. On random data, the sorted array (285–337 ms) is faster than the hash table (366–442 ms).
- The red-black tree's build time is the most affected by input order; section 5 explains why.
- Highly duplicate data has only 101 distinct values. The hash table and red-black tree merge duplicate keys, so lookups are very fast.

### 2.3 Sorting

| Operation | Algorithm | Random | Nearly sorted | Highly duplicate |
| :--- | :--- | ---: | ---: | ---: |
| Sort | Quicksort | **352** | 650 | **128** |
| Sort | Merge sort | 485 | **143** | 270 |

On nearly sorted data, quicksort's time varies widely with the seed, from 389 to 976 ms. In two independent tests, seed 2026 was the fastest and 777 and 100 the slowest, which shows that the variation comes mainly from where the perturbations fall.

## 3. Growth with data size

### 3.1 From 1 to 5 million items

Random data, in milliseconds. "Theory" and "Measured" are the ratios of 5 million to 1 million items.

| Operation | Complexity | 1 million | 2 million | 3 million | 4 million | 5 million | Theory | Measured |
| :--- | :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Quicksort | O(N log N) | 62.6 | 129 | 198 | 266 | 352 | 5.58 | 5.61 |
| Merge sort | O(N log N) | 83.2 | 176 | 270 | 369 | 485 | 5.58 | 5.83 |
| Hash table lookup | O(1) | 2.63 | 3.12 | 2.78 | 3.12 | 3.24 | 1.00 | 1.23 |
| Binary search | O(log N) | 12.2 | 15.3 | 16.9 | 19.3 | 24.0 | 1.12 | 1.97 |
| Red-black tree lookup | O(log N) | 36.3 | 55.3 | 61.8 | 67.4 | 85.6 | 1.12 | 2.36 |
| Red-black tree build | O(N log N) | 277 | 859 | 1,510 | 2,273 | 3,629 | 5.58 | 13.12 |
| Linked list traversal | O(N) | 1.13 | 2.83 | 4.16 | 5.51 | 7.29 | 5.00 | 6.44 |
| Array traversal | O(N) | 0.13 | 0.30 | 0.63 | 1.12 | 1.60 | 5.00 | 12.42 |

![Growth curves of the search structures](results/en/growth_charts_rerun/time_search.png)

![Growth curves of sorting](results/en/growth_charts_rerun/time_sort.png)

- **Sorting matches theory.** The measured ratios of both sorts are close to O(N log N).
- **Hash table lookup is close to O(1).** With 5 times the data, the time rises by only about 23%.
- **Array traversal, the red-black tree and binary search grow faster than theory predicts.** Big O assumes that every memory access costs the same, but accesses become slower once the data no longer fits in the cache. The VTune analysis in section 5.2 supports this explanation; for binary search, branch mispredictions also play a part.
- **Hash table build time rises in steps.** From 4 to 5 million items it goes from 198 to 383 ms, because the item count passes the 4.19 million buckets and triggers one more rehash. The sorted array overtakes it at 5 million items mainly because it has just passed that point; it does not mean the hash table always loses on larger data.

The curves for the linear structures are in [time_linear.png](results/en/growth_charts_rerun/time_linear.png).

### 3.2 From 20,000 to 100,000 items

The main rankings are broadly the same at small sizes, except for building an index: on 100,000 random items, the hash table (2.6 ms) is clearly faster than the sorted array (4.5 ms), and the order reverses only at 5 million. The charts are in [time_linear.png](results/en/time_linear.png), [time_search.png](results/en/time_search.png) and [time_sort.png](results/en/time_sort.png).

### 3.3 3D growth curves from 20,000 to 5 million items

The data in the two sections above was measured at different times and has a gap between 100,000 and 1 million items. Ten data sizes were therefore tested in a single run, so that the whole curve can be compared. The first and last results on random data are as follows (ms, with 250 times the data):

| Operation | Complexity | 20,000 | 5 million | Theory | Measured |
| :--- | :--- | ---: | ---: | ---: | ---: |
| Quicksort | O(N log N) | 0.99 | 338 | 389 | 341 |
| Merge sort | O(N log N) | 1.31 | 468 | 389 | 358 |
| Hash table lookup | O(1) | 1.31 | 2.47 | 1.0 | 1.9 |
| Binary search | O(log N) | 7.08 | 21.0 | 1.6 | 3.0 |
| Red-black tree lookup | O(log N) | 8.50 | 71.9 | 1.6 | 8.5 |
| Red-black tree build | O(N log N) | 1.78 | 2,961 | 389 | 1,662 |
| Linked list traversal | O(N) | 0.0255 | 6.96 | 250 | 273 |
| Array traversal | O(N) | 0.0025 | 1.50 | 250 | 608 |

- **Sorting stays close to theory.** Even with 250 times the data, the ratios of both sorts are slightly below the O(N log N) prediction.
- **The red-black tree deviates the most.** Lookup time rises 8.5 times, which is 5.4 times the theoretical ratio; build time rises about 1,660 times, which is 4.3 times the theoretical ratio. The VTune analysis in section 5 shows that both spend much of their time waiting for main memory.
- **Array traversal becomes steeper after 2 million items.** 2 million items take 16 MB and still fit in the 24 MB L3 cache; 3 million do not. The VTune analysis in section 5.2 supports this explanation.

The three charts below use the same algorithm order and time axis, so they can be compared with each other. 3D charts are good for seeing trends; to compare values, use the tables or `growth_full_summary.csv`.

![3D growth curves on random data](results/en/growth_full_charts/growth_3d_random.png)

![3D growth curves on nearly sorted data](results/en/growth_full_charts/growth_3d_nearly_sorted.png)

![3D growth curves on highly duplicate data](results/en/growth_full_charts/growth_3d_highly_duplicate.png)

Nearly sorted and highly duplicate data show a slight bump at 3 million items. It may be related to the state of the system at the time and should not be read as a property of the algorithms (see section 11).

## 4. Additional experiments

### 4.1 When quicksort degrades

With the first element as the pivot, a 1% perturbation does not cause O(N²), because moved elements occasionally become the pivot and split the range. Degradation appears only when the input is **fully ascending** (ms):

| Data size | First-element pivot | Median-of-three pivot |
| ---: | ---: | ---: |
| 20,000 | 25.0 | 0.11 |
| 40,000 | 106.5 | 0.23 |
| 80,000 | 441.5 | 0.46 |

With the first-element pivot, doubling the data takes about 4 times as long, which matches O(N²); with median of three it takes about twice as long. At 80,000 items the two differ by about 957 times, which shows how much the choice of pivot matters. Introspective sorting avoids this degradation by limiting the recursion depth [[7]](#references).

### 4.2 Node placement in memory

In sections 2 and 3, nodes are adjacent in memory, which is the ideal case for a linked list. Here they are scattered at random to simulate fragmentation after long use (1 million random items, ms, **adjacent → scattered**):

| Structure | Traverse | 32 searches |
| :--- | ---: | ---: |
| Array | 0.13 → 0.13 | 5.45 → 6.06 |
| Unrolled linked list | 0.16 → 1.23 | 5.80 → 31.2 |
| Linked list | 1.13 → 61.1 | 27.4 → 1,363 |

Traversing the linked list became about 54 times slower, and the unrolled linked list only about 8 times slower. The array has no nodes, so the difference between its two values is just variation between tests. The scattered tests used 5 timed runs per seed.

### 4.3 Comparison with the standard library

So far, hand-written implementations have been compared only with each other. To check their quality, the C++ standard library was tested under the same conditions (1 million items, ms). By default, standard containers request node memory from the system one node at a time, while the hand-written versions use a memory pool. A version with the "same memory pool" was therefore added, to compare the algorithms alone.

| Operation | Implementation | Random | Nearly sorted | Highly duplicate |
| :--- | :--- | ---: | ---: | ---: |
| Sort | Hand-written quicksort | 63.6 | 64.5 | 24.8 |
| Sort | `std::sort` | 52.8 | 6.41 | 23.2 |
| Sort | Hand-written merge sort | 86.7 | 20.0 | 50.8 |
| Sort | `std::stable_sort` | 64.0 | 9.10 | 33.6 |
| Build | Hand-written hash table | 39.1 | 32.5 | 5.32 |
| Build | `std::unordered_map` | 178 | 146 | 2.31 |
| Build | `std::unordered_map`, same memory pool | 79.1 | 67.8 | 2.26 |
| Build | Hand-written red-black tree | 339 | 45.8 | 24.2 |
| Build | `std::map` | 495 | 80.1 | 25.0 |
| Build | `std::map`, same memory pool | 399 | 52.4 | 24.9 |

- **The hand-written sorts can still be improved.** `std::sort` is about 1.2 times faster than quicksort on random data and 10 times faster on nearly sorted data, where even merge sort is 3.1 times slower than `std::sort`. The hand-written quicksort uses the first element as the pivot, which is a particularly poor choice for nearly ordered data.
- **The hand-written hash table builds faster, but part of the credit goes to the memory pool.** On random data it is 4.6 times faster than the ordinary `std::unordered_map`; with the same memory pool, the gap narrows to 2.0 times. On highly duplicate data, the standard version is about 2.3 times faster.
- **The red-black tree is on a par with `std::map`.** With the same memory pool, build times on random data differ by only about 18%, and the seed ranges overlap, so neither can be called faster.
- Lookup times of binary search and `std::lower_bound` differ by less than 4%.

### 4.4 Continuously updated workloads

The tests so far only build once and then query, which does not show what a red-black tree is for. Here, a structure is built from N random items and then runs a mix of 5,000 operations: single-key lookups, updates (half insertions and half deletions, so the size stays the same), and sums over a range averaging 100 keys.

![Mean operation time of each structure under continuous updates](results/en/dynamic_workload.png)

At 1 million items, the mean time per operation is as follows (microseconds, fastest in bold):

| Workload | Hash table | Red-black tree | Sorted array |
| :--- | ---: | ---: | ---: |
| Mostly lookups: 90% lookup, 10% update | **0.033** | 0.376 | 13.3 |
| Frequent updates: 50% lookup, 50% update | **0.034** | 0.362 | 63.4 |
| Updates and range queries: 50% lookup, 40% update, 10% range | 1,489 | **1.01** | 51.4 |

- **Without range queries, the hash table is fastest.** This holds from 1,000 to 1 million items; at 1 million it is about 11 times faster than the red-black tree.
- **With both range queries and continuous updates, the red-black tree suits large data best.** The hash table keeps no order, so every range query scans all the data; the sorted array moves many elements on every update. The red-black tree does neither.
- **With very little data, the sorted array is faster.** On the same mix of updates and range queries, 1,000 items take 0.071 microseconds with the sorted array and 0.097 with the red-black tree. By 10,000 items the red-black tree leads.

Testing revealed that `memmove` in the Windows runtime is abnormally slow when moving a large block forward by one slot, which made the mixed update workload about 10 times slower for the sorted array at 10,000 items. This project avoids the problem by moving 4 KB at a time, so the table reflects the cost of the data structure itself.

## 5. Memory effects, analysed with VTune

### 5.1 Why input order affects the red-black tree

VTune Memory Access was used to analyse building from 1 million items (single seed):

| Metric | Random | Nearly sorted |
| :--- | ---: | ---: |
| CPU time | 1.88 s | 0.24 s |
| Memory loads | 310 million | 520 million |
| Last-level cache misses | About 8.25 million | None sampled |
| Stalled on memory (Memory Bound) | 60.2% | 14.8% |
| Waiting for main memory (DRAM Bound) | 42.5% | 4.2% |

Random data needs fewer loads yet is about 8 times slower, with most of the time spent waiting for main memory. A reasonable explanation is that the nodes visited during a random insertion are spread throughout memory, so the cache is of little help. This shows that comparison counts or Big O alone cannot predict actual speed.

The counts are sampling estimates. CPU time includes warm-up and VTune's overhead and cannot be compared with section 2.

### 5.2 Why larger data exceeds theory

The same method was used to analyse three operations at different data sizes (random data, single seed). An array of 100,000 items takes only 0.8 MB, while 5 million items take 40 MB, more than the 24 MB L3 cache:

| Operation | Metric | 100,000 | 1 million | 2 million | 5 million |
| :--- | :--- | ---: | ---: | ---: | ---: |
| Array traversal | Time (ms) | 0.024 | 0.24 | 0.51 | 2.74 |
| Array traversal | DRAM Bound | 0.0% | 0.0% | 2.0% | 33.3% |
| Binary search | Time (ms) | 8.5 | 13.0 | 15.5 | 22.6 |
| Binary search | DRAM Bound | 0.0% | 1.2% | 4.8% | 26.2% |
| Red-black tree lookup | Time (ms) | 13.5 | 37.1 | 52.7 | 72.0 |
| Red-black tree lookup | DRAM Bound | 0.6% | 35.4% | 48.8% | 55.3% |

- **Array traversal: supported.** Up to 1 million items, the time grows in step with the data, with almost no waiting for main memory. 5 million items are 5 times the data of 1 million but take 11.3 times as long, with a third of the time spent waiting for main memory.
- **Red-black tree lookup: supported.** From 100,000 to 5 million items, loads rise only 1.5 times, but the time rises 5.3 times. The share stalled on memory (Memory Bound) goes from 25.4% to 76.7%.
- **Binary search: supported, but not the only factor.** From 100,000 to 5 million items, the instructions executed rise 1.32 times, in line with the theoretical 1.34; the time rises 2.6 times, because the mean cycles per instruction go from 2.0 to 4.2. Although the share spent waiting for main memory rises, Memory Bound stays below 6%, and most of the pipeline loss is attributed to front-end stalls and branch mispredictions. A reasonable explanation is that the later the data arrives, the later the branch is resolved, and the more time a wrong guess wastes. The results of removing the branches in section 5.3 support this.

This section uses an `-O2` build with debug information, in which array traversal takes about twice as long as in the release build. Look at the trends, and do not compare the values with other sections. The percentages are sampling estimates and cannot simply be added up.

### 5.3 Improving binary search from the analysis

Since binary search is slowed by branch mispredictions and waiting for memory, each was addressed in turn:

- **Branchless:** the data stays in sorted order, but conditional moves replace conditional jumps, so the CPU does not have to guess which way to go.
- **Eytzinger layout:** in addition to being branchless, the data is stored in the level order of a search tree. The frequently used upper levels are packed into a few cache lines, and data three levels ahead can be prefetched.

![Lookup time of binary search and its improved versions](results/en/search_variants.png)

| Metric | Data size | Original | Branchless | Eytzinger |
| :--- | :--- | ---: | ---: | ---: |
| 100,000 lookups (ms) | 20,000 | 6.41 | 1.43 | 2.13 |
| 100,000 lookups (ms) | 1 million | 12.0 | 4.65 | 2.43 |
| 100,000 lookups (ms) | 5 million | 21.4 | 11.3 | 6.17 |
| Instructions per lookup | 5 million | 244 | 234 | 230 |
| Mean cycles per instruction | 5 million | 4.0 | 2.2 | 1.3 |
| Branch Mispredict | 5 million | 39.0% | 0.0% | 7.4% |
| Memory Bound | 5 million | 3.7% | 70.6% | 37.0% |

- **Removing branches works.** Instruction counts of the three versions are within about 6% of each other, but the branchless version has no branch mispredictions and is 4.5 times faster at 20,000 items.
- **The bottleneck then moves to memory.** At 5 million items, 70.6% of the branchless version's loss comes from memory, so it is only 1.9 times faster. The cost of waiting for memory was therefore present in the original too, but was mostly attributed to branch mispredictions.
- **Rearranging the data reduces the waiting further.** The Eytzinger layout lowers Memory Bound to 37.0% and is 3.5 times faster than the original at 5 million items. It is the fastest from 500,000 items up, while the branchless version is faster at 100,000 items and below. This agrees with Khuong and Morin [[5]](#references).

The price is that building the Eytzinger layout needs temporary space of the same length, and it does not lend itself to insertions, deletions or range queries, so it suits only data that does not change. Build times of both versions are within about 5% of the original. Times are 5-seed means from the release build; VTune metrics come from the `-O2` build with a single seed.

## 6. Memory use (5 million items)

| Structure | Random | Highly duplicate | Composition |
| :--- | ---: | ---: | :--- |
| Array, sorted array | 40.0 MB | 40.0 MB | Data only |
| Unrolled linked list | 45.7 MB | 45.7 MB | One pointer and count per 14 elements |
| Linked list | 80.0 MB | 80.0 MB | One pointer per element |
| Hash table | 187.1 MB | 3.4 KB | Nodes plus bucket array |
| Red-black tree | 200.0 MB | 4.0 KB | Three pointers, count and colour |
| Quicksort | 40.0 MB | 40.0 MB | Data plus a fixed 1 KB stack |
| Merge sort | 80.0 MB | 80.0 MB | Data plus a buffer of the same length |

On highly duplicate data, the hash table and red-black tree merge duplicate keys into counts and keep only 101 nodes, so they use very little memory. This is a design choice of this project; if every item had to be stored separately, the advantage would disappear.

## 7. CPU energy (1 million items)

Energy is read from the RAPL Package counter of Windows Energy Meter. It covers the whole CPU, and **idle power is not subtracted**. Values are in millijoules (mJ), and bold marks the lowest for each operation; differences within 30% are not marked.

| Operation | Algorithm | Random | Nearly sorted | Highly duplicate |
| :--- | :--- | ---: | ---: | ---: |
| Traverse | Array | 4.30 | 4.90 | 3.98 |
| Traverse | Unrolled linked list | 5.21 | 5.49 | 5.20 |
| Traverse | Linked list | 28.5 | 26.9 | 25.7 |
| Build | Hash table | 1,209 | 1,113 | **159** |
| Build | Red-black tree | 7,344 | 1,357 | 629 |
| Build | Sorted array | 1,356 | **206** | 656 |
| 100,000 lookups | Hash table | **92.0** | **81.1** | **26.1** |
| 100,000 lookups | Red-black tree | 993 | 875 | 40.8 |
| 100,000 lookups | Sorted array | 351 | 365 | 86.7 |
| Sort | Quicksort | **1,794** | 1,881 | **654** |
| Sort | Merge sort | 2,380 | **732** | 1,530 |

![3D view of energy](results/en/energy_charts/energy_3d.png)

The white dots are measured values, and the surface is interpolated between them to show the overall shape. Exact values and the variation between seeds are in [energy.png](results/en/energy_charts/energy.png).

- Energy rankings are broadly the same as for execution time. Building a red-black tree from random data uses the most, about 7.3 J, which is 6.1 times as much as the hash table.
- On nearly sorted data, merge sort uses only 39% of quicksort's energy; on highly duplicate data, quicksort uses only 43% of merge sort's.

### 7.1 Do E-cores save energy?

The i7-12700H also has lower-power E-cores. This section runs the same benchmark on both core types (1 million items, 5 seeds), alternating which core goes first for each seed. The table shows the E-core cost relative to the P-core as "time / energy"; above 1 means the E-core is slower or uses more energy.

| Operation | Algorithm | Random | Nearly sorted | Highly duplicate |
| :--- | :--- | ---: | ---: | ---: |
| Lookup | Hash table | 1.77 / 1.38 | 1.75 / 1.37 | 1.27 / 1.05 |
| Lookup | Sorted array | 1.40 / 1.07 | 1.43 / 1.07 | 1.31 / 1.03 |
| Lookup | Red-black tree | 1.21 / 1.00 | 1.18 / 0.91 | 1.14 / 0.86 |
| Build | Hash table | 1.75 / 1.24 | 1.79 / 1.37 | 1.38 / 0.96 |
| Build | Sorted array | 1.32 / 0.99 | 2.12 / 1.55 | 1.51 / 1.01 |
| Build | Red-black tree | 1.20 / 0.96 | 1.10 / 0.90 | 1.05 / 0.83 |
| Sort | Quicksort | 1.30 / 1.03 | 2.48 / 1.83 | 1.57 / 1.14 |
| Sort | Merge sort | 1.34 / 1.02 | 1.81 / 1.29 | 1.47 / 1.20 |
| Traverse | Array | 1.51 / 1.12 | 1.51 / 1.08 | 1.47 / 1.18 |
| Traverse | Linked list | 0.75 / 0.72 | 0.62 / 0.66 | 0.71 / 0.92 |

![E-core compared with P-core](results/en/core_comparison.png)

Dots are geometric means over 5 seeds, and lines run from the minimum to the maximum.

- **The E-core is 33% slower on average but does not save energy.** Over all items it uses 9% more, and 4–11% more for each of the 5 seeds. Mean power of the whole CPU falls from about 27 W to 22 W, which is not enough to offset the longer time. The whole CPU still draws about 10–21 W when idle, and this adds up the longer the work takes; this is the suspected main reason. Schöne et al. measured whole-system energy on the same processor generation and also found P-cores more efficient for memory-bound code, noting that the result is influenced by the power of shared components [[14]](#references).
- **The gap depends on the algorithm.** Quicksort on nearly sorted data suits the E-core least, at 2.5 times the time and 1.8 times the energy. Traversing and searching the linked list is faster on the E-core and uses less energy. The different caches of the two core types may be the reason, but this was not verified. The red-black tree is only 5–21% slower on the E-core and uses the same energy or up to 17% less, though this is within the variation between seeds.
- **The best algorithm hardly changes.** Across 18 comparisons by purpose and distribution, the best choice is identical in 14 for time and 16 for energy. In the others, only the set of tied options grows or shrinks, and the original best is always still in it (differences within 20% for time and 30% for energy count as ties).
- **The break-even point moves.** On nearly sorted data, the number of queries at which the hash table starts to use less total energy than the sorted array rises from about 330,000 on the P-core to about 450,000 on the E-core. Automatic selection should therefore still be recalibrated after changing cores.

Energy here includes the idle power of the whole CPU. The conclusion is therefore that moving a single task to an E-core does not save energy, not that E-cores themselves are less efficient. Results may differ when several tasks run at once, or on devices with very low idle power. One study that subtracts baseline energy did measure lower energy on E-cores for some work [[15]](#references).

## 8. Recommendations

| Need | Recommendation | Notes |
| :--- | :--- | :--- |
| Sequential traversal | Array | Also uses the least memory |
| A list structure is required | Unrolled linked list | Far less affected by fragmentation than an ordinary linked list |
| Many lookups, ample memory | Hash table | Build time jumps when it rehashes |
| Fixed data, limited memory | Sorted array with an improved binary search | Branchless at 100,000 items and below, Eytzinger from 500,000 up |
| Continuous updates, single-key lookups only | Hash table | No efficient range queries |
| Continuous updates with range queries | Red-black tree | At only about 1,000 items, the sorted array is faster |
| Sorting, standard library available | `std::sort` | Never slower than the hand-written sorts on the three distributions |
| Hand-written sort, general data | Quicksort | Do not always use the first element as the pivot |
| Hand-written sort, nearly ordered data | Merge sort | Needs a buffer of the same length |

## 9. Automatic algorithm selection

The recommendations in section 8 require human judgement. This project goes a step further with automatic selection: the program samples the data, then picks the algorithm expected to take the least time or energy. This is an instance of the algorithm selection problem set out by Rice [[16]](#references).

### 9.1 Method

- **Estimate the data's characteristics.** About 512 positions are sampled. The share of misplaced elements is estimated from whether three neighbouring elements change direction, and the amount of duplication is checked. The sample size is fixed and does not grow with the data.
- **Estimate the cost.** The time and power of each algorithm are first measured on this computer at different data sizes and degrees of disorder, then interpolated from the data's characteristics at run time. The cost of an index is its build cost plus the expected number of queries times the cost per query.
- **Pick the lowest.** Sorting chooses between quicksort and merge sort; indexes choose among the hash table, red-black tree and sorted array. The objective can be time or energy.

Calibration showed that the two sorts cross over at about 5–7% misplaced elements: merge sort is faster on more ordered data, and quicksort on less ordered data.

### 9.2 Time validation

Validation used data sizes (35,000 to 2.5 million items) and seeds not used in calibration, and added patterns absent from it, such as reversed data and data that rises then falls. The table gives costs relative to the best choice, which is the fastest one known only after measuring them all. Automatic selection includes the time of the decision itself (median about 20 microseconds).

| Strategy | Sorting: mean | Sorting: worst | Index: mean | Index: worst |
| :--- | ---: | ---: | ---: | ---: |
| **Automatic selection** | **1.02** | **1.08** | **1.02** | **1.27** |
| Always quicksort | 4.15 | 664 | – | – |
| Always merge sort | 1.28 | 2.27 | – | – |
| Always hash table | – | – | 1.31 | 7.73 |
| Always red-black tree | – | – | 3.87 | 12.1 |
| Always sorted array | – | – | 2.16 | 5.54 |

![Automatic selection compared with fixed strategies](results/en/selector_evaluation.png)

- **Its choices are close to the best.** It picked the fastest in 466 of 480 tasks. The 14 misses mostly occurred where two structures cost nearly the same, and were at most 26% slower.
- **Its main value is avoiding the worst cases.** Quicksort's ratio of 664 comes from data that is already ordered, where the first-element pivot degrades. With such data excluded, always using quicksort averages 1.38 times the best, and automatic selection is still better (1.01).

### 9.3 Energy validation

The energy objective was validated with 300,000 and 3 million items, on the three distributions with 2 seeds each. It picked the lowest-energy option in all 60 tasks.

**The fastest is not always the most energy-efficient.** Mean power while building is about 35 W for the hash table and about 25 W for the sorted array. As a result, the two objectives choose different structures in 6 tasks, all at 3 million items. Using the time objective there would cost 0.5–26% more energy.

### 9.4 Continuously updated workloads

The workloads in section 4.4 can also be selected automatically. The program first measures the cost of a single lookup, update and range query for each structure, then estimates the mean cost from the data size and the mix of the three operations. Validation used data sizes (3,000 to 700,000 items) and seeds not used in calibration, with 9 operation mixes, for 72 tasks in total:

| Strategy | Picked the fastest | Mean | Worst |
| :--- | ---: | ---: | ---: |
| **Automatic selection** | **70** | **1.00** | **1.02** |
| Always red-black tree | 26 | 3.63 | 12.4 |
| Always sorted array | 20 | 135 | 2,367 |
| Always hash table | 26 | 474 | 4,393 |

Mean and worst are ratios to the best choice. Each structure is the fastest in 20 to 26 tasks, so none suits every case. Even when it is not the fastest, the red-black tree is at most 12.4 times slower, which makes it the safest fixed choice.

In the first validation, operations were drawn at random. One task set to 0.1% range queries never actually drew any, so the selection was 10.6 times slower than the best. The counts were then made to match the settings exactly and the test was repeated; the table shows the repeated results. This also shows that selection can be far off if the actual mix of operations differs from what the program was told.

### 9.5 Limitations

- Data that rises then falls is treated as ordered, but the standard library sorts it more slowly, so the build cost of the sorted array is underestimated. Such tasks are at most 27% slower.
- The decision itself takes about 20 microseconds, which matters more for very small tasks. For example, with 35,000 sorted items and few distinct values, even the right choice costs about 27% extra.
- In tasks that build once and then only query, the red-black tree was never chosen; it suits the workloads in section 9.4.
- Validation of continuously updated workloads used only uniformly random keys, ranges averaging 100 keys, and half insertions and half deletions. Other cases need recalibration.
- The candidates do not include the improved binary searches or the standard library.
- The data sizes and seeds of the energy validation were not used in calibration, but its three distributions were the same, so it does not prove that the method works on other data.
- The user must supply the expected number of queries. Calibration results apply only to the computer they were measured on; another machine needs recalibration (about 4 minutes).

## 10. Relevance to energy saving in edge computing

Edge devices are limited by battery, cooling and memory. This project compares how much energy different algorithms need to do the same work, so the results can serve as guiding principles for choosing algorithms on edge devices. However, the data was measured on a laptop CPU and **cannot be taken directly as the energy use of an edge device**.

### 10.1 Claims the data supports

Unless noted otherwise, energy values come from section 7 (1 million items, idle power not subtracted).

| Energy-saving topic | Evidence from this project |
| :--- | :--- |
| Energy can be saved without changing hardware | 100,000 lookups on random data take 92 mJ with the hash table and 993 mJ with the red-black tree, a difference of about 11 times |
| Finish early, sleep early | Mean power is about 19–37 W, a far smaller spread than in execution time, so cutting time usually saves energy |
| Lower-power cores do not always save energy | The E-core draws less power on average but takes 33% longer, so it uses about 9% more energy (section 7.1) |
| Choose the algorithm to fit the data | On nearly sorted data, merge sort uses only 39% of quicksort's energy |
| Reduce waiting for main memory | When building a red-black tree from random data, 42.5% is spent waiting for main memory (section 5) |
| Select energy-saving algorithms automatically | The lowest-energy option was picked in all 60 energy validation tasks (section 9.3) |
| Trade memory for energy | At 5 million items, the hash table needs 187 MB and the sorted array only 40 MB |

The nearly sorted case deserves attention: sensor data recorded over time, with only a few late or out-of-order readings, is close to this distribution.

### 10.2 Choosing for the whole duty cycle

Comparing a single operation can lead to the wrong choice. Take nearly sorted data as an example:

| Energy (mJ) | Build | Per 100,000 lookups |
| :--- | ---: | ---: |
| Sorted array | 206 | 365 |
| Hash table | 1,113 | 81 |

The sorted array is cheaper to build and the hash table cheaper to query. From this it follows that the sorted array uses less energy in total up to about 320,000 queries per build, and the hash table beyond that. The choice therefore depends on how often the data is updated and how many queries follow each update. This break-even point is derived from mean values and was not measured directly; given the variation between seeds, treat it only as a rough order of magnitude. The selector in section 9, using separate calibration data, arrives at about 340,000, which is close. The break-even point also rises with data size.

### 10.3 Scope and next steps

Three things in this project cannot be carried over to edge devices:

- **Absolute values and ratios.** Edge devices differ from laptops in power, cache and memory architecture, so the ratios and even the rankings may change. Whether finishing early to sleep early saves the most energy also depends on the hardware [[12]](#references).
- **Whole-device energy.** Only the CPU was measured, not DRAM, wireless transmission or sensors.
- **Energy control.** This project can pick algorithms that use less energy, but it does not adjust CPU frequency, scheduling or sleep.

Next steps, in order:

1. Limit the CPU frequency on the current laptop, and see whether the rankings change. The E-core part is done, and the rankings hardly change (section 7.1).
2. Port automatic selection to a real edge device, recalibrate it, and check whether its choices are still close to the best.
3. Measure whole-device energy on the edge device with an external power meter, to verify the savings.

## 11. Limitations

- **Tested on one laptop only.** Other CPUs have different cache sizes and frequencies, so the ratios will change.
- **Seeds vary more at 5 million items.** Random data mostly varies by 12–47%. Even building an array, which does not depend on the content, varies by 16%, which points to changes in the environment; the cause has not been found. Random and nearly sorted data were measured twice, with means within 13% of each other, and this report uses the second set.
- **5 million items and 1 to 4 million items were tested at different times,** so the slope of the last segment in section 3.1 should not be over-interpreted.
- **The curves in section 3.3 have a bump at 3 million items.** Nearly sorted and highly duplicate data are slow at this size, and still were when measured again. However, some operations on random data also slowed down in that repeat, so the state of the system is the suspected cause; it has not been confirmed. The charts use the original data. Section 3.3 and the two sections before it come from different runs, so values for the same item differ slightly.
- **Energy has limited precision.** Readings include background programs. Most items vary by 15–45% between seeds, and a few by 85–89%. The first test of highly duplicate data was disturbed, so this report uses the repeated results. Net energy after subtracting idle power was poorly reproducible and is not used. RAPL has also been found inaccurate in low-power states [[14]](#references), so idle power readings should be treated with care. DRAM energy cannot be measured, because the reading on this computer is always 0.
- **Two seeds in the E-core comparison were measured again.** When seeds 777 and 2026 were first measured on the E-core, the whole CPU drew about 10 W more than for the other seeds. This was judged to be interference from background programs, so both core types were measured again; the first repeat of 777 was still disturbed and was repeated once more. With all the first-run data, the E-core would use 30% more energy instead of 9%, with almost the same time ratio. The 3 undisturbed seeds on their own give 4–10% more, consistent with the adopted results. A system process also kept about one logical processor busy throughout the tests; its source has not been found, and it affects both core types.
- **The VTune analysis covers only the operations in section 5,** with a single seed. It shows that stalls and slowdowns occur together, but there was no controlled experiment that changed the cache size. Cache-related explanations for other operations are still conjecture.
- **The tests of the standard library, the improved binary searches and continuous updates measured time only,** not energy, and ran at a different time from section 2, so values should not be compared across sections.

## References

1. Shi, W., Cao, J., Zhang, Q., Li, Y., & Xu, L. (2016). Edge Computing: Vision and Challenges. *IEEE Internet of Things Journal*, 3(5), 637–646. [doi:10.1109/JIOT.2016.2579198](https://doi.org/10.1109/JIOT.2016.2579198)
2. Shao, Z., Reppy, J. H., & Appel, A. W. (1994). Unrolling Lists. *Proceedings of the 1994 ACM Conference on LISP and Functional Programming*, 185–195. [doi:10.1145/182409.182453](https://doi.org/10.1145/182409.182453)
3. Chilimbi, T. M., Hill, M. D., & Larus, J. R. (1999). Cache-Conscious Structure Layout. *Proceedings of the ACM SIGPLAN 1999 Conference on Programming Language Design and Implementation*, 1–12. [doi:10.1145/301618.301633](https://doi.org/10.1145/301618.301633)
4. LaMarca, A., & Ladner, R. E. (1999). The Influence of Caches on the Performance of Sorting. *Journal of Algorithms*, 31(1), 66–104. [doi:10.1006/jagm.1998.0985](https://doi.org/10.1006/jagm.1998.0985)
5. Khuong, P.-V., & Morin, P. (2017). Array Layouts for Comparison-Based Searching. *ACM Journal of Experimental Algorithmics*, 22, 1–39. [doi:10.1145/3053370](https://doi.org/10.1145/3053370)
6. Hoare, C. A. R. (1962). Quicksort. *The Computer Journal*, 5(1), 10–16. [doi:10.1093/comjnl/5.1.10](https://doi.org/10.1093/comjnl/5.1.10)
7. Musser, D. R. (1997). Introspective Sorting and Selection Algorithms. *Software: Practice and Experience*, 27(8), 983–993. [doi:10.1002/…AID-SPE117](https://doi.org/10.1002/%28SICI%291097-024X%28199708%2927%3A8%3C983%3A%3AAID-SPE117%3E3.0.CO%3B2-%23)
8. Estivill-Castro, V., & Wood, D. (1992). A Survey of Adaptive Sorting Algorithms. *ACM Computing Surveys*, 24(4), 441–476. [doi:10.1145/146370.146381](https://doi.org/10.1145/146370.146381)
9. Guibas, L. J., & Sedgewick, R. (1978). A Dichromatic Framework for Balanced Trees. *19th Annual Symposium on Foundations of Computer Science*, 8–21. [doi:10.1109/SFCS.1978.3](https://doi.org/10.1109/SFCS.1978.3)
10. Bunse, C., Höpfner, H., Mansour, E., & Roychoudhury, S. (2009). Exploring the Energy Consumption of Data Sorting Algorithms in Embedded and Mobile Environments. *2009 Tenth International Conference on Mobile Data Management*, 600–607. [doi:10.1109/MDM.2009.103](https://doi.org/10.1109/MDM.2009.103)
11. Hasan, S., King, Z., Hafiz, M., Sayagh, M., Adams, B., & Hindle, A. (2016). Energy Profiles of Java Collections Classes. *Proceedings of the 38th International Conference on Software Engineering*, 225–236. [doi:10.1145/2884781.2884869](https://doi.org/10.1145/2884781.2884869)
12. Hoffmann, H. (2013). Racing and Pacing to Idle: An Evaluation of Heuristics for Energy-Aware Resource Allocation. *Proceedings of the Workshop on Power-Aware Computing and Systems*, 1–5. [doi:10.1145/2525526.2525854](https://doi.org/10.1145/2525526.2525854)
13. Kumar, R., Farkas, K. I., Jouppi, N. P., Ranganathan, P., & Tullsen, D. M. (2003). Single-ISA Heterogeneous Multi-Core Architectures: The Potential for Processor Power Reduction. *36th Annual IEEE/ACM International Symposium on Microarchitecture*, 81–92. [doi:10.1109/MICRO.2003.1253185](https://doi.org/10.1109/MICRO.2003.1253185)
14. Schöne, R., Velten, M., Hackenberg, D., & Ilsche, T. (2024). Energy Efficiency Features of the Intel Alder Lake Architecture. *Proceedings of the 15th ACM/SPEC International Conference on Performance Engineering*, 95–106. [doi:10.1145/3629526.3645040](https://doi.org/10.1145/3629526.3645040)
15. Żytko, D., & Badurowicz, M. (2025). Analysis of Performance and Energy Efficiency of Processors with Hybrid Architecture. *Journal of Computer Sciences Institute*, 34, 54–59. [doi:10.35784/jcsi.6690](https://doi.org/10.35784/jcsi.6690)
16. Rice, J. R. (1976). The Algorithm Selection Problem. *Advances in Computers*, 15, 65–118. [doi:10.1016/S0065-2458(08)60520-3](https://doi.org/10.1016/S0065-2458%2808%2960520-3)
17. Khan, K. N., Hirki, M., Niemi, T., Nurminen, J. K., & Ou, Z. (2018). RAPL in Action: Experiences in Using RAPL for Power Measurements. *ACM Transactions on Modeling and Performance Evaluation of Computing Systems*, 3(2), 1–26. [doi:10.1145/3177754](https://doi.org/10.1145/3177754)
18. Yasin, A. (2014). A Top-Down Method for Performance Analysis and Counters Architecture. *2014 IEEE International Symposium on Performance Analysis of Systems and Software*, 35–44. [doi:10.1109/ISPASS.2014.6844459](https://doi.org/10.1109/ISPASS.2014.6844459)
19. Mytkowicz, T., Diwan, A., Hauswirth, M., & Sweeney, P. F. (2009). Producing Wrong Data Without Doing Anything Obviously Wrong! *Proceedings of the 14th International Conference on Architectural Support for Programming Languages and Operating Systems*, 265–276. [doi:10.1145/1508244.1508275](https://doi.org/10.1145/1508244.1508275)

## Appendix: data sources and reproduction

| Content | File (in `results/`) |
| :--- | :--- |
| 20,000 to 100,000 items | `benchmark_results_summary.csv` |
| 1 to 4 million items | `growth_summary.csv` |
| 5 million items | `large_merged_summary.csv` (first run: `large_summary.csv`; repeat: `large_rerun_summary.csv`) |
| 20,000 to 5 million items (3D charts) | `growth_full_summary.csv` (repeat at 3 million: `growth_full_rerun3m_summary.csv`) |
| Quicksort degradation | `pivot_first_summary.csv`, `pivot_median3_summary.csv` |
| Scattered nodes | `scattered_summary.csv` |
| Energy | `energy_merged_summary.csv` (first run: `energy_summary.csv`; repeat: `energy_rerun_summary.csv`) |
| P-core and E-core | `core_performance.csv`, `core_efficiency.csv` (first run and rejected repeat: `archive/core_*.csv`) |
| Automatic selection | `selector_calibration.csv`, `selector_evaluation.csv`, `selector_evaluation_energy.csv` |
| Standard library comparison | `baseline_summary.csv` |
| Improved binary searches | `search_variants_summary.csv` |
| Continuous updates | `dynamic_workload.csv`, `dynamic_calibration.csv`, `dynamic_evaluation.csv` |
| VTune | `vtune/` |

Remove `_summary` from a [file name](FILES.en.md#benchmark-data-results) to get the data for each seed; `core_*` files already have one row per seed. `*_merged` files are merged results and have no per-seed file.

```powershell
.\build\benchmark.exe
.\build\benchmark.exe --sizes 1000000,2000000,3000000,4000000,5000000 --output results\repro_growth.csv
.\build\benchmark.exe --sizes 20000,50000,100000,200000,500000,1000000,2000000,3000000,4000000,5000000 --output results\repro_growth_full.csv
.\build\benchmark.exe --energy --sizes 1000000 --output results\repro_energy.csv
python tools\measure_cores.py --output-dir results\repro_cores
.\build\auto_select.exe calibrate --energy
.\build\auto_select.exe evaluate
.\build\auto_select.exe evaluate --energy
.\build\benchmark.exe --algo HashTable,RedBlackTree,BinarySearch,QuickSort,MergeSort,StdUnorderedMap,StdUnorderedMapPool,StdMap,StdMapPool,StdLowerBound,StdSort,StdStableSort --sizes 100000,1000000 --output results\repro_baseline.csv
.\build\benchmark.exe --algo BinarySearch,StdLowerBound,BranchlessSearch,EytzingerSearch --dist random --sizes 20000,50000,100000,200000,500000,1000000,2000000,3000000,4000000,5000000 --output results\repro_search_variants.csv
.\build\dynamic_benchmark.exe run
.\build\dynamic_benchmark.exe calibrate
.\build\dynamic_benchmark.exe evaluate
```

The first line overwrites `benchmark_results.csv`; `auto_select` and `dynamic_benchmark` overwrite `selector_*.csv` and `dynamic_*.csv` respectively. Build instructions, all options and the VTune commands are in [README.en.md](README.en.md).
