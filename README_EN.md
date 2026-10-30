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
