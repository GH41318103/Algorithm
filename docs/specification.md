<div align="right">

**中文** | [English](specification.en.md)

</div>

# Data Structures & Algorithms Benchmarking System
### 經典資料結構與演算法的效能與空間利用率評測系統

> 文件導覽：[README（首頁）](../README.md) · [評測報告](../report.md) · **專題規格** · [測試方法](test_method.md) · [亂數產生](random_numbers.md) · [檔案說明](../FILES.md)

本專案以資料結構與演算法的執行時間、記憶體使用及硬體效能特徵為評測重點。除了時間複雜度（Big O），也使用 Intel® VTune™ Profiler 分析 CPU 熱點、記憶體存取與微架構瓶頸。VTune 分析結果另行保存。CPU 能耗為選用項目，以 `--energy` 啟用，透過 Windows Energy Meter 讀取 RAPL Package 能量；不量測 DRAM 能耗。

## 系統架構設計 (Single-Language Architecture)

專案採用單一語言操作性（Full-Stack Monolingual）架構，利用 C++ 的底層控制力，結合 C++ 的物件導向特性建立自動化框架：

*   **C++ 評測核心 **
    *   負責高效率、純粹的經典資料結構與演算法底層實作，消除高階物件的隱性開銷。
*   **C++ 自動化測試框架 **
    *   利用 [`<random>`](random_numbers.md) 實作具備統計學隨機特性的多樣化資料生成器。
    *   設計[測試執行器（Test Runner）](test_method.md#評測執行工作流-workflow)，統計演算法執行時間並將測試資料與結果匯出為標準 `CSV` 檔案。
    *   VTune 的效能分析報告與 benchmark CSV 分開產生，不會自動合併；CSV 的 CPU 能耗欄位只有在使用 `--energy` 時才有數值，否則為 `N/A`。



##  核心評測矩陣 (Benchmarking Matrix)

評測系統將大數據量（以 `SIZE = 5,000,000` 為基準）輸入至以下三大類別、共 8 種演算法結構中進行兩兩對決：    
#
### 第一類：線性資料結構（共 3 種）—— 測試快取區域性與記憶體存取行為。

1. 陣列（Array / std::vector）硬體行為：
    在記憶體中是一整塊連續空間，適合觀察連續存取、快取預取與執行時間表現。

2. 鏈結串列（Linked List）硬體行為：
    節點透過指標（Pointer）相連。指標追蹤可能降低記憶體區域性，適合使用 VTune 檢視快取與記憶體存取行為。

3. 分塊鏈結串列（Unrolled Linked List）硬體行為：
    折衷方案。每個鏈結節點內部儲存一個「小型陣列」，可用來比較區塊化對記憶體區域性、存取延遲與空間使用的影響。
#

### 第二類：搜尋資料結構（共 3 種）—— 測試指標追蹤、資料存取與平衡維護開銷。

4. 雜湊表（Hash Table / std::unordered_map）硬體行為：
    透過雜湊函數（Hash Function）計算索引。評測可觀察查找時間、記憶體存取，以及擴容（Rehashing）對執行時間和配置的影響。

5. 紅黑樹（Red-Black Tree / std::map）硬體行為：
    一種自平衡的二元搜尋樹。搜尋時會沿節點指標移動；插入時的旋轉（Rotation）與變色可作為分析分支行為及執行時間的觀察點。

6. 已排序陣列二分搜尋（Binary Search on Sorted Array）硬體行為：
    對已排序的連續陣列進行切半搜尋，可作為搜尋時間與記憶體存取行為的比較基準。
#

### 第三類：排序演算法（共 2 種）—— 測試運算複雜度、分支行為與記憶體搬移。

7. 快速排序（Quick Sort）硬體行為：
    採用原地排序（In-place），直接在原陣列交換元素。可使用 Hotspots 與 Microarchitecture Exploration 分析執行時間及分支等瓶頸。

8. 合併排序（Merge Sort）硬體行為：
    採用非原地排序（Out-of-place），使用暫存空間並搬移資料，可使用 Memory Access 與 Memory Consumption 分析記憶體行為及使用量。
#

##  核心評測矩陣與理論複雜度 (Benchmarking Matrix & Complexity)

評測系統將大數據量（以 `SIZE = 5,000,000` 為基準）輸入至以下三大類別、共 8 種演算法結構中，打破「Big O 相同，硬體效能就相同」的傳統迷思：

### 1. 線性資料結構類（評測核心：快取友善度與記憶體連續性）
主要比較連續與指標式存取的執行時間及記憶體行為；快取相關結果以 VTune 實際可用事件為準。評測結果見報告的[線性結構](../report.md#21-線性結構)。

| 資料結構 | 最佳時間 | 平均時間 | 最差時間 | 空間複雜度 | 記憶體額外開銷 (Space Overhead) / 硬體評測亮點 |
| :--- | :---: | :---: | :---: | :---: | :--- |
| **1. 陣列 (Array / Vector)** | O(1) | O(N) | O(N) | O(N) | 記憶體連續，可比較順序存取的執行時間與快取區域性。 |
| **2. 鏈結串列 (Linked List)** | O(1) | O(N) | O(N) | O(N) | 節點需額外儲存指標；可比較指標追蹤的時間與記憶體存取行為。 |
| **3. 分塊鏈結串列 (Unrolled List)**| O(1) | O(N) | O(N) | O(N) | 以區塊內陣列減少指標開銷，可比較記憶體區域性與空間使用。 |

### 2. 搜尋資料結構類（評測核心：指標跳躍與平衡開銷）
主要比較大量資料查找的執行時間、記憶體存取及結構維護開銷。評測結果見報告的[搜尋結構](../report.md#22-搜尋結構)。

| 資料結構 / 演算法 | 最佳時間 | 平均時間 | 最差時間 | 空間複雜度 | 記憶體額外開銷 (Space Overhead) / 硬體評測亮點 |
| :--- | :---: | :---: | :---: | :---: | :--- |
| **4. 雜湊表 (Hash Table)** | O(1) | O(1) | O(N) | O(N) | 需要桶空間；可觀察擴容（Rehashing）對執行時間及記憶體配置的影響。 |
| **5. 紅黑樹 (Red-Black Tree)** | O(1) | O(log N) | O(log N) | O(N) | 節點儲存多個指標與顏色標記；可分析指標存取、分支及平衡操作的時間。 |
| **6. 陣列二分搜尋 (Binary Search)**| O(1) | O(log N) | O(log N) | O(N) | 在已排序的連續陣列搜尋，可作為搜尋時間與記憶體行為的比較基準。 |

### 3. 排序演算法類（評測核心：運算複雜度與記憶體搬移頻率）
排序工作可比較執行時間、分支行為及記憶體搬移特徵。評測結果見報告的[排序](../report.md#23-排序)。

| 排序演算法 | 最佳時間 | 平均時間 | 最差時間 | 輔助空間複雜度 | 記憶體搬移與分配特徵 / 硬體評測亮點 |
| :--- | :---: | :---: | :---: | :---: | :--- |
| **7. 快速排序 (Quick Sort)** | O(N log N) | O(N log N) | O(N²) | O(log N) | 原地排序（In-place），可用 Hotspots 與 Microarchitecture Exploration 分析執行時間及分支瓶頸。 |
| **8. 合併排序 (Merge Sort)** | O(N log N) | O(N log N) | O(N log N) | O(N) | 使用暫存空間並搬移資料，可用 Memory Access 與 Memory Consumption 分析記憶體行為及使用量。 |

###  實驗資料變因
所有測試項目均會在以下三種資料特徵下進行交叉比對（產生方式見 [test_method.md](test_method.md#三大實驗資料變因生成方案)）：
1. **隨機分佈資料 (Random Data)**
2. **近乎已排序資料 (Nearly Sorted Data)**
3. **高密度重複資料 (Highly Duplicate Data)**

---

## Windows (Intel CPU) 開發與效能分析工具鏈

本專案以 **Windows 11 + Intel CPU** 為開發環境。Benchmark 與 VTune 分別產生結果，VTune 不會直接填入 benchmark CSV。操作指令見 [README.md](../README.md#vtune)，分析結果見[報告第 5 節](../report.md#5-以-vtune-分析記憶體的影響)。

1. **Hotspots**：分析函式與程式碼熱點、執行時間、CPU 使用率及呼叫堆疊。
2. **Memory Access 與 Microarchitecture Exploration**：依處理器與可用硬體事件分析記憶體存取、快取相關行為及 CPU 微架構瓶頸。
3. **Memory Consumption**：分析記憶體使用與配置；結果與 benchmark 計時 CSV 分開。
4. **ITT 區段標記**：每次演算法測試會以 `類別/演算法 [分布, size, seed]` 命名，方便在 VTune 中辨認演算法與輸入條件。標記不會自行啟動收集；Memory Consumption 需另外選擇該分析類型。
    *   VS Code 建置工作使用 `VTUNE_PROFILER_2026_DIR` 指向的 ITT SDK；CMake 可用 `-DBENCHMARK_WITH_VTUNE_ITT=ON` 啟用。
5. **系統輸出與視覺化**
    *   上層透過 Windows API `SetConsoleOutputCP(65001)` 解決命令列 UTF-8 中文亂碼。
    *   Benchmark 預設測試資料量為 20,000 至 100,000，每 10,000 筆一級（可用 `--sizes` 自訂），產生多個繪圖資料點。CSV 記錄測試類別、結構、分布、資料量、種子及中位數執行時間；使用 `--energy` 時，`cpu_energy_j` 為扣除閒置功耗後的單次操作能量，`cpu_package_energy_j` 為未扣除的能量；`dram_energy_j` 固定為 `N/A`。Python (Matplotlib) 腳本繪製資料量與執行時間圖，有能量資料時另外繪製能量圖。
6. **CPU 能耗量測（選用）**：指令見 [README.md](../README.md#cpu-能量)，結果見[報告第 7 節](../report.md#7-cpu-能量100-萬筆)。
    *   `--energy` 在計時完成後，將每個操作重複執行數秒，讀取 `RAPL_Package0_PKG` 的能量差，再換算為單次操作的焦耳數，因此不影響計時結果。
    *   讀數涵蓋整顆 CPU，包含背景程式與內顯。每組資料測試前會先量測閒置功率，用來估算淨能量；淨能量易受背景負載影響，比較演算法時以未扣除的 `cpu_package_energy_j` 為主。
    *   DRAM 能耗不量測：開發用的 i7-12700H 筆電上，DRAM 計數器讀數一直為 0。

```mermaid
graph TD
    %% 樣式定義
    classDef cppStyle fill:#1f4e79,stroke:#002060,stroke-width:2px,color:#fff;
    %% 節點架構
    subgraph C++_Framework ["C++ 自動化測試框架"]
        A["1. 隨機 / 特殊資料生成器 (random)"]
        B["2. 測試執行器 (Test Runner 類別)"]
        C["3. 數據統計與 CSV 檔案導出 (ofstream)"]
        M["4. 選用：CPU 能耗量測 (--energy)"]
    end
    
    subgraph Profiler ["Intel VTune Profiler（獨立分析）"]
        D["1. Hotspots：執行時間與 CPU 熱點"]
        E["2. Memory Access / Microarchitecture：記憶體與 CPU 瓶頸"]
    end

    %% VTune 對 benchmark 執行進行獨立分析
    C++_Framework -->|執行時進行 profiling| Profiler

    class A,B,C,M cppStyle;
    class D,E cppStyle;
```
## 流程圖

```mermaid
graph TD
    %% 高對比度樣式定義（強制使用黑字 #000000 以確保深淺主題皆清晰）
    classDef top fill:#4fc3f7,stroke:#0288d1,stroke-width:2px,color:#000000;
    classDef mid fill:#d7ccc8,stroke:#5d4037,stroke-width:2px,color:#000000;
    classDef btm fill:#ff8a65,stroke:#d84315,stroke-width:2px,color:#000000;
    classDef out fill:#81c784,stroke:#2e7d32,stroke-width:2px,color:#000000;
    
    %% 大框框深色高對比樣式
    style TopLevel fill:#1e1e1e,stroke:#4fc3f7,stroke-width:1px,color:#ffffff
    style MidLevel fill:#1e1e1e,stroke:#d7ccc8,stroke-width:1px,color:#ffffff
    style BtmLevel fill:#1e1e1e,stroke:#ff8a65,stroke-width:1px,color:#ffffff
    style OutLevel fill:#1e1e1e,stroke:#81c784,stroke-width:1px,color:#ffffff

    %% 1. 頂層輸入與控制
    subgraph TopLevel [1. 測試控制與環境優化 - 頂層]
        A[多樣化數據生成<br/>Random / Nearly Sorted]:::top
        B[測試生命週期控制<br/>Warm-up / Executing]:::top
        H[環境噪音隔離控制<br/>P-Core 親和性 / 提高優先權]:::top
    end

    %% 2. C++ benchmark 執行核心
    subgraph MidLevel [2. C++ 演算法評測核心 - 中層]
        D[八種評測方案矩陣<br/>線性結構 / 搜尋 / 排序]:::mid
        E[記憶體優化控管<br/>手動記憶體對齊 Alignment]:::mid
    end

    %% 3. VTune profiling
    subgraph BtmLevel [3. VTune 效能分析]
        F[Intel® VTune™ Hotspots<br/>執行時間 / CPU 使用率]:::btm
        G[Intel® VTune™ Memory Access / Microarchitecture<br/>記憶體與 CPU 瓶頸]:::btm
    end

    %% 4. Benchmark 結果輸出
    subgraph OutLevel [4. Benchmark 結果輸出]
        C[Benchmark CSV / 執行時間圖表 / 選用能量圖]:::out
    end

    %% VTune 結果獨立保存，不併入 benchmark CSV
    subgraph VtuneOut [5. VTune 獨立分析結果]
        J[VTune profiling 報告]:::out
    end

    %% 單向連線關係
    A --> D
    B --> D
    H --> D
    
    D --> E
    
    E --> F
    E --> G
    
    F --> J
    G --> J
```



