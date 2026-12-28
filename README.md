<div align="right">

**中文** | [English](README.en.md)

</div>

# 資料結構與演算法效能評測

以 C++17 實作 8 種資料結構與演算法，比較不同資料分布下的執行時間與記憶體使用。

## 文件導覽

本文件是專案的首頁，說明如何建置與執行。其他文件依用途分開：

| 文件 | 內容 | 適合的時機 |
| :--- | :--- | :--- |
| [report.md](report.md) | 評測報告：研究動機、相關研究、結果、分析、選用建議與限制 | 想知道結論 |
| [specification.md](docs/specification.md) | 專題規格：系統架構、8 種演算法與理論複雜度 | 想了解測什麼、為什麼測 |
| [test_method.md](docs/test_method.md) | 測試方法：三種資料的產生方式與評測流程 | 想了解怎麼測 |
| [random_numbers.md](docs/random_numbers.md) | 亂數產生：C++ `<random>` 的原理與使用注意 | 想了解資料為何可重現 |
| [FILES.md](FILES.md) | 檔案說明：每個檔案的功能與數據來源 | 想找某個檔案 |

第一次閱讀建議依序看 [specification.md](docs/specification.md)、[test_method.md](docs/test_method.md)、[report.md](report.md)。

## 快速開始

```powershell
cmake -S . -B build -G "MinGW Makefiles"
cmake --build build -j 8
ctest --test-dir build -j 7        # 單元測試
.\build\benchmark.exe              # 完整評測，i7-12700H 約 1 分鐘
python tools\plot_results.py       # 繪圖，需要 matplotlib
```

VS Code 可直接使用「執行工作」中的對應項目。評測時請接上電源並關閉其他程式，且不要同時執行兩個 benchmark（兩者會固定在同一顆核心）。

結果輸出到 `results/`，**每次執行會覆寫同名檔案**，要保留請用 `--output` 指定其他路徑：

- `benchmark_results.csv`：每個種子的中位數
- `benchmark_results_summary.csv`：各種子中位數的平均、最小與最大值
- `time_*.png`、`memory.png`、`energy.png`、`energy_3d.png`：圖表（後兩者只在有能量資料時產生）
- `growth_3d_*.png`：3D 成長曲線，每種分布一張（需要至少 3 種資料量）

## 檔案結構

標頭檔在 `include/`，實作在 `src/`，檔名一一對應。每個檔案的用途見 [FILES.md](FILES.md)。

| 演算法 | 檔案（.h / .cpp） |
| :--- | :--- |
| 1. 陣列 | `array_list` |
| 2. 鏈結串列 | `linked_list` |
| 3. 分塊鏈結串列 | `unrolled_linked_list` |
| 4. 雜湊表 | `hash_table` |
| 5. 紅黑樹 | `red_black_tree` |
| 6. 陣列二分搜尋 | `binary_search` |
| 7. 快速排序 | `quick_sort` |
| 8. 合併排序 | `merge_sort` |

| 改良版與對照組 | 檔案（.h / .cpp） |
| :--- | :--- |
| 無分支二分搜尋 | `branchless_search` |
| Eytzinger 排列 | `eytzinger_search` |
| 標準函式庫 | `std_baseline` |

| 自動選擇 | 職責 |
| :--- | :--- |
| `algorithm_selector` | 抽樣判斷資料特徵，依校準數據選擇演算法 |
| `auto_select`（只有 .cpp） | 校準與驗證用的獨立程式 |
| `dynamic_workload` | 持續更新的工作負載：產生、計時與自動選擇 |
| `dynamic_benchmark`（只有 .cpp） | 持續更新的評測、校準與驗證程式 |

| 測試框架 | 職責 |
| :--- | :--- |
| `memory_pool` | 節點用的預先配置記憶體池，64 位元組對齊 |
| `data_generator` | 以 `mt19937_64` 產生三種分布的資料與查詢鍵 |
| `benchmark_case` | 將各演算法與對照組包裝成共同介面，並集中登錄 |
| `test_runner` | 暖機、重複計時、統計與結果比對 |
| `csv_writer`、`options` | CSV 輸出、命令列參數 |
| `energy_meter` | 選用的 CPU 能量量測 |
| `platform`、`vtune_marker` | 計時器、固定於 P-Core 或 E-Core、UTF-8 主控台；ITT 標記 |

新增演算法：建立 `.h`/`.cpp`，在 `src/benchmark_case.cpp` 的 `make_all_cases()` 加一筆（最後設為 `true` 即為選用，不列入預設評測），並將 `.cpp` 加入 `CMakeLists.txt`。若要出現在圖表中，再加入 `tools/plot_results.py` 的名稱表。

## 量測內容

資料的產生方式與完整流程見 [test_method.md](docs/test_method.md)，選擇這些演算法的理由見 [specification.md](docs/specification.md#核心評測矩陣-benchmarking-matrix)。

| 類別 | 操作 |
| :--- | :--- |
| 線性 | `build` 逐一加入 N 筆；`traverse` 走訪加總；`search` 線性搜尋 32 次 |
| 搜尋 | `build` 建立索引（二分搜尋為複製後排序）；`search` 查詢 100,000 次 |
| 排序 | `sort` 排序 N 筆 |

- 查詢鍵一半存在、一半不存在。CSV 中的 `search` 時間是**全部查詢的總和**。
- 每個種子暖機 2 次、計時 10 次，去除最大與最小值後取中位數，再對 5 個種子平均。
- 極短的唯讀操作會批次重複後取平均，避免受限於計時器解析度。
- 同類別的演算法對同一輸入必須得到相同結果，否則程式中止。
- `memory_bytes` 是資料結構實際使用的空間；排序為資料加輔助空間。
- 能量欄位只有使用 `--energy` 時才有數值，見「CPU 能量」。

## 常用實驗

```powershell
# 文件中的 500 萬筆基準
.\build\benchmark.exe --sizes 5000000 --output results\large.csv

# 快速排序退化：完全升序，首元素 pivot 對照三數取中
.\build\benchmark.exe --algo QuickSort --dist nearly_sorted --perturb 0 --sizes 20000,40000,80000 --output results\pivot_first.csv
.\build\benchmark.exe --algo QuickSort --dist nearly_sorted --perturb 0 --sizes 20000,40000,80000 --pivot median3 --output results\pivot_median3.csv

# 節點散落於記憶體時的指標追蹤成本
.\build\benchmark.exe --algo Array,LinkedList,UnrolledLinkedList --node-layout scattered --sizes 1000000 --output results\scattered.csv
```

完整參數見 `.\build\benchmark.exe --help`。實驗結果見報告的[快速排序何時退化](report.md#41-快速排序何時退化)與[節點在記憶體中的位置](report.md#42-節點在記憶體中的位置)。

## 對照組與持續更新的工作負載

改良版二分搜尋與標準函式庫對照組預設不執行，需以 `--algo` 指定：

```powershell
# 與標準函式庫比較；名稱結尾的 Pool 代表使用與自製結構相同的記憶體池
.\build\benchmark.exe --algo QuickSort,StdSort,HashTable,StdUnorderedMap,StdUnorderedMapPool --sizes 1000000 --output results\my_baseline.csv

# 二分搜尋與兩種改良版
.\build\benchmark.exe --algo BinarySearch,BranchlessSearch,EytzingerSearch --dist random --sizes 100000,1000000 --output results\my_search.csv

# 查詢、插入、刪除與範圍查詢混合；會覆寫 results\dynamic_*.csv
.\build\dynamic_benchmark.exe run          # 約 5 分鐘
.\build\dynamic_benchmark.exe calibrate    # 約 2 分鐘
.\build\dynamic_benchmark.exe evaluate     # 約 3 分鐘
python tools\plot_improvements.py          # 繪製報告 4.4 與 5.3 節的圖
```

`plot_results.py` 只支援 8 種演算法，不能用來繪製這些結果。

結果見報告的[與標準函式庫比較](report.md#43-與標準函式庫比較)、[持續更新的工作負載](report.md#44-持續更新的工作負載)與[依分析結果改良二分搜尋](report.md#53-依分析結果改良二分搜尋)。

## CPU 能量

```powershell
.\build\benchmark.exe --energy --sizes 1000000 --output results\energy.csv
python tools\plot_results.py results\energy_summary.csv --output-dir results\energy_charts
```

計時完成後，每個操作再重複執行 2 秒（可用 `--energy-seconds` 調整），由 Windows Energy Meter 的 `RAPL_Package0_PKG` 計數器取得能量差。上面的指令約需 11 分鐘；不建議搭配預設的 9 級資料量，會超過 1 小時。

| 欄位 | 意義 |
| :--- | :--- |
| `cpu_energy_j` | 單次操作的淨能量，已扣除閒置功耗 |
| `cpu_package_energy_j` | 單次操作期間整顆 CPU 的能量，未扣除 |
| `idle_power_w` | 該組資料測試前 3 秒的平均閒置功率 |
| `dram_energy_j` | 不量測，固定為 `N/A` |

- `search` 的能量與時間一樣，是**全部查詢的總和**。
- 讀數涵蓋整顆 CPU，包含背景程式與內顯。量測時請關閉其他程式，並使用多個種子比較。
- **比較演算法時以 `cpu_package_energy_j` 為主。** 淨能量取決於閒置功率的估計，背景負載變動時會明顯偏差，甚至為負值。在 i7-12700H 上以 100 萬筆隨機資料重測兩輪（雜湊表與兩種排序），未扣除的能量相差 1–19%，淨能量最多差到約 2 倍。能量圖因此使用未扣除的能量。
- `energy_3d.png` 只有白點是實測值，曲面是點與點之間的內插，適合看整體起伏；要讀數值或比較請用 `energy.png`。
- 還原輸入等準備工作依時間比例排除，並假設其功率與操作本身相同。
- 三個主程式預設固定在 P-Core 執行；加上 `--core efficiency` 可改用 E-Core，CPU 沒有 E-Core 時會報錯。比較兩種核心：

```powershell
python tools\measure_cores.py    # 輪流量測兩種核心，約 25 分鐘；會覆寫 results\core_*.csv
python tools\plot_cores.py       # 印出倍率並繪圖
```

- 能量結果見報告的 [CPU 能量](report.md#7-cpu-能量100-萬筆)、[改用 E-Core 是否更省電](report.md#71-改用-e-core-是否更省電)與[與邊緣運算節能的關聯](report.md#10-與邊緣運算節能的關聯)。

## 自動選擇演算法

```powershell
.\build\auto_select.exe calibrate --energy    # 量測這台電腦的成本與功率，約 4 分鐘
.\build\auto_select.exe evaluate              # 驗證時間，約 3 分鐘
.\build\auto_select.exe evaluate --energy     # 驗證能量，約 5 分鐘
python tools\plot_selection.py                # 繪製驗證結果
```

結果存於 `results/selector_*.csv`，重跑會覆寫。換電腦或編譯設定時必須重新校準。在程式中使用：

```cpp
const CostModel model = CostModel::load("results/selector_calibration.csv");
auto_sort(data, model);                                      // 選擇排序法並排序
AutoIndex index(data, 300000, model, Objective::Energy);     // 預期查詢 30 萬次，以省電為目標
index.contains(key);
```

方法、驗證結果與限制見報告的[自動選擇演算法](report.md#9-自動選擇演算法)。

## 互動展示網頁

直接以瀏覽器開啟 `web/index.html`，不需要安裝或網路。右上角可切換中文與英文，網址加上 `?lang=en` 則直接以英文開啟。網頁顯示的是預先量測的結果，不會重新計時。

重新量測後，執行以下指令更新網頁：

```powershell
python tools\build_web.py
```

原始檔在 `web/src/`（`page.html`、`style.css`、`app.js`）；`web/index.html` 由腳本產生，請勿直接修改。`app.js` 的成本估計與 `algorithm_selector.cpp`、`dynamic_workload.cpp` 相同，修改公式時兩邊要一起改。

網頁文字為中英成對撰寫：`app.js` 寫成 `t("中文", "English")`，`page.html` 的英文寫在 `data-en`。修改時兩種語言都要更新。「研究問題」是報告[研究動機與目的](report.md#研究動機與目的)的精簡版，「結論與選用建議」的內容與 `report.md` 第 8 節一致，「與邊緣運算節能的關聯」與第 10 節一致，修改建議時兩邊要一起改；其中的倍率由量測資料自動計算。

口頭報告時，按右上角的「簡報模式」可全螢幕逐頁顯示，字級依螢幕自動放大。

| 按鍵 | 功能 |
| :--- | :--- |
| ← →、Page Up／Page Down | 換頁，也適用於簡報筆 |
| Home、End | 第一頁、最後一頁 |
| ↑ ↓ | 調整目前選取的滑桿或選單 |
| T | 切換曲線圖與數據表（有數據表的頁面） |
| Esc | 結束 |

網址加上 `?slide=5` 可直接從第 5 頁開始（不會自動進入全螢幕）。

[web/slides.pdf](web/slides.pdf) 是同一份簡報的 PDF，可作為講義或現場備用（[英文版](web/slides.en.pdf)）。網頁更新後重新輸出，需要 Edge 或 Chrome：

```powershell
python tools\export_slides.py
```

## 解讀結果時請注意

- **鏈結串列預設是理想情況。** 節點由記憶體池依序配置，在記憶體中相鄰，硬體預取仍然有效。要觀察碎片化後的指標跳躍，請用 `--node-layout scattered`。
- **1% 擾動不足以讓快速排序呈現 O(N²)。** 被移動的元素偶爾成為 pivot，會切開區間。要看到平方成長請用 `--perturb 0`。
- **重複鍵的處理不同。** 雜湊表與紅黑樹將重複鍵合併為一個節點並計數，因此高重複資料下最多只有 101 個節點；陣列仍保存全部 N 筆。
- **雜湊表的 `build` 包含擴容。** 節點來自記憶體池，但桶陣列在擴容時會重新配置，所以時間不一定隨 N 平滑增加。
- 相同種子只保證在同一編譯器與標準函式庫下重現；C++ 標準未規定 `uniform_int_distribution` 等分布的演算法。引擎與分布的差別見 [random_numbers.md](docs/random_numbers.md#一-核心設計哲學雙層分離架構decoupling)。

## VTune

```powershell
cmake -S . -B build-vtune -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=RelWithDebInfo -DBENCHMARK_WITH_VTUNE_ITT=ON
cmake --build build-vtune -j 8
& "$env:VTUNE_PROFILER_2026_DIR\bin64\vtune.exe" -collect hotspots -result-dir vtune_hotspots -- .\build-vtune\benchmark.exe --sizes 300000 --seeds 42 --output results\vtune_run.csv
& "$env:VTUNE_PROFILER_2026_DIR\bin64\vtune.exe" -report hotspots -r vtune_hotspots -group-by task
```

`RelWithDebInfo` 保留函式名稱。區段分兩層：`Search/HashTable [random, size=300000, seed=42]` 與其中的 `HashTable/build`。

分析結果見報告的[以 VTune 分析記憶體的影響](report.md#5-以-vtune-分析記憶體的影響)。

要比較不同資料量下的記憶體停頓（報告 5.2、5.3 節），請在系統管理員 PowerShell 執行以下指令，約需 9 分鐘，結果輸出到 `results\vtune\`：

```powershell
powershell -ExecutionPolicy Bypass -File tools\vtune_memory.ps1
```
