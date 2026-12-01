<p align="right">
  <a href="./README.md">繁體中文</a> | 
  <a href="./README_EN.md">English</a>
</p>

---

# Data Structures & Algorithms Performance and Space-Usage Benchmark
This project evaluates data structures and algorithms using execution time, memory usage, and hardware performance characteristics. In addition to time complexity (Big O), Intel® VTune™ Profiler can analyze CPU hotspots, memory access, and microarchitectural bottlenecks. VTune results are stored separately; this project does not currently measure or report RAPL CPU/DRAM energy.
## Language Architecture
This project employs a "single-language, full-stack" architecture, leveraging the low-level control capabilities and object-oriented features of C++ to build an automated benchmarking framework:

* **C++ Benchmark Core**
  * Classic data structures and algorithms are implemented with a focus on efficiency and precise low-level control, eliminating the implicit overhead often introduced by high-level abstractions.
* **C++ Automated Test Framework**
  * A variety of data generators with statistical randomness are implemented using the `<random>` library.
  * The test runner records algorithm execution times and exports test inputs and results to standard CSV files.
  * VTune reports are generated separately and are not automatically merged into the benchmark CSV; the energy columns in the CSV are currently `N/A`.
## Benchmarking Matrix
The evaluation system feeds large datasets (based on a size of SIZE = 5,000,000) into eight algorithmic structures—categorized into three major classes—to conduct head-to-head comparisons:
#
### Category 1: Linear Data Structures (3 types) — These tests examine cache locality and memory access behavior.

1. Hardware behavior of arrays (Array / std::vector):
    It occupies a contiguous block of memory, making it useful for examining sequential access, cache prefetching, and execution time.
2. Linked List Hardware Behavior:
    Nodes are connected by pointers. Pointer chasing can reduce memory locality, making cache and memory-access behavior useful profiling targets.
3. Hardware behavior of an unrolled linked list:
    A compromise approach: each linked-list node stores a "small array." It can be used to compare how block layout affects memory locality, access latency, and space usage.
#

### Category 2: Data Structure Search Operations (3 types in total) — These tests examine pointer traversal, data access, and balancing overhead.

4. Hash Table (std::unordered_map) Hardware Behavior: Calculates an array index through a hash function. Profiling can compare lookup time and memory access, and examine the effects of resizing (rehashing) on execution time and allocation.
5. Red-Black Tree (std::map) Hardware Behavior: A self-balancing binary search tree. Searches traverse node pointers; rotations and recoloring during insertion provide useful points for examining branch behavior and execution time.
6. Binary Search on Sorted Array Hardware Behavior: Searches a sorted contiguous array by dividing it in half. It serves as a baseline for comparing search time and memory-access behavior.
#
## Benchmarking Matrix & Complexity
The evaluation system feeds large datasets (using a baseline size of SIZE = 5,000,000) into eight different algorithmic structures across three major categories, debunking the common myth that "identical Big O complexity implies identical hardware performance."

### 1. Linear Data Structures (Core evaluation criteria: cache friendliness and memory contiguity)
The primary focus is on the relationship between cache prefetching, memory locality, and execution time.

| Data Structure | Best Time | Average time | Worst Time | Space complexity | Memory Overhead / Hardware Review Highlights |
| :--- | :---: | :---: | :---: | :---: | :--- |
| **1. Array / Vector** | O(1) | O(N) | O(N) | O(N) | Contiguous memory is useful for examining cache locality and sequential-access performance. |
| **2.Linked List** | O(1) | O(N) | O(N) | O(N) | Each node has pointer overhead; pointer chasing can increase memory latency and cache misses. |
| **3. Unrolled List**| O(1) | O(N) | O(N) | O(N) | **Intermediate**: Amortize metric overhead by partitioning the internal array. Used to evaluate structural refinement trade-offs in hardware-constrained environments.。 |

### 2.Search Data Structures (Core Evaluation Criteria: Metric Jumps and Balancing Overhead)
The evaluation focuses on lookup time, memory access, and structural-maintenance overhead when searching large datasets.

| Data Structure | Best Time | Average time | Worst Time | Space complexity | Memory Overhead / Hardware Review Highlights |
| :--- | :---: | :---: | :---: | :---: | :--- |
| **4. Hash Table** | O(1) | O(1) | O(N) | O(N) | Reserves buckets; profiling can show the effect of **rehashing (expansion)** on execution time and allocation. |
| **5. Red-Black Tree** | O(1) | O(log N) | O(log N) | O(N) | Each node stores pointers and color metadata; profiling can examine pointer access, branches, and balancing-operation time. |
| **6. Binary Search**| O(1) | O(log N) | O(log N) | O(N) | Searches a sorted contiguous array; serves as a baseline for search time and memory access. |

### 3. Sorting Algorithms (Core Evaluation Criteria: Computational Complexity and Frequency of Memory Transfers)
Sorting tasks can be used to compare CPU execution time, branch behavior, and memory movement.

| Sorting Algorithms | Best Time | Average time | Worst Time | Auxiliary space complexity | Memory Movement and Allocation Characteristics / Hardware Review Highlights |
| :--- | :---: | :---: | :---: | :---: | :--- |
| **7. Quick Sort** | O(N log N) | O(N log N) | O(N²) | O(log N) | In-place sorting; profiling can examine branch behavior and execution time. |
| **8. Merge Sort** | O(N log N) | O(N log N) | O(N log N) | O(N) | Out-of-place sorting uses temporary space and moves data; profiling can examine memory access and usage. |

###  Experimental Variables
All test items will be cross-referenced across the following three data characteristics:
1. **Random Data**
2. **Nearly Sorted Data**
3. **Highly Duplicate Data**

---

## Development and Profiling Toolchain for Windows (Intel CPU)

This project is developed in a **Windows 11 + Intel CPU** environment. The benchmark and VTune generate separate results; VTune does not write into the benchmark CSV.

1. **Hotspots**: Analyze function/source hotspots, execution time, CPU utilization, and call stacks.
2. **Memory Access and Microarchitecture Exploration**: Analyze memory access, cache-related behavior, and CPU bottlenecks when supported by the processor and available hardware events.
3. **Memory Consumption**: Analyze memory usage and allocations separately from the benchmark timing CSV.
4. **ITT task annotations**: Each measured algorithm section is labeled as `category/algorithm [distribution, size, seed]`, for example `linear/array [random, size=..., seed=...]`, making the algorithm and input conditions easier to identify in VTune. Annotations do not start collection; select Memory Consumption separately when you need allocation analysis.
    *   The VS Code build task uses the ITT SDK under `VTUNE_PROFILER_2026_DIR`. With CMake, enable it using `-DBENCHMARK_WITH_VTUNE_ITT=ON`.
5. **System Output and Visualization**
    *   At the application level, the issue of garbled Chinese characters in the command-line interface (when using UTF-8) is resolved by calling the Windows API `SetConsoleOutputCP(65001)`.
    *   By default, the benchmark tests sizes from 20,000 through 100,000 in increments of 10,000 (customizable with `--sizes`) so plots contain multiple points for each trend. The CSV records category, structure, distribution, size, seed, and median execution time. The `cpu_energy_j` and `dram_energy_j` fields are currently `N/A`. The Python (Matplotlib) script plots data size versus execution time by category and distribution.

```mermaid
graph TD

    classDef cppStyle fill:#1f4e79,stroke:#002060,stroke-width:2px,color:#fff;
    classDef cStyle fill:#2f5597,stroke:#203764,stroke-width:2px,color:#fff;

    subgraph C++_Framework ["C++ Automated Testing Framework"]
        A["1. Random / Special Data Generator (random)"]
        B["2. Test Runner (Test Runner category)"]
        C["3. Data Statistics and CSV File Export (ofstream)"]
    end
    
    subgraph Profiler ["Intel VTune Profiler (separate analysis)"]
        D["1. Hotspots: execution time and CPU hotspots"]
        E["2. Memory Access / Microarchitecture: memory and CPU bottlenecks"]
    end

    C++_Framework -->|Runs benchmark| Profiler

    class A,B,C cppStyle;
    class D,E cppStyle;
```
## Flow chart

```mermaid
graph TD
    classDef top fill:#4fc3f7,stroke:#0288d1,stroke-width:2px,color:#000000;
    classDef mid fill:#d7ccc8,stroke:#5d4037,stroke-width:2px,color:#000000;
    classDef btm fill:#ff8a65,stroke:#d84315,stroke-width:2px,color:#000000;
    classDef out fill:#81c784,stroke:#2e7d32,stroke-width:2px,color:#000000;
    
    style TopLevel fill:#1e1e1e,stroke:#4fc3f7,stroke-width:1px,color:#ffffff
    style MidLevel fill:#1e1e1e,stroke:#d7ccc8,stroke-width:1px,color:#ffffff
    style BtmLevel fill:#1e1e1e,stroke:#ff8a65,stroke-width:1px,color:#ffffff
    style OutLevel fill:#1e1e1e,stroke:#81c784,stroke-width:1px,color:#ffffff

    subgraph TopLevel [1. Test Control and Environmental Optimization - Top Level]
        A[Diverse Data Generation<br/>Random / Nearly Sorted]:::top
        B[Test Lifecycle Control<br/>Warm-up / Executing]:::top
        H[Environmental Noise Isolation Control<br/>P-Core Affinity / Fixed Frequency]:::top
    end

    subgraph MidLevel [2. C++ Algorithm Benchmark Core - Intermediate Layer]
        D[Matrix of Eight Evaluation Approaches<br/>Linear Structures / Searching / Sorting]:::mid
        E[Memory Optimization and Management<br/>Manual Memory Alignment]:::mid
    end

    subgraph BtmLevel [3. VTune Profiling]
        F[Intel® VTune™ Hotspots<br/>Execution time / CPU utilization]:::btm
        G[Intel® VTune™ Memory Access / Microarchitecture<br/>Memory and CPU bottlenecks]:::btm
    end

    subgraph OutLevel [4. Benchmark Results]
        C[Benchmark CSV / execution-time plots]:::out
    end

    subgraph VtuneOut [5. Separate VTune Results]
        J[VTune profiling reports]:::out
    end

    A --> D
    B --> D
    H --> D
    
    D --> E
    
    E --> F
    E --> G
    
    F --> J
    G --> J
```



