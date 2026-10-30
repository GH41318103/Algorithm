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
     