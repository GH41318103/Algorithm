<p align="right">
  <a href="./README.md">繁體中文</a> | 
  <a href="./README_EN.md">English</a>
</p>

---

# Data Structures & Algorithms Benchmarking System
This project is a high-performance benchmarking system developed using a hybrid C/C++ approach, centered on the principles of computer architecture. It moves beyond a reliance on traditional time complexity (Big O notation) by investigating the actual energy consumption—measured in microjoules (µJ)—incurred by hardware as data moves between memory and the CPU. Furthermore, it examines the tangible impact of cache misses and memory overhead on overall system performance and the broader field of green computing.
## Mixed-Language Architecture
This project employs a "single-language, full-stack" architecture, leveraging the low-level control capabilities and object-oriented features of C++ to build an automated benchmarking framework:

* ** C++ Hardware Benchmarking Core **
  * Classic data structures and algorithms are implemented with a focus on efficiency and precise low-level control, eliminating the implicit overhead often introduced by high-level abstractions.
  * The framework integrates Intel®-specific APIs and hardware performance counters, enabling the collection of precise metrics before and after algorithm execution.
* ** Automated Testing Framework **
  * A variety of data generators with statistical randomness are implemented using the `<random>` library.
  * A built-in test executor utilizes the `extern "C"` mechanism to bridge language boundaries, allowing for the secure invocation of core modules written in C.
  * The `<ofstream>` library is used to aggregate multi-dimensional benchmark metrics—such as dataset size, execution time, energy consumption (in Joules), and cache miss rates—and export the results into standard CSV files.
## Benchmarking Matrix
The evaluation system feeds large datasets (based on a size of SIZE = 5,000,000) into eight algorithmic structures—categorized into three major classes—to conduct head-to-head comparisons:
#
### Category 1: Linear Data Structures (3 types) — These tests focus on "cache friendliness," serving primarily to observe how the CPU’s built-in cache prefetching mechanism translates directly into power savings.

1. Hardware behavior of arrays (Array / std::vector):
    In memory, it occupies a single, completely contiguous block of space. Regarding energy consumption: when the CPU reads the first element, it automatically fetches the subsequent data into the L1/L2 cache as well. This results in the highest cache hit rate, extremely fast computation, and optimal energy efficiency.
2. Linked List Hardware Behavior:
    Nodes are scattered throughout the heap, connected to one another via pointers. In terms of energy consumption, the CPU must fetch data from external DRAM every time it traverses to the next node. This leads to frequent cache misses, forcing the CPU to wait repeatedly while continuing to consume power—resulting in extremely high energy consumption.
3. Hardware behavior of an unrolled linked list:
    A compromise approach: instead of storing a single data item, each linked-list node stores a "small array." In terms of energy consumption, this method exhibits both the advantages and disadvantages of the previous approaches; it is used to evaluate how structural refinements can balance memory usage against energy consumption in hardware-constrained environments. The second category consists of search-oriented data structures (three types in total). These are designed to assess the "overhead of pointers and balancing mechanisms"—specifically, how complex data movement and structural modifications, occurring within large-scale datasets, trigger sudden spikes in hardware power consumption.
#

### Category 2: Data Structure Search Operations (3 types in total) — This set of tests focuses on "pointer and balancing overhead," specifically examining how complex data movement and structural changes—occurring within large-scale datasets—trigger instantaneous spikes in hardware power consumption.

4. Hash Table (std::unordered_map) Hardware Behavior: Calculates an array index through a hash function, allowing for direct and precise addressing. Energy Characteristics: Although search operations are performed in constant time (O(1)), when data volume becomes too large and triggers adaptive resizing (rehashing), the hardware must reconfigure a vast space and recalculate all hash values, resulting in a brief and intense energy spike.
5. Red-Black Tree (std::map) Hardware Behavior: A self-balancing binary search tree, where frequent structure adjustments occur during data insertion. Energy Characteristics: Search operations involve rapid pointer jumping between tree nodes. Additionally, during data insertion to maintain balance, the CPU consumes significant energy through actions like rotation and coloring.
6. Binary Search on Sorted Array Hardware Behavior: Searches through a pre-sorted continuous array by dividing it in half. Energy Characteristics: There is no space overhead, and there is no complex structure reorganization. It serves as the baseline for energy consumption compared to the above two methods.
#
## Benchmarking Matrix & Complexity
The evaluation system feeds large datasets (using a baseline size of SIZE = 5,000,000) into eight different algorithmic structures across three major categories, debunking the common myth that "identical Big O complexity implies identical hardware performance."

### 1. Linear Data Structures (Core evaluation criteria: cache friendliness and memory contiguity)
The primary focus is on how the CPU’s built-in cache prefetching mechanism translates directly into improvements in power efficiency and execution speed.

| Data Structure | Best Time | Average time | Worst Time | Space complexity | Memory Overhead / Hardware Review Highlights |
| :--- | :---: | :---: | :---: | :---: | :--- |
| **1. Array / Vector** | O(1) | O(N) | O(N) | O(N) | **Very Low (0%)**: 100% of stored data is valid. Memory is entirely contiguous, cache hit rate is maximized, and power consumption is minimized.。 |
| **2.Linked List** | O(1) | O(N) | O(N) | O(N) | **Very High (+100%–200%)**: Each node requires additional storage for metrics. Memory becomes highly fragmented, triggering frequent **cache misses** and causing a sharp spike in energy consumption.。 |
| **3. Unrolled List**| O(1) | O(N) | O(N) | O(N) | **Intermediate**: Amortize metric overhead by partitioning the internal array. Used to evaluate structural refinement trade-offs in hardware-constrained environments.。 |

### 2.Search Data Structures (Core Evaluation Criteria: Metric Jumps and Balancing Overhead)
The evaluation primarily focuses on the transient spikes in hardware power consumption—driven by complex data movement and structural maintenance—that occur when retrieving a specific record from a large dataset.

| Data Structure | Best Time | Average time | Worst Time | Space complexity | Memory Overhead / Hardware Review Highlights |
| :--- | :---: | :---: | :---: | :---: | :--- |
| **4. Hash Table** | O(1) | O(1) | O(N) | O(N) | **High**: A significant number of empty buckets must be reserved. Under certain conditions that trigger **rehashing (expansion)**, a brief yet intense **energy spike** may be observed.。 |
| **5. Red-Black Tree** | O(1) | O(log N) | O(log N) | O(N) | **High**: Each node stores multiple metrics and color tags. During searches, these metrics fluctuate frequently, and **rotational balancing (rotation)** consumes a significant amount of raw CPU computing power.。 |
| **6. Binary Search**| O(1) | O(log N) | O(log N) | O(N) | **Extremely Low (0%)**: Directly mapped onto a sorted, contiguous array with no additional structural overhead; serves as the **energy consumption baseline** for this evaluation group.。 |

### 3. Sorting Algorithms (Core Evaluation Criteria: Computational Complexity and Frequency of Memory Transfers)
Sorting tasks place prolonged, intensive demands on both the CPU and memory, making them an ideal showcase for observing how the fundamental nature of an algorithm translates directly into heat generation and power consumption (CPU versus DRAM).

| Sorting Algorithms | Best Time | Average time | Worst Time | Auxiliary space complexity | Memory Movement and Allocation Characteristics / Hardware Review Highlights |
| :--- | :---: | :---: | :---: | :---: | :--- |
| **7. Quick Sort** | O(N log N) | O(N log N) | O(N²) | O(log N) | **In-place sorting**: Elements are swapped directly within the original array, requiring virtually no additional memory allocation from the OS and resulting in extremely low power consumption for memory controller communication.。 |
| **8. Merge Sort** | O(N log N) | O(N log N) | O(N log N) | O(N) | **Out-of-place sorting**: The frequent allocation and deallocation of temporary arrays on the heap during the merging process leads to significant **dynamic DRAM power consumption**.。 |

###  Experimental Variables
All test items will be cross-referenced across the following three data characteristics:
1. **Random Data**
2. **Nearly Sorted Data**
3. **Highly Duplicate Data**

---

##  Development and Measurement Toolchain for Windows (Intel CPU)

This system is optimized and implemented for a **Windows 11 + Intel CPU** environment:

1.  **Actual Energy Consumption Measurement**
    *   Integrate **Intel® VTune™ Profiler (`IntelPowerGadgetLib.h`)** to directly read the processor's internal MSRs (Model-Specific Registers) via the `GetCumulativeEnergy` function, thereby obtaining the most accurate energy consumption data—measured in Joules—for the CPU cores and the memory controller (DRAM).。
2.  **Memory and Hardware Cache Analysis (Cache & Heap)**
    *   Use **Intel® VTune™ Profiler (Memory Access Analysis)** to track low-level hotspots, providing a visual representation of the L1/L2/L3 cache miss rate triggered by each line of code.。
    *   Use the **Visual Studio Performance Profiler** to record the peak memory allocation (heap usage).。
3.  **System Output and Visualization**
    *   At the application level, the issue of garbled Chinese characters in the command-line interface (when using UTF-8) is resolved by calling the Windows API `SetConsoleOutputCP(65001)`.。
    *   The generated `CSV` reports will be automatically visualized as scientific plots (e.g., *data volume vs. energy consumption*, *cache miss rate vs. energy consumption*) using a Python (Matplotlib) script.。

```mermaid
graph TD

    classDef cppStyle fill:#1f4e79,stroke:#002060,stroke-width:2px,color:#fff;
    classDef cStyle fill:#2f5597,stroke:#203764,stroke-width:2px,color:#fff;

    subgraph C++_Framework ["C++ Automated Testing Framework"]
        A["1. Random / Special Data Generator (random)"]
        B["2. Test Runner (Test Runner category)"]
        C["3. Data Statistics and CSV File Export (ofstream)"]
    end
    
    subgraph C_Core ["Core of Hardware Evaluation in C"]
        D["1. Wrapping the Windows Intel Power Gadget API"]
        E["2. Analyzing Cache Misses via Intel VTune / VS Profiler"]
        F["3. Underlying implementations of various data structures and algorithms"]
    end

    C++_Framework -->|Through extern 'C' call| C_Core

    class A,B,C cppStyle;
    class D,E,F cStyle;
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

    subgraph MidLevel [2. C99 Pure Algorithm Evaluation Core - Intermediate Layer]
        D[Matrix of Eight Evaluation Approaches<br/>Linear Structures / Searching / Sorting]:::mid
        E[Memory Optimization and Management<br/>Manual Memory Alignment]:::mid
    end

    subgraph BtmLevel [3. Low-Level Hardware Telemetry - Low-Level]
        F[Intel® VTune™ Interface<br/>Physical Power Consumption of CPU / DRAM]:::btm
        G[Intel® VTune™ Telemetry<br/>CPI / Cache Miss Tracing]:::btm
    end

    subgraph OutLevel [4. Evaluation Results Output]
        C[Multi-dimensional Analysis Report Generation Module Automatic Export of CSV / Markdown Reports]:::out
    end

    A --> D
    B --> D
    H --> D
    
    D --> E
    
    E --> F
    E --> G
    
    F --> C
    G --> C
```



