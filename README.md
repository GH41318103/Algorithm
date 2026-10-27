# Data Structures & Algorithms Benchmarking System
### 經典資料結構與演算法的能耗表現與空間利用率評測系統

本專案是一個結合 **C/C++ 混合語言開發** 與 **計算機組織結構（Computer Architecture）** 的高效能評測系統。旨在不單純依賴傳統的時間複雜度（Big O），而是深入探討當資料在記憶體與 CPU 之間流動時，硬體究竟消耗了多少**真實能耗（微焦耳 µJ）**，以及**快取失效（Cache Miss）**、**記憶體開銷（Overhead）** 對系統整體效能與綠色計算（Green Computing）的實質影響。

##  系統架構設計 (Mixed-Language Architecture)

專案採用單一語言操作性（Full-Stack Monolingual）架構，利用 C++ 的底層控制力，結合 C++ 的物件導向特性建立自動化框架：

*   **C++ 硬體評測核心 **
    *   負責高效率、純粹的經典資料結構與演算法底層實作，消除高階物件的隱性開銷。
    *   負責封裝 Intel® 專屬 API 與硬體計數器，在演算法執行的前後進行精準數據打點。
*   **C Language 自動化測試框架 **
    *   利用 `<random>` 實作具備統計學隨機特性的多樣化資料生成器。
    *   設計測試執行器（Test Runner），透過 `extern "C"` 安全跨語言呼叫 C 語言核心。
    *   利用 `<ofstream>` 將多維度評測數據（資料量、耗時、焦耳數、Cache Miss 率）自動統整並導出為標準 `CSV` 檔案。



##  核心評測矩陣 (Benchmarking Matrix)

評測系統將大數據量（以 `SIZE = 5,000,000` 為基準）輸入至以下三大類別、共 8 種演算法結構中進行兩兩對決：    
#
### 第一類：線性資料結構（共 3 種）—— 測試「快取友善度」這組主要用來觀測 CPU 內建的 快取預取（Cache Prefetching）機制 如何直接轉化為省電表現。

1. 陣列（Array / std::vector）硬體行為：
    在記憶體中是一整塊完全連續的空間。能耗特徵：CPU 讀取第一個元素時，會順便把後面的資料一起送進 L1/L2 快取。快取命中率（Cache Hit）最高，運算速度極快且最省電。

2. 鏈結串列（Linked List）硬體行為：
    節點分散在記憶體（Heap）的各個角落，彼此靠指標（Pointer）相連。能耗特徵：CPU 每次追蹤下一個節點都要重新向外部的 DRAM 索取資料。會造成嚴重的 Cache Miss（快取失效），被迫使 CPU 頻繁等待並持續耗電，能耗極高。

3. 分塊鏈結串列（Unrolled Linked List）硬體行為：
    折衷方案。每個鏈結節點內部不只存一個資料，而是儲存一個「小型陣列」。能耗特徵：兼具兩者的優缺點，用來測試在硬體受限的環境下，如何透過改良結構平衡空間與能耗。 第二類：搜尋資料結構（共 3 種）—— 測試「指標與平衡開銷」這組主要測試大數據下，複雜的資料流轉和結構變動，對硬體電量造成的瞬間突波。
#

### 第二類：搜尋資料結構（共 3 種）—— 測試「指標與平衡開銷」這組主要測試大數據下，複雜的資料流轉和結構變動，對硬體電量造成的瞬間突波。

4. 雜湊表（Hash Table / std::unordered_map）硬體行為：
    透過雜湊函數（Hash Function）計算出陣列索引，直接精準定址。能耗特徵：雖然搜尋只要 \(O(1)\)，但當資料量過大觸發自適應擴容（Rehashing）時，硬體需要重新配置極大空間並重新計算所有雜湊值，會產生短暫且劇烈的能耗突波（Energy Spike）。

5. 紅黑樹（Red-Black Tree / std::map）硬體行為：
    一種自平衡的二元搜尋樹，資料插入時會頻繁調整結構。能耗特徵：搜尋時在樹狀節點間瘋狂進行指標跳躍；且插入資料時，為了維持平衡所作的 「旋轉（Rotation）」與「變色」 動作會消耗大量的 CPU 純算力電能。

6. 已排序陣列二分搜尋（Binary Search on Sorted Array）硬體行為：
    對已經排好序的連續陣列進行切半搜尋。能耗特徵：空間開銷為 0，且完全沒有複雜結構重組。拿來當作上面兩者的能耗「基準線（Baseline）」。 
#

### 第三類：排序演算法（共 2 種）—— 測試「運算複雜度與記憶體搬移」排序需要長時間瘋狂壓榨 CPU 與記憶體，是觀察演算法本質如何直接轉化為發熱與耗電的頂級舞台。

7. 快速排序（Quick Sort）硬體行為：
    採用原地排序（In-place），不需要開闢新空間，直接在原陣列交換元素。能耗特徵：資料交換都在快取能容納的範圍內完成，DRAM 記憶體控制器的通訊耗電極低，是高效能排序的省電代表。

8. 合併排序（Merge Sort）硬體行為：
    採用非原地排序（Out-of-place），每次拆解與合併都要在 Heap 區開闢一塊暫存陣列。能耗特徵：在遞迴過程中，硬體會頻繁向作業系統申請記憶體（Allocation）、複製大量資料、再釋放記憶體。你會觀測到非常龐大的 DRAM 動態功耗（DRAM Power Consumption）。
#

##  核心評測矩陣與理論複雜度 (Benchmarking Matrix & Complexity)

評測系統將大數據量（以 `SIZE = 5,000,000` 為基準）輸入至以下三大類別、共 8 種演算法結構中，打破「Big O 相同，硬體效能就相同」的傳統迷思：

### 1. 線性資料結構類（評測核心：快取友善度與記憶體連續性）
主要觀測 CPU 內建的快取預取（Cache Prefetching）機制如何直接轉化為省電與時間表現。

| 資料結構 | 最佳時間 | 平均時間 | 最差時間 | 空間複雜度 | 記憶體額外開銷 (Space Overhead) / 硬體評測亮點 |
| :--- | :---: | :---: | :---: | :---: | :--- |
| **1. 陣列 (Array / Vector)** | O(1) | O(N) | O(N) | O(N) | **極低 (0%)**：100% 儲存有效資料。記憶體完全連續，快取命中率（Cache Hit）最高，最省電。 |
| **2. 鏈結串列 (Linked List)** | O(1) | O(N) | O(N) | O(N) | **極高 (+100%~200%)**：每個節點需額外存指標。記憶體極度分散，引發嚴重 **Cache Miss** 導致能耗飆升。 |
| **3. 分塊鏈結串列 (Unrolled List)**| O(1) | O(N) | O(N) | O(N) | **中等**：透過內部陣列分塊稀釋指標開銷。用以測試硬體受限環境下的結構改良折衷方案（Trade-off）。 |

### 2. 搜尋資料結構類（評測核心：指標跳躍與平衡開銷）
主要評測在大數據中尋找一筆資料時，複雜的資料流轉與結構維護對硬體電量造成的瞬間突波。

| 資料結構 / 演算法 | 最佳時間 | 平均時間 | 最差時間 | 空間複雜度 | 記憶體額外開銷 (Space Overhead) / 硬體評測亮點 |
| :--- | :---: | :---: | :---: | :---: | :--- |
| **4. 雜湊表 (Hash Table)** | O(1) | O(1) | O(N) | O(N) | **高**：需預留大量空白桶。特定狀況下觸發 **Rehashing（擴容）**時，會觀測到短暫且劇烈的**能耗突波（Energy Spike）**。 |
| **5. 紅黑樹 (Red-Black Tree)** | O(1) | O(log N) | O(log N) | O(N) | **高**：每個節點儲存多個指標與顏色標記。搜尋時指標頻繁跳躍，且**旋轉平衡（Rotation）**會消耗大量 CPU 純算力。 |
| **6. 陣列二分搜尋 (Binary Search)**| O(1) | O(log N) | O(log N) | O(N) | **極低 (0%)**：直接依附於已排序的連續陣列上，無額外結構開銷，作為本評測組的**能耗基準線（Baseline）**。 |

### 3. 排序演算法類（評測核心：運算複雜度與記憶體搬移頻率）
排序需要長時間壓榨 CPU 與記憶體，是觀察演算法本質如何直接轉化為發熱與耗電（CPU vs DRAM）的頂級舞台。

| 排序演算法 | 最佳時間 | 平均時間 | 最差時間 | 輔助空間複雜度 | 記憶體搬移與分配特徵 / 硬體評測亮點 |
| :--- | :---: | :---: | :---: | :---: | :--- |
| **7. 快速排序 (Quick Sort)** | O(N log N) | O(N log N) | O(N²) | O(log N) | **原地排序 (In-place)**：直接在原陣列交換元素，幾乎不向 OS 申請新記憶體，記憶體控制器通訊耗電極低。 |
| **8. 合併排序 (Merge Sort)** | O(N log N) | O(N log N) | O(N log N) | O(N) | **非原地排序 (Out-of-place)**：合併時在 Heap 區**頻繁配置與釋放暫存陣列**，會引發龐大的 **DRAM 動態功耗**。 |

###  實驗資料變因
所有測試項目均會在以下三種資料特徵下進行交叉比對：
1. **隨機分佈資料 (Random Data)**
2. **近乎已排序資料 (Nearly Sorted Data)**
3. **高密度重複資料 (Highly Duplicate Data)**

---

##  Windows (Intel CPU) 開發與量測工具鏈

本系統針對 **Windows 11 + Intel CPU** 環境進行優化與實作：

1.  **真實能耗量測 (Energy)**
    *   整合 **Intel® VTune™ Profiler (`IntelPowerGadgetLib.h`)**，透過呼叫 `GetCumulativeEnergy` 直接讀取處理器內部的 MSR (Model Specific Registers) 暫存器，獲取核心（Core）與記憶體控制器（DRAM）最真實的焦耳數消耗（Joules）。
2.  **記憶體與硬體快取分析 (Cache & Heap)**
    *   使用 **Intel® VTune™ Profiler (Memory Access Analysis)** 進行底層熱點追蹤，視覺化呈現每一行代碼引發的 L1/L2/L3 Cache Miss Rate。
    *   使用 **Visual Studio Performance Profiler** 錄製動態記憶體（Heap）的最高峰值（Peak Memory Allocation）。
3.  **系統輸出與視覺化**
    *   上層透過 Windows API `SetConsoleOutputCP(65001)` 解決命令列 UTF-8 中文亂碼。
    *   產出的 `CSV` 報告將透過 Python (Matplotlib) 腳本自動繪製成科學圖表（例如：*資料量 vs 能耗*、*Cache Miss Rate vs 能耗*）。

```mermaid
graph TD
    %% 樣式定義
    classDef cppStyle fill:#1f4e79,stroke:#002060,stroke-width:2px,color:#fff;
    classDef cStyle fill:#2f5597,stroke:#203764,stroke-width:2px,color:#fff;

    %% 節點架構
    subgraph C++_Framework ["C++ 自動化測試框架"]
        A["1. 隨機 / 特殊資料生成器 (random)"]
        B["2. 測試執行器 (Test Runner 類別)"]
        C["3. 數據統計與 CSV 檔案導出 (ofstream)"]
    end
    
    subgraph C_Core ["C 語言硬體評測核心"]
        D["1. 封裝 Windows Intel Power Gadget API"]
        E["2. 透過 Intel VTune / VS Profiler 統計 Cache Miss"]
        F["3. 各種資料結構與演算法的底層實作"]
    end

    %% 連線關係
    C++_Framework -->|透過 extern 'C' 呼叫| C_Core

    %% 套用樣式
    class A,B,C cppStyle;
    class D,E,F cStyle;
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
        H[環境噪音隔離控制<br/>P-Core 親和性 / 固定頻率]:::top
    end

    %% 2. 中層執行核心
    subgraph MidLevel [2. C99 純粹演算法評測核心 - 中層]
        D[八種評測方案矩陣<br/>線性結構 / 搜尋 / 排序]:::mid
        E[記憶體優化控管<br/>手動記憶體對齊 Alignment]:::mid
    end

    %% 3. 底層數據遙測
    subgraph BtmLevel [3. 底層硬體遙測 - 底層]
        F[Intel® VTune™ 介面<br/>CPU / DRAM 物理能耗]:::btm
        G[Intel® VTune™ 遙測<br/>CPI / Cache Miss 追蹤]:::btm
    end

    %% 4. 輸出層
    subgraph OutLevel [4. 評測成果輸出]
        C[多維度分析報告生成模組<br/>自動匯出 CSV / Markdown 報告]:::out
    end

    %% 單向連線關係
    A --> D
    B --> D
    H --> D
    
    D --> E
    
    E --> F
    E --> G
    
    F --> C
    G --> C
```



