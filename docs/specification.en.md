<div align="right">

[中文](specification.md) | **English**

</div>

# Data Structures & Algorithms Benchmarking System
### A benchmark of the performance and space efficiency of classic data structures and algorithms

> Documents: [README (home)](../README.en.md) · [Benchmark report](../report.en.md) · **Project specification** · [Test method](test_method.en.md) · [Random numbers](random_numbers.en.md) · [File guide](../FILES.en.md)

This project focuses on the execution time, memory use and hardware behaviour of data structures and algorithms. Besides time complexity (Big O), it uses Intel® VTune™ Profiler to analyse CPU hotspots, memory access and microarchitecture bottlenecks. VTune results are stored separately. CPU energy is optional: enabled with `--energy`, it reads RAPL Package energy through Windows Energy Meter. DRAM energy is not measured.

## System architecture (single language)

The project uses a single language throughout. It relies on the low-level control of C++, together with its object-oriented features, to build an automated framework:

*   **C++ benchmark core**
    *   Efficient, plain implementations of classic data structures and algorithms, without the hidden overhead of high-level objects.
*   **C++ automated test framework**
    *   A generator based on [`<random>`](random_numbers.en.md) that produces varied data with well-defined statistical properties.
    *   A [test runner](test_method.en.md#benchmark-workflow) that measures execution time and exports the test data and results as standard `CSV` files.
    *   VTune reports and benchmark CSV files are produced separately and are not merged automatically. The CPU energy columns in the CSV have values only with `--energy`; otherwise they are `N/A`.

## Core benchmark matrix

The system feeds large data (with `SIZE = 5,000,000` as the baseline) into 8 algorithms in the three categories below and compares them with one another.

### Category 1: linear data structures (3) — cache locality and memory access

1. Array (Array / std::vector):
    One contiguous block of memory, suited to observing sequential access, cache prefetching and execution time.

2. Linked list (Linked List):
    Nodes connected by pointers. Pointer chasing can reduce memory locality, which makes it suitable for examining cache and memory access with VTune.

3. Unrolled linked list (Unrolled Linked List):
    A compromise. Each node holds a small array, which shows how grouping elements affects memory locality, access latency and space use.

### Category 2: search data structures (3) — pointer chasing, data access and balancing cost

4. Hash table (Hash Table / std::unordered_map):
    Computes an index with a hash function. The benchmark shows lookup time, memory access, and how rehashing affects execution time and allocation.

5. Red-black tree (Red-Black Tree / std::map):
    A self-balancing binary search tree. Searches follow node pointers; the rotations and recolouring during insertion are points for analysing branch behaviour and execution time.

6. Binary search on a sorted array (Binary Search on Sorted Array):
    Repeatedly halves a sorted contiguous array. It serves as a baseline for search time and memory access.

### Category 3: sorting algorithms (2) — computation, branch behaviour and memory movement

7. Quicksort (Quick Sort):
    Sorts in place by swapping elements within the original array. Hotspots and Microarchitecture Exploration can be used to analyse execution time and bottlenecks such as branches.

8. Merge sort (Merge Sort):
    Sorts out of place, moving data through temporary space. Memory Access and Memory Consumption can be used to analyse its memory behaviour and use.

## Benchmark matrix and theoretical complexity

The system feeds large data (with `SIZE = 5,000,000` as the baseline) into 8 algorithms in the three categories below, to challenge the common belief that the same Big O means the same hardware performance:

### 1. Linear data structures (focus: cache friendliness and contiguous memory)
Compares the execution time and memory behaviour of contiguous and pointer-based access. Cache-related results depend on the events VTune can actually collect. The results are in the report, under [linear structures](../report.en.md#21-linear-structures).

| Data structure | Best time | Average time | Worst time | Space complexity | Space overhead / hardware focus |
| :--- | :---: | :---: | :---: | :---: | :--- |
| **1. Array (Array / Vector)** | O(1) | O(N) | O(N) | O(N) | Contiguous memory; shows sequential access time and cache locality. |
| **2. Linked list (Linked List)** | O(1) | O(N) | O(N) | O(N) | Each node also stores a pointer; shows the time and memory access of pointer chasing. |
| **3. Unrolled linked list (Unrolled List)** | O(1) | O(N) | O(N) | O(N) | Arrays inside blocks reduce pointer overhead; shows memory locality and space use. |

### 2. Search data structures (focus: pointer chasing and balancing cost)
Compares execution time, memory access and the cost of maintaining the structure over many lookups. The results are in the report, under [search structures](../report.en.md#22-search-structures).

| Data structure / algorithm | Best time | Average time | Worst time | Space complexity | Space overhead / hardware focus |
| :--- | :---: | :---: | :---: | :---: | :--- |
| **4. Hash table (Hash Table)** | O(1) | O(1) | O(N) | O(N) | Needs bucket space; shows how rehashing affects execution time and memory allocation. |
| **5. Red-black tree (Red-Black Tree)** | O(1) | O(log N) | O(log N) | O(N) | Nodes store several pointers and a colour; shows the time of pointer access, branches and balancing. |
| **6. Binary search on an array (Binary Search)** | O(1) | O(log N) | O(log N) | O(N) | Searches a sorted contiguous array; a baseline for search time and memory behaviour. |

### 3. Sorting algorithms (focus: computation and memory movement)
Compares execution time, branch behaviour and memory movement. The results are in the report, under [sorting](../report.en.md#23-sorting).

| Sorting algorithm | Best time | Average time | Worst time | Auxiliary space | Memory movement and allocation / hardware focus |
| :--- | :---: | :---: | :---: | :---: | :--- |
| **7. Quicksort (Quick Sort)** | O(N log N) | O(N log N) | O(N²) | O(log N) | In place; Hotspots and Microarchitecture Exploration show execution time and branch bottlenecks. |
| **8. Merge sort (Merge Sort)** | O(N log N) | O(N log N) | O(N log N) | O(N) | Moves data through temporary space; Memory Access and Memory Consumption show memory behaviour and use. |

### Data variables
Every test is run on the following three kinds of data (generation is described in [test_method.en.md](test_method.en.md#three-kinds-of-test-data)):
1. **Random data**
2. **Nearly sorted data**
3. **Highly duplicate data**

---

## Development and profiling tools on Windows (Intel CPU)

The project is developed on **Windows 11 with an Intel CPU**. The benchmark and VTune produce their results separately, and VTune does not write into the benchmark CSV. The commands are in [README.en.md](../README.en.md#vtune) and the analysis is in [report section 5](../report.en.md#5-memory-effects-analysed-with-vtune).

1. **Hotspots**: analyses hot functions and code, execution time, CPU utilisation and call stacks.
2. **Memory Access and Microarchitecture Exploration**: analyse memory access, cache behaviour and CPU microarchitecture bottlenecks, depending on the processor and the hardware events available.
3. **Memory Consumption**: analyses memory use and allocation; its results are separate from the benchmark timing CSV.
4. **ITT region markers**: each algorithm test is named `category/algorithm [distribution, size, seed]`, so that the algorithm and input can be identified in VTune. The markers do not start collection themselves; Memory Consumption must be selected as a separate analysis type.
    *   The VS Code build task uses the ITT SDK located by `VTUNE_PROFILER_2026_DIR`; in CMake, enable it with `-DBENCHMARK_WITH_VTUNE_ITT=ON`.
5. **System output and visualisation**
    *   The Windows API call `SetConsoleOutputCP(65001)` fixes garbled UTF-8 Chinese text in the console.
    *   By default the benchmark tests 20,000 to 100,000 items in steps of 10,000 (change this with `--sizes`), which gives several points per chart. The CSV records the category, structure, distribution, data size, seed and median execution time. With `--energy`, `cpu_energy_j` is the energy of one operation with idle power subtracted, and `cpu_package_energy_j` is the energy without subtraction; `dram_energy_j` is always `N/A`. A Python (Matplotlib) script plots execution time against data size, and adds energy charts when energy data is available.
6. **CPU energy measurement (optional)**: the commands are in [README.en.md](../README.en.md#cpu-energy) and the results in [report section 7](../report.en.md#7-cpu-energy-1-million-items).
    *   After timing, `--energy` repeats each operation for several seconds, reads the energy difference from `RAPL_Package0_PKG`, and converts it to joules per operation, so the timing results are not affected.
    *   Readings cover the whole CPU, including background programs and integrated graphics. Idle power is measured before each dataset is tested, to estimate net energy. Net energy is easily affected by background load, so `cpu_package_energy_j`, without subtraction, is the main figure for comparing algorithms.
    *   DRAM energy is not measured: on the i7-12700H laptop used for development, the DRAM counter always reads 0.

```mermaid
graph TD
    %% Styles
    classDef cppStyle fill:#1f4e79,stroke:#002060,stroke-width:2px,color:#fff;
    %% Nodes
    subgraph C++_Framework ["C++ automated test framework"]
        A["1. Random / special data generator (random)"]
        B["2. Test runner (TestRunner class)"]
        C["3. Statistics and CSV export (ofstream)"]
        M["4. Optional: CPU energy (--energy)"]
    end
    
    subgraph Profiler ["Intel VTune Profiler (separate analysis)"]
        D["1. Hotspots: execution time and CPU hotspots"]
        E["2. Memory Access / Microarchitecture: memory and CPU bottlenecks"]
    end

    %% VTune analyses benchmark runs separately
    C++_Framework -->|profiled at run time| Profiler

    class A,B,C,M cppStyle;
    class D,E cppStyle;
```
## Flowchart

```mermaid
graph TD
    %% High-contrast styles (black text #000000 stays legible in light and dark themes)
    classDef top fill:#4fc3f7,stroke:#0288d1,stroke-width:2px,color:#000000;
    classDef mid fill:#d7ccc8,stroke:#5d4037,stroke-width:2px,color:#000000;
    classDef btm fill:#ff8a65,stroke:#d84315,stroke-width:2px,color:#000000;
    classDef out fill:#81c784,stroke:#2e7d32,stroke-width:2px,color:#000000;
    
    %% Dark high-contrast styles for the outer boxes
    style TopLevel fill:#1e1e1e,stroke:#4fc3f7,stroke-width:1px,color:#ffffff
    style MidLevel fill:#1e1e1e,stroke:#d7ccc8,stroke-width:1px,color:#ffffff
    style BtmLevel fill:#1e1e1e,stroke:#ff8a65,stroke-width:1px,color:#ffffff
    style OutLevel fill:#1e1e1e,stroke:#81c784,stroke-width:1px,color:#ffffff

    %% 1. Top level: input and control
    subgraph TopLevel [1. Test control and environment - top]
        A[Varied data generation<br/>Random / Nearly Sorted]:::top
        B[Test life cycle control<br/>Warm-up / Executing]:::top
        H[Noise isolation<br/>P-core affinity / raised priority]:::top
    end

    %% 2. C++ benchmark core
    subgraph MidLevel [2. C++ benchmark core - middle]
        D[Matrix of 8 benchmarks<br/>Linear / search / sort]:::mid
        E[Memory control<br/>Manual memory alignment]:::mid
    end

    %% 3. VTune profiling
    subgraph BtmLevel [3. VTune profiling]
        F[Intel® VTune™ Hotspots<br/>Execution time / CPU utilisation]:::btm
        G[Intel® VTune™ Memory Access / Microarchitecture<br/>Memory and CPU bottlenecks]:::btm
    end

    %% 4. Benchmark output
    subgraph OutLevel [4. Benchmark output]
        C[Benchmark CSV / time charts / optional energy charts]:::out
    end

    %% VTune results are kept separate from the benchmark CSV
    subgraph VtuneOut [5. Separate VTune results]
        J[VTune profiling report]:::out
    end

    %% One-way connections
    A --> D
    B --> D
    H --> D
    
    D --> E
    
    E --> F
    E --> G
    
    F --> J
    G --> J
```
