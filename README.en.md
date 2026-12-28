<div align="right">

[中文](README.md) | **English**

</div>

# Data Structure and Algorithm Benchmarks

Eight data structures and algorithms implemented in C++17, compared by execution time and memory use across different data distributions.

## Documentation

This is the project home page and explains how to build and run it. The other documents are organised by purpose:

| Document | Contents | Read it to learn |
| :--- | :--- | :--- |
| [report.en.md](report.en.md) | Benchmark report: motivation, related work, results, analysis, recommendations and limitations | What the conclusions are |
| [specification.en.md](docs/specification.en.md) | Project specification: architecture, the 8 algorithms and their theoretical complexity | What is tested and why |
| [test_method.en.md](docs/test_method.en.md) | Test method: how the three kinds of data are generated, and the benchmark workflow | How the tests work |
| [random_numbers.en.md](docs/random_numbers.en.md) | Random numbers: how C++ `<random>` works and what to watch for | Why the data is reproducible |
| [FILES.en.md](FILES.en.md) | File guide: the purpose of each file and the source of each dataset | Where to find something |

For a first read, take [specification.en.md](docs/specification.en.md), [test_method.en.md](docs/test_method.en.md) and [report.en.md](report.en.md) in that order.

## Quick start

```powershell
cmake -S . -B build -G "MinGW Makefiles"
cmake --build build -j 8
ctest --test-dir build -j 7        # unit tests
.\build\benchmark.exe              # full benchmark, about 1 minute on an i7-12700H
python tools\plot_results.py       # draw charts, requires matplotlib
```

In VS Code, use the matching entries under Run Task. When benchmarking, plug in the power supply and close other programs. Do not run two benchmarks at once, because both are pinned to the same core.

Results are written to `results/`. **Each run overwrites files with the same name**, so use `--output` with another path to keep earlier results:

- `benchmark_results.csv`: the median for each seed
- `benchmark_results_summary.csv`: the mean, minimum and maximum of the seed medians
- `time_*.png`, `memory.png`, `energy.png`, `energy_3d.png`: charts (the last two only when energy data is available)
- `growth_3d_*.png`: 3D growth curves, one per distribution (requires at least 3 data sizes)

## File structure

Headers are in `include/` and implementations in `src/`, with matching file names. [FILES.en.md](FILES.en.md) describes every file.

| Algorithm | File (.h / .cpp) |
| :--- | :--- |
| 1. Array | `array_list` |
| 2. Linked list | `linked_list` |
| 3. Unrolled linked list | `unrolled_linked_list` |
| 4. Hash table | `hash_table` |
| 5. Red-black tree | `red_black_tree` |
| 6. Binary search on a sorted array | `binary_search` |
| 7. Quicksort | `quick_sort` |
| 8. Merge sort | `merge_sort` |

| Improved versions and baselines | File (.h / .cpp) |
| :--- | :--- |
| Branchless binary search | `branchless_search` |
| Eytzinger layout | `eytzinger_search` |
| Standard library | `std_baseline` |

| Automatic selection | Role |
| :--- | :--- |
| `algorithm_selector` | Samples the data to estimate its characteristics, then picks an algorithm from calibration data |
| `auto_select` (.cpp only) | Standalone program for calibration and validation |
| `dynamic_workload` | Continuously updated workloads: generation, timing and automatic selection |
| `dynamic_benchmark` (.cpp only) | Benchmarks, calibrates and validates continuously updated workloads |

| Test framework | Role |
| :--- | :--- |
| `memory_pool` | Preallocated memory pool for nodes, 64-byte aligned |
| `data_generator` | Generates the three data distributions and the query keys with `mt19937_64` |
| `benchmark_case` | Wraps the algorithms and baselines in a common interface and registers them |
| `test_runner` | Warm-up, repeated timing, statistics and result comparison |
| `csv_writer`, `options` | CSV output, command-line options |
| `energy_meter` | Optional CPU energy measurement |
| `platform`, `vtune_marker` | Timer, P-core or E-core pinning and UTF-8 console; ITT markers |

To add an algorithm, create its `.h` and `.cpp`, add an entry to `make_all_cases()` in `src/benchmark_case.cpp` (set the last argument to `true` to make it optional and leave it out of the default benchmark), and add the `.cpp` to `CMakeLists.txt`. To show it in the charts, also add it to the name table in `tools/plot_results.py`.

## What is measured

[test_method.en.md](docs/test_method.en.md) covers data generation and the full workflow. [specification.en.md](docs/specification.en.md#core-benchmark-matrix) explains why these algorithms were chosen.

| Category | Operations |
| :--- | :--- |
| Linear | `build` appends N items one by one; `traverse` visits and sums them; `search` runs 32 linear searches |
| Search | `build` creates the index (for binary search, copy then sort); `search` runs 100,000 queries |
| Sort | `sort` sorts N items |

- Half of the query keys exist and half do not. The `search` time in the CSV files is the **total for all queries**.
- Each seed has 2 warm-up runs and 10 timed runs. The highest and lowest are dropped, the median is taken, and the medians of 5 seeds are averaged.
- Very short read-only operations are repeated in batches and averaged, so that timer resolution does not limit them.
- Algorithms in the same category must give the same result for the same input; otherwise the program stops.
- `memory_bytes` is the space the data structure actually uses. For sorting, it is the data plus auxiliary space.
- Energy columns have values only with `--energy`; see [CPU energy](#cpu-energy).

## Common experiments

```powershell
# The 5-million-item baseline used in the documents
.\build\benchmark.exe --sizes 5000000 --output results\large.csv

# Quicksort degradation: fully ascending data, first-element pivot versus median of three
.\build\benchmark.exe --algo QuickSort --dist nearly_sorted --perturb 0 --sizes 20000,40000,80000 --output results\pivot_first.csv
.\build\benchmark.exe --algo QuickSort --dist nearly_sorted --perturb 0 --sizes 20000,40000,80000 --pivot median3 --output results\pivot_median3.csv

# Cost of pointer chasing when nodes are scattered in memory
.\build\benchmark.exe --algo Array,LinkedList,UnrolledLinkedList --node-layout scattered --sizes 1000000 --output results\scattered.csv
```

Run `.\build\benchmark.exe --help` for all options. The results are in the report, under [quicksort degradation](report.en.md#41-when-quicksort-degrades) and [node placement in memory](report.en.md#42-node-placement-in-memory).

## Baselines and continuously updated workloads

The improved binary searches and the standard library baselines do not run by default. Select them with `--algo`:

```powershell
# Compare with the standard library; names ending in Pool use the same memory pool as this project's structures
.\build\benchmark.exe --algo QuickSort,StdSort,HashTable,StdUnorderedMap,StdUnorderedMapPool --sizes 1000000 --output results\my_baseline.csv

# Binary search and its two improved versions
.\build\benchmark.exe --algo BinarySearch,BranchlessSearch,EytzingerSearch --dist random --sizes 100000,1000000 --output results\my_search.csv

# Mixed lookups, insertions, deletions and range queries; overwrites results\dynamic_*.csv
.\build\dynamic_benchmark.exe run          # about 5 minutes
.\build\dynamic_benchmark.exe calibrate    # about 2 minutes
.\build\dynamic_benchmark.exe evaluate     # about 3 minutes
python tools\plot_improvements.py          # draw the charts for report sections 4.4 and 5.3
```

`plot_results.py` supports only the 8 main algorithms and cannot draw these results.

The results are in the report, under [comparison with the standard library](report.en.md#43-comparison-with-the-standard-library), [continuously updated workloads](report.en.md#44-continuously-updated-workloads) and [improving binary search](report.en.md#53-improving-binary-search-from-the-analysis).

## CPU energy

```powershell
.\build\benchmark.exe --energy --sizes 1000000 --output results\energy.csv
python tools\plot_results.py results\energy_summary.csv --output-dir results\energy_charts
```

After timing, each operation is repeated for another 2 seconds (adjustable with `--energy-seconds`), and the energy difference is read from the `RAPL_Package0_PKG` counter of Windows Energy Meter. The command above takes about 11 minutes. Avoid combining it with the default 9 data sizes, which would take over an hour.

| Column | Meaning |
| :--- | :--- |
| `cpu_energy_j` | Net energy of one operation, with idle power subtracted |
| `cpu_package_energy_j` | Energy of the whole CPU during one operation, nothing subtracted |
| `idle_power_w` | Mean idle power over the 3 seconds before each dataset is tested |
| `dram_energy_j` | Not measured, always `N/A` |

- Like the time, the energy for `search` is the **total for all queries**.
- Readings cover the whole CPU, including background programs and integrated graphics. Close other programs and compare several seeds.
- **Use `cpu_package_energy_j` as the main figure when comparing algorithms.** Net energy depends on the idle power estimate, so changes in background load can distort it noticeably or even make it negative. In two repeated runs on an i7-12700H with 1 million random items (hash table and both sorts), unsubtracted energy differed by 1–19%, while net energy differed by up to about 2 times. The energy charts therefore use unsubtracted energy.
- In `energy_3d.png` only the white dots are measured. The surface is interpolated between them and is suited to seeing the overall shape; use `energy.png` to read or compare values.
- Preparation such as restoring the input is excluded in proportion to its time, assuming it draws the same power as the operation itself.
- The three main programs run on a P-core by default. Add `--core efficiency` to use an E-core; this reports an error if the CPU has none. To compare the two core types:

```powershell
python tools\measure_cores.py    # measure both core types in turn, about 25 minutes; overwrites results\core_*.csv
python tools\plot_cores.py       # print the ratios and draw the chart
```

- Energy results are in the report, under [CPU energy](report.en.md#7-cpu-energy-1-million-items), [do E-cores save energy](report.en.md#71-do-e-cores-save-energy) and [relevance to energy saving in edge computing](report.en.md#10-relevance-to-energy-saving-in-edge-computing).

## Automatic algorithm selection

```powershell
.\build\auto_select.exe calibrate --energy    # measure costs and power on this computer, about 4 minutes
.\build\auto_select.exe evaluate              # validate time, about 3 minutes
.\build\auto_select.exe evaluate --energy     # validate energy, about 5 minutes
python tools\plot_selection.py                # draw the validation results
```

Results are saved in `results/selector_*.csv` and overwritten on each run. Calibrate again after changing the computer or the build settings. To use it in a program:

```cpp
const CostModel model = CostModel::load("results/selector_calibration.csv");
auto_sort(data, model);                                      // choose a sort and run it
AutoIndex index(data, 300000, model, Objective::Energy);     // expect 300,000 queries, minimise energy
index.contains(key);
```

The method, validation results and limitations are in the report, under [automatic algorithm selection](report.en.md#9-automatic-algorithm-selection).

## Interactive web page

Open `web/index.html` in a browser; no installation or network connection is needed. Switch between Chinese and English at the top right, or open it with `?lang=en` to start in English. The page shows results measured in advance and does not time anything itself.

After measuring again, update the page with:

```powershell
python tools\build_web.py
```

The sources are in `web/src/` (`page.html`, `style.css`, `app.js`). `web/index.html` is generated by the script, so do not edit it directly. The cost estimates in `app.js` match those in `algorithm_selector.cpp` and `dynamic_workload.cpp`; if you change a formula, change it in both places.

The page text is written in Chinese and English pairs: `t("中文", "English")` in `app.js`, and the `data-en` attribute in `page.html`. Update both languages when making changes. The research questions are a short version of the report's [motivation and aims](report.en.md#motivation-and-aims), the conclusions match section 8 and the edge computing section matches section 10, so change them in both places; the speedups are calculated from the measurements.

For talks, press Present at the top right to show one page at a time in full screen, with text enlarged to fit the screen.

| Key | Action |
| :--- | :--- |
| ← →, Page Up / Page Down | Change page; also works with presentation clickers |
| Home, End | First page, last page |
| ↑ ↓ | Adjust the selected slider or menu |
| T | Switch between chart and data table, on pages that have one |
| Esc | Exit |

Add `?slide=5` to the address to start at page 5 (this does not enter full screen automatically).

[web/slides.en.pdf](web/slides.en.pdf) is the same presentation as a PDF, for handouts or as a backup ([Chinese version](web/slides.pdf)). After updating the page, export it again; this needs Edge or Chrome:

```powershell
python tools\export_slides.py
```

## Notes on interpreting the results

- **By default, the linked list is an ideal case.** The memory pool allocates its nodes in order, so they are adjacent in memory and hardware prefetching still works. To see pointer chasing after fragmentation, use `--node-layout scattered`.
- **A 1% perturbation is not enough to make quicksort O(N²).** Moved elements occasionally become the pivot and split the range. Use `--perturb 0` to see quadratic growth.
- **Duplicate keys are handled differently.** The hash table and red-black tree merge duplicates into one node with a count, so highly duplicate data gives at most 101 nodes. The array still stores all N items.
- **Hash table `build` includes rehashing.** Nodes come from the memory pool, but the bucket array is reallocated as it grows, so the time does not always rise smoothly with N.
- The same seed gives the same data only with the same compiler and standard library, because the C++ standard does not specify the algorithms behind distributions such as `uniform_int_distribution`. [random_numbers.en.md](docs/random_numbers.en.md#1-core-design-separate-engine-and-distribution) explains the difference between engines and distributions.

## VTune

```powershell
cmake -S . -B build-vtune -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=RelWithDebInfo -DBENCHMARK_WITH_VTUNE_ITT=ON
cmake --build build-vtune -j 8
& "$env:VTUNE_PROFILER_2026_DIR\bin64\vtune.exe" -collect hotspots -result-dir vtune_hotspots -- .\build-vtune\benchmark.exe --sizes 300000 --seeds 42 --output results\vtune_run.csv
& "$env:VTUNE_PROFILER_2026_DIR\bin64\vtune.exe" -report hotspots -r vtune_hotspots -group-by task
```

`RelWithDebInfo` keeps function names. Regions have two levels: `Search/HashTable [random, size=300000, seed=42]`, and `HashTable/build` inside it.

The analysis is in the report, under [the effect of memory, analysed with VTune](report.en.md#5-memory-effects-analysed-with-vtune).

To compare memory stalls across data sizes (report sections 5.2 and 5.3), run the following in an administrator PowerShell. It takes about 9 minutes and writes to `results\vtune\`:

```powershell
powershell -ExecutionPolicy Bypass -File tools\vtune_memory.ps1
```
