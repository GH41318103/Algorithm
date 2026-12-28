<div align="right">

[中文](test_method.md) | **English**

</div>

# Large-Scale Benchmark Guide for 8 Data Structures and Algorithms

> Documents: [README (home)](../README.en.md) · [Benchmark report](../report.en.md) · [Project specification](specification.en.md) · **Test method** · [Random numbers](random_numbers.en.md) · [File guide](../FILES.en.md)

This project focuses on the execution time and space use of data structures and algorithms. Intel® VTune™ Profiler can additionally analyse CPU hotspots, memory access and microarchitecture bottlenecks; the events available depend on the processor, the VTune analysis type and system support. CPU energy is optional: enabled with `--energy`, it reads RAPL Package energy from Windows Energy Meter and does not need VTune. DRAM energy is not measured.

---

## Core test principles

To keep the hardware measurements precise, the design avoids the traditional approach of reading and writing files on disk and uses **in-memory dynamic generation** throughout.

### 1. Fixed random seeds
* **Controlled variable**: a fixed seed ([random seed](random_numbers.en.md#3-the-truth-about-stdrandom_device), such as `42`) ensures that the algorithms compete on exactly the same data, which removes differences caused by lucky or unlucky input.
* **Repeatability**: fixed seeds let different algorithms be compared under the same input. Several seeds can be used to see how input differences affect execution time.

### 2. Reducing interference at the hardware level
* **Memory pool**: when testing node-based structures such as the linked list and red-black tree, the operating system's native dynamic allocation must not be used. The project preallocates a contiguous memory pool, so that what is observed is the structure's own pointer chasing and not the performance of the system allocator. The difference between adjacent and scattered nodes is in the report, under [node placement in memory](../report.en.md#42-node-placement-in-memory).
* **Warm-up and iteration**: warm-up and repeated timing follow the benchmark's actual settings, and the median reduces occasional system interference. VTune profiling is best run separately, so that the profiler's overhead is not mixed into the ordinary timing results.

---

## Three kinds of test data

All test data is generated dynamically by a high-performance pseudorandom generator (such as the 64-bit [Mersenne Twister](random_numbers.en.md#2-the-three-main-engine-families)), as follows:

1. **Random data**
   * **Generation**: a uniform distribution over the whole 64-bit integer range.
   * **Purpose**: tests the overall hardware performance and the space and time complexity of each structure in the average case.

2. **Nearly sorted data**
   * **Generation**: a fully ascending array is generated first, then elements at random positions are swapped in pairs, according to a small configured perturbation ratio (such as 1%).
   * **Purpose**: targets the weak point of **quicksort**, its choice of pivot, to test whether it degrades to the worst-case time complexity of $O(N^2)$. The results are in the report, under [when quicksort degrades](../report.en.md#41-when-quicksort-degrades).

3. **Highly duplicate data**
   * **Generation**: values are limited to a very small range (such as 0 to 100), or a Zipf distribution is used to simulate real-world hot data.
   * **Purpose**: shows how highly duplicate input affects hash table lookup and insertion time, and how long the red-black tree takes to handle duplicates. Energy and hardware events are not inferred from execution time; they must be measured with `--energy` and VTune respectively.

---

## Hardware focus of the 8 algorithms

The theoretical complexity of each algorithm is in [specification.en.md](specification.en.md#benchmark-matrix-and-theoretical-complexity), and the implementation files are listed in [FILES.en.md](../FILES.en.md#algorithms).

| Test subject | Focus | What can be compared |
| :--- | :--- | :--- |
| **1. Array (Array / Vector)** | Contiguous memory access | Execution time on different distributions; VTune can show memory access where supported. |
| **2. Linked list (Linked List)** | Pointer chasing | Execution time of pointer-based access, and the cache and memory events available. |
| **3. Unrolled linked list (Unrolled List)** | Block access | Execution time and space use of a block-based structure. |
| **4. Hash table (Hash Table)** | Collisions and rehashing | Lookup and insertion time on different distributions; VTune can locate CPU hotspots. |
| **5. Red-black tree (Red-Black Tree)** | Pointers and balancing | Execution time with different input orders; Hotspots shows the hot code. |
| **6. Binary search on an array (Binary Search)** | Branches and random access | Search time; Microarchitecture Exploration can show the supported branch and CPU events. |
| **7. Quicksort (Quick Sort)** | Input distribution and branch behaviour | Execution time on different distributions; Hotspots locates the slow code. |
| **8. Merge sort (Merge Sort)** | Data movement and auxiliary space | Execution time and space use; Memory Access and Memory Consumption can show memory behaviour. |

Each algorithm region is marked through the Intel ITT API with its category, algorithm name, data distribution, data size and seed. Hotspots, Memory Access, Microarchitecture Exploration and Memory Consumption must each be run separately in VTune. The markers help identify regions and do not produce hardware events or energy values; energy is measured separately with `--energy`.

---

## Benchmark workflow

The commands are in [README.en.md](../README.en.md#quick-start), and the measurement details are under [what is measured](../README.en.md#what-is-measured).

```

[ Start ]
    │
    ├──> Loop: run each of the 5 fixed seeds in turn (e.g., 42, 100, 777, 2026, 99999)
    │ │
    │ ├──> Step A: generate the chosen data in memory (random / nearly sorted / highly duplicate)
    │ ├──> (Optional, --energy): measure idle power
    │ ├──> Step B: run a small warm-up loop
    │ ├──> Step C: run the algorithm 10 times
    │ ├──> Drop the extremes and take the [median execution time] for the seed
    │ └──> Step D (optional, --energy): repeat for several seconds and compute the CPU energy per operation
    │
    ├──> Combine: average the medians of the 5 seeds (grand average)
    │
[ Output the benchmark CSV and execution time charts (plus energy charts with --energy) ]

VTune profiling is run separately and produces its own results; the analyses and hardware events available depend on the system.

```
