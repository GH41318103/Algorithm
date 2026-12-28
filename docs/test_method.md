<div align="right">

**中文** | [English](test_method.en.md)

</div>

# 8種資料結構與演算法大容量基準測試 (Benchmark) 實作指南

> 文件導覽：[README（首頁）](../README.md) · [評測報告](../report.md) · [專題規格](specification.md) · **測試方法** · [亂數產生](random_numbers.md) · [檔案說明](../FILES.md)

本專案以資料結構與演算法的執行時間及空間使用為評測重點。Intel® VTune™ Profiler 可用於補充分析 CPU 熱點、記憶體存取與微架構瓶頸；可觀察的事件取決於處理器、VTune 分析類型及系統支援。CPU 能耗為選用項目，以 `--energy` 啟用，讀取 Windows Energy Meter 的 RAPL Package 能量，不需要 VTune；不量測 DRAM 能耗。

---

##  核心測試設計原則

為了確保硬體評測的精準度，本架構揚棄了傳統「讀寫硬碟檔案（File I/O）」的做法，全面採用 **記憶體中動態生成（In-Memory Dynamic Generation）**。

### 1. 固定隨機種子（Deterministic Reproducibility）
* **控制變因**：固定種子（[Random Seed](random_numbers.md#三-真隨機的真相stdrandom_device-的硬體地雷)，如 `42`）能確保演算法是在「完全相同的數據戰場」上對決，消除因數據運氣好壞造成的效能誤差。
* **重複性**：固定種子可讓不同演算法在相同輸入條件下比較；可使用多個種子觀察輸入差異對執行時間的影響。

### 2. 硬體層級的干擾阻斷
* **記憶體池（Memory Pool）**：在測試鏈結串列（Linked List）與紅黑樹（Red-Black Tree）等動態節點結構時，嚴禁使用作業系統的原生動態分配。本專案預先配置連續記憶體池，確保觀測到的是「結構本身的指標跳躍」，而非作業系統記憶體配置器的效能。節點連續與散落的差異見報告的[節點在記憶體中的位置](../report.md#42-節點在記憶體中的位置)。
* **預熱與重複（Warm-up & Iteration）**：依 benchmark 的實際設定進行預熱與重複計時，使用中位數降低偶發系統干擾。VTune profiling 建議另行執行，避免將 profiler 的額外負擔混入一般計時結果。

---

##  三大實驗資料變因生成方案

測試資料一律使用高效能偽隨機數產生器（如 64 位元[梅森旋轉演算法](random_numbers.md#二-庫內三大主流引擎家族)）動態生成，具體策略如下：

1. **隨機分佈資料 (Random Data)**
   * **生成邏輯**：使用均勻分佈（Uniform Distribution）填滿整個 64 位元整數範圍。
   * **評測重點**：檢驗各資料結構在一般狀況（Average Case）下的硬體綜合表現與空間/時間複雜度。

2. **近乎已排序資料 (Nearly Sorted Data)**
   * **生成邏輯**：先生成一個完全升序（Sorted）的數組，接著根據設定的微小擾動比例（如 1%），隨機挑選位置的元素進行兩兩交換（Swap）。
   * **評測重點**：直擊 **快速排序（Quick Sort）** 的 Pivot 選擇盲點，測試其是否退化至 $O(N^2)$ 的最差時間複雜度。結果見報告的[快速排序何時退化](../report.md#41-快速排序何時退化)。

3. **高密度重複資料 (Highly Duplicate Data)**
   * **生成邏輯**：將隨機數的數值範圍限制在極小的區間內（如 0 到 100 之間），或利用 Zipf 分佈模擬真實世界的熱點數據。
   * **評測重點**：觀察高密度重複輸入對雜湊表查找/插入時間及紅黑樹重複元素處理時間的影響；不以執行時間推論能耗或硬體事件，兩者須分別以 `--energy` 與 VTune 量測。

---

##  8 種演算法的硬體評測焦點對應表

各演算法的理論複雜度見 [specification.md](specification.md#核心評測矩陣與理論複雜度-benchmarking-matrix--complexity)，實作檔案見 [FILES.md](../FILES.md#演算法)。

| 測試對象 | 分析焦點 | 可比較的結果 |
| :--- | :--- | :--- |
| **1. 陣列 (Array / Vector)** | 連續記憶體存取 | 比較不同分布下的執行時間；VTune 可視支援情形檢視記憶體存取特徵。 |
| **2. 鏈結串列 (Linked List)** | 指標追蹤 | 比較指標式存取的執行時間與可用的快取/記憶體事件。 |
| **3. 分塊鏈結串列 (Unrolled List)** | 區塊化存取 | 比較區塊化結構的執行時間與空間使用。 |
| **4. 雜湊表 (Hash Table)** | 碰撞與擴容 | 比較不同輸入分布下查找/插入時間；VTune 可用於定位 CPU 熱點。 |
| **5. 紅黑樹 (Red-Black Tree)** | 指標與平衡操作 | 比較不同輸入順序下的執行時間，並以 Hotspots 檢視程式碼熱點。 |
| **6. 陣列二分搜尋 (Binary Search)** | 分支與隨機存取 | 比較搜尋時間；可用 Microarchitecture Exploration 檢視支援的分支/CPU 事件。 |
| **7. 快速排序 (Quick Sort)** | 輸入分布與分支行為 | 比較不同輸入分布下的執行時間，並用 Hotspots 定位耗時程式碼。 |
| **8. 合併排序 (Merge Sort)** | 資料搬移與輔助空間 | 比較執行時間及空間使用；可用 Memory Access / Memory Consumption 分析記憶體行為。 |

每個演算法區段都會以 Intel ITT API 標記類別、演算法名稱、資料分布、資料量及 seed。VTune 的 Hotspots、Memory Access、Microarchitecture Exploration 與 Memory Consumption 需分別執行；標記用來協助辨認分析區段，不會自動產生硬體事件或能耗數值；能耗由 `--energy` 另行量測。

---

##  評測執行工作流 (Workflow)

執行指令見 [README.md](../README.md#快速開始)，量測細節見 [README.md 的量測內容](../README.md#量測內容)。

```

[ 開始測試 ]
    │
    ├──> 迴圈：依序更換 5 組固定種子 (e.g., 42, 100, 777, 2026, 99999)測試                   
    │ │
    │ ├──> 步驟 A: 在記憶體中動態生成指定的變因資料 (隨機 / 近似排序 / 高重複)
    │ ├──> （選用 --energy）: 量測閒置功率
    │ ├──> 步驟 B: 執行小規模暖機 (Warm-up Loop)
    │ ├──> 步驟 C: 重複執行 10 次演算法測試
    │ ├──> 排除極端值，計算該種子的【中位數執行時間】
    │ └──> 步驟 D（選用 --energy）: 重複執行數秒，計算單次操作的 CPU 能量
    │
    ├──> 彙整：將 5 組種子的中位數數據進行二次平均 (Grand Average)
    │
[ 輸出 benchmark CSV 與執行時間圖表（使用 --energy 時另有能量圖） ]

VTune profiling 另行執行並產生獨立分析結果；可用分析項目及硬體事件依系統支援而異。

```