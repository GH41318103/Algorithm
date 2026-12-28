<div align="right">

**中文** | [English](FILES.en.md)

</div>

# 專案檔案說明

> 文件導覽：[README（首頁）](README.md) · [評測報告](report.md) · [專題規格](docs/specification.md) · [測試方法](docs/test_method.md) · [亂數產生](docs/random_numbers.md) · **檔案說明**

本文件說明專案中每個檔案的用途。

## 從哪裡看起

| 想了解的內容 | 檔案 |
| :--- | :--- |
| 評測結果與結論 | [report.md](report.md)，Word 版為 [report.docx](report.docx) |
| 互動圖表 | [web/index.html](web/index.html)，以瀏覽器開啟 |
| 建置與執行 | [README.md](README.md) |
| 某個演算法的實作 | `include/` 的同名 `.h` 與 `src/` 的同名 `.cpp` |
| 原始數據 | `results/` |

## 資料夾

| 資料夾 | 內容 |
| :--- | :--- |
| `include/` | 標頭檔：類別與函式的宣告 |
| `src/` | 實作檔，以及三個執行檔的主程式 |
| `test/` | 單元測試 |
| `tools/` | 繪圖、產生網頁與 VTune 分析的腳本 |
| `web/` | 互動展示網頁 |
| `results/` | 評測數據與圖表 |
| `docs/` | 說明文件：專題規格、測試方法與亂數產生 |
| `.vscode/` | VS Code 設定 |
| `build/`、`build-vtune/` | 建置產物，由 CMake 產生，不納入版本控制 |

## 根目錄與說明文件

文件都有中英兩種版本，`*.en.md` 為同名中文檔案的英文版，修改時須一併更新。

| 檔案 | 功能 |
| :--- | :--- |
| [README.md](README.md) | 首頁：文件導覽、建置、執行、參數與解讀結果的注意事項 |
| [FILES.md](FILES.md) | 本文件 |
| [report.md](report.md) | 完整評測報告 |
| `report.docx` | 報告的 Word 版，圖片已嵌入 |
| [docs/specification.md](docs/specification.md) | 專題規格：系統架構、評測項目與理論複雜度 |
| [docs/test_method.md](docs/test_method.md) | 專題規格：測試資料的產生方式與評測流程 |
| [docs/random_numbers.md](docs/random_numbers.md) | C++ `<random>` 標準庫的說明，為產生測試資料的依據 |
| `CMakeLists.txt` | 建置設定：列出原始檔、執行檔、單元測試與 VTune 選項 |
| `.gitignore` | 不納入版本控制的檔案 |

## 演算法

每項都有 `include/<名稱>.h` 與 `src/<名稱>.cpp` 兩個檔案。

### 8 種主要演算法

| 名稱 | 功能 |
| :--- | :--- |
| `array_list` | 1. 陣列：元素存放於連續記憶體 |
| `linked_list` | 2. 單向鏈結串列：每個節點存放一個元素 |
| `unrolled_linked_list` | 3. 分塊鏈結串列：每個節點存放最多 14 個元素 |
| `hash_table` | 4. 雜湊表：以鏈結處理碰撞，元素過多時桶數加倍 |
| `red_black_tree` | 5. 紅黑樹：自平衡二元搜尋樹 |
| `binary_search` | 6. 已排序陣列與二分搜尋 |
| `quick_sort` | 7. 快速排序：原地排序，可選擇三種 pivot 策略 |
| `merge_sort` | 8. 合併排序：穩定排序，需要等長的暫存空間 |

### 改良版與對照組

| 名稱 | 功能 |
| :--- | :--- |
| `branchless_search` | 無分支二分搜尋，避免分支預測錯誤 |
| `eytzinger_search` | 將資料改為搜尋樹的層序排列並預取，減少等待記憶體 |
| `std_baseline` | 標準函式庫的對照組，如 `std::sort`、`std::unordered_map` |

### 自動選擇與動態工作負載

| 名稱 | 功能 |
| :--- | :--- |
| `algorithm_selector` | 抽樣判斷資料特徵，再依校準數據選出成本最低的演算法 |
| `dynamic_workload` | 產生並執行查詢、更新與範圍查詢混合的工作，並為其選擇資料結構 |

## 測試框架

同樣各有 `.h` 與 `.cpp` 兩個檔案。

| 名稱 | 功能 |
| :--- | :--- |
| `benchmark_case` | 將各演算法包裝成共同介面並集中登錄；新增演算法時修改此處 |
| `test_runner` | 暖機、重複計時、統計，並比對各演算法的結果是否一致 |
| `data_generator` | 以固定種子產生隨機、近乎已排序與高重複的資料及查詢鍵 |
| `memory_pool` | 節點用的預先配置記憶體池，可設定節點連續或散落 |
| `energy_meter` | 透過 Windows 計數器讀取 CPU 能量 |
| `platform` | 高解析度計時、固定於 P-Core 或 E-Core、主控台 UTF-8 設定 |
| `vtune_marker` | 標記測試區段，供 VTune 辨識 |
| `options` | 解析 `benchmark` 的命令列參數 |
| `csv_writer` | 將結果寫成 CSV |

## 主程式與單元測試

| 檔案 | 產生的執行檔 | 功能 |
| :--- | :--- | :--- |
| `src/benchmark.cpp` | `benchmark` | 主要評測：執行時間、記憶體用量與能量 |
| `src/auto_select.cpp` | `auto_select` | 校準與驗證自動選擇 |
| `src/dynamic_benchmark.cpp` | `dynamic_benchmark` | 評測動態工作負載，並校準與驗證其自動選擇 |
| `test/unit_tests.cpp` | `unit_tests` | 以標準函式庫為對照，驗證演算法與測試框架 |

## 工具腳本

| 檔案 | 功能 |
| :--- | :--- |
| `tools/plot_results.py` | 將 `benchmark` 的 `*_summary.csv` 繪製成圖表，含 3D 圖 |
| `tools/plot_selection.py` | 繪製自動選擇的驗證結果 |
| `tools/plot_improvements.py` | 繪製改良版二分搜尋與動態工作負載的結果 |
| `tools/measure_cores.py` | 在 P-Core 與 E-Core 上輪流執行 `benchmark` |
| `tools/plot_cores.py` | 比較兩種核心的時間與能量並繪圖 |
| `tools/plot_english.py` | 沿用上述腳本，繪製 `report.en.md` 使用的英文圖表 |
| `tools/build_web.py` | 將數據與 `web/src/` 合併成 `web/index.html` |
| `tools/export_slides.py` | 將網頁的簡報輸出成 PDF |
| `tools/vtune_memory.ps1` | 以 VTune 分析記憶體停頓與 CPU 管線損失，需系統管理員權限 |

## 互動展示網頁

| 檔案 | 功能 |
| :--- | :--- |
| `web/index.html` | 完成的網頁，可離線使用；由腳本產生，請勿直接修改 |
| `web/slides.pdf`、`web/slides.en.pdf` | 簡報的中、英文 PDF；由腳本產生 |
| `web/src/page.html` | 網頁的結構與文字 |
| `web/src/style.css` | 版面與配色 |
| `web/src/app.js` | 圖表、互動控制與自動選擇的計算 |

## 評測數據（`results/`）

### 主要評測

數據與報告章節的對應見[報告附錄](report.md#附錄資料來源與重現方式)。下表各項都有兩個檔案，`*_merged` 除外：

- `<名稱>.csv`：每個種子的結果
- `<名稱>_summary.csv`：各種子的平均、最小與最大值

| 名稱 | 內容 |
| :--- | :--- |
| `benchmark_results` | 2 萬至 10 萬筆；直接執行 `benchmark` 會覆寫 |
| `growth` | 100 萬至 400 萬筆 |
| `large` | 500 萬筆，第一次量測 |
| `large_rerun` | 500 萬筆，重測隨機與近乎已排序資料 |
| `large_merged` | 500 萬筆的合併結果，**報告採用此份**；只有 `_summary` 檔 |
| `growth_full` | 2 萬至 500 萬筆，用於 3D 圖與網頁 |
| `growth_full_rerun3m` | 300 萬筆的重測，只供比對，未併入 `growth_full` |
| `energy` | 100 萬筆的能量，第一次量測 |
| `energy_rerun` | 100 萬筆的能量，重測高重複資料 |
| `energy_merged` | 能量的合併結果，**報告採用此份**；只有 `_summary` 檔 |
| `pivot_first` | 快速排序退化實驗：以首元素為 pivot |
| `pivot_median3` | 快速排序退化實驗：以三數取中為 pivot |
| `scattered` | 節點散落於記憶體時的線性結構，100 萬筆 |
| `baseline` | 與標準函式庫比較，10 萬與 100 萬筆 |
| `search_variants` | 二分搜尋、兩種改良版與標準函式庫，2 萬至 500 萬筆 |

合併結果以重測數據取代第一次的對應部分，其餘沿用第一次的數據。

### 自動選擇與動態工作負載

| 檔案 | 內容 |
| :--- | :--- |
| `selector_calibration.csv` | 自動選擇的校準數據（時間與功率），換電腦須重新產生 |
| `selector_evaluation.csv` | 時間的驗證結果，480 個工作 |
| `selector_evaluation_energy.csv` | 能量的驗證結果，60 個工作 |
| `dynamic_workload.csv` | 三種操作比例下各結構的平均操作時間 |
| `dynamic_calibration.csv` | 動態工作負載的校準數據 |
| `dynamic_evaluation.csv` | 動態工作負載的驗證結果，72 個工作 |

### P-Core 與 E-Core 的比較

每個種子一列，100 萬筆，含時間與能量。

| 檔案 | 內容 |
| :--- | :--- |
| `core_performance.csv`、`core_efficiency.csv` | 兩種核心的結果，種子 777 與 2026 為重測，**報告採用此份** |
| `archive/core_*_first_run.csv` | 第一次量測，種子 777 與 2026 受到干擾 |
| `archive/core_*_rerun_777.csv` | 種子 777 的第一次重測，仍受干擾而捨棄 |

### VTune 分析（`results/vtune/`）

檔名中的數字為資料量（筆）。

| 檔案 | 內容 |
| :--- | :--- |
| `cache_<演算法>_<資料量>.tsv` | 陣列、二分搜尋與紅黑樹在 10 萬至 500 萬筆的記憶體停頓，共 12 個 |
| `uarch_<演算法>_<資料量>.tsv` | 二分搜尋與兩種改良版在 10 萬至 500 萬筆的 CPU 管線損失，共 9 個 |
| `RedBlackTree_1000000_random.tsv` | 紅黑樹處理 100 萬筆隨機資料的記憶體停頓 |
| `RedBlackTree_1000000_nearly_sorted.tsv` | 同上，改用近乎已排序資料 |

### 圖表

| 位置 | 數據來源 |
| :--- | :--- |
| `results/` 下的 `time_*.png`、`memory.png` | `benchmark_results_summary.csv` |
| `growth_charts_rerun/` | `growth` 與 `large_merged`，**報告採用此份** |
| `growth_full_charts/` | `growth_full_summary.csv` |
| `energy_charts/` | `energy_merged_summary.csv` |
| `selector_evaluation.png` | `selector_evaluation.csv` |
| `core_comparison.png` | `core_performance.csv` 與 `core_efficiency.csv` |
| `search_variants.png` | `search_variants_summary.csv` |
| `dynamic_workload.png` | `dynamic_workload.csv` |
| `en/` | 報告所用圖表的英文版，檔名與數據來源相同 |
| `archive/growth_charts/` | `growth` 與 `large`（500 萬筆為第一次量測），**舊圖，報告未採用** |
| `archive/large_charts/` | `large_summary.csv`，**舊圖，報告未採用** |

各資料夾中的圖檔名稱意義相同：

| 圖檔 | 內容 |
| :--- | :--- |
| `time_linear.png` | 線性結構的執行時間 |
| `time_search.png` | 搜尋結構的執行時間 |
| `time_sort.png` | 排序的執行時間 |
| `memory.png` | 記憶體用量 |
| `energy.png`、`energy_3d.png` | CPU 能量的平面圖與立體圖，只在 `energy_charts/` |
| `growth_3d_<分布>.png` | 三種資料分布的 3D 成長曲線，只在 `growth_full_charts/` |

## VS Code 設定（`.vscode/`）

| 檔案 | 功能 |
| :--- | :--- |
| `tasks.json` | 「執行工作」的項目：建置、單元測試、執行評測與繪圖 |
| `c_cpp_properties.json` | 編輯器的標頭檔路徑與編譯器設定 |
