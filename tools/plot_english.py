"""繪製英文版報告（report.en.md）使用的圖表。

用法：python tools/plot_english.py
沿用其他繪圖腳本，只在文字寫入圖表時換成英文，輸出到 results/en/。
有未翻譯的文字時會中止；修改圖表文字後，請在 TEXT 補上對應的英文。
"""
# 運作原理：
#   不另外維護一套英文的繪圖程式，而是攔截 matplotlib 設定文字的函式，
#   在文字寫入圖表的那一刻換成英文。圖表的內容與排版因此與中文版完全相同。
import csv
import re
import sys
from pathlib import Path

import matplotlib.text

import plot_cores
import plot_improvements
import plot_results
import plot_selection

DATA = Path("results")
OUTPUT = DATA / "en"

TEXT = {
    # 資料結構與演算法
    "分塊鏈結串列": "unrolled linked list", "鏈結串列": "linked list", "陣列二分搜尋": "binary search",
    "排序陣列": "sorted array", "陣列": "array", "雜湊表": "hash table", "紅黑樹": "red-black tree",
    "快速排序": "quicksort", "合併排序": "merge sort", "原版": "original", "無分支": "branchless",
    # 類別、分布與操作
    "線性資料結構": "linear structures", "搜尋資料結構": "search structures", "排序演算法": "sorting algorithms",
    "隨機分佈": "random", "近乎已排序": "nearly sorted", "高密度重複": "highly duplicate",
    "建立索引並查詢": "build an index and query it", "線性搜尋": "linear search", "索引查詢": "index lookup",
    "建立": "build", "走訪": "traverse", "搜尋": "search", "排序": "sort",
    # 標題、座標軸與說明
    "：執行時間": ": execution time", "時間（ms，對數）": " time (ms, log)", "能量（mJ，對數）": "energy (mJ, log)",
    "資料量": "data size", "（對數）": " (log)", "成長曲線": "growth curves", " 至 ": " to ",
    "單次操作的 CPU 封裝能量，未扣除閒置功耗": "CPU package energy per operation, idle power not subtracted",
    "圓點為各種子的平均。": "Dots are means over the seeds. ",
    "白點為實測平均值，之間為線性內插。": "White dots are measured means, with linear interpolation between them. ",
    "線性搜尋與索引查詢的查詢次數不同，兩者不可直接比較":
        "Linear search and index lookup use different query counts and are not directly comparable",
    "查詢 10 萬次（ms）": "100,000 queries (ms)", "平均每次操作": "mean time per operation",
    "查詢為主\n90% 查詢、10% 更新": "Mostly lookups\n90% lookup, 10% update",
    "頻繁更新\n50% 查詢、50% 更新": "Frequent updates\n50% lookup, 50% update",
    "更新加範圍查詢\n50% 查詢、40% 更新、10% 範圍": "Updates and range queries\n50% lookup, 40% update, 10% range",
    "自動選擇": "automatic selection", "固定": "always ", "平均": "mean", "最差": "worst", " 個工作": " tasks",
    "相對最佳解的成本倍率（對數，1 為最佳）": "cost relative to the best choice (log, 1 is best)",
    "E-Core 相對 P-Core 的倍率（對數）": "E-core cost relative to P-core (log)", "時間": "time", "能量": "energy",
    # 標點
    "（": " (", "）": ")", "：": ": ", "，": ", ", "。": ".",
}
# 較長的詞排在前面，才會先比對到「分塊鏈結串列」，而不是其中的「鏈結串列」。
PATTERN = re.compile("|".join(map(re.escape, sorted(TEXT, key=len, reverse=True))))


# 翻譯一段文字；換完後若還有中文，代表 TEXT 有遺漏，立即停止。
def translate(text):
    result = PATTERN.sub(lambda match: TEXT[match[0]], text)
    if re.search("[\u3000-\u9fff\uff00-\uffef]", result):
        raise ValueError(f"缺少英文翻譯：{text!r}")
    if result == text:
        return text
    result = result.strip()
    return result[0].upper() + result[1:]


# 以自訂函式取代 Text.set_text，之後所有圖表文字都會先經過 translate()。
def use_english():
    original = matplotlib.text.Text.set_text
    matplotlib.text.Text.set_text = lambda self, text: original(
        self, translate(text) if isinstance(text, str) else text)


# 讀取並合併多個 CSV。
def rows(*names):
    result = []
    for name in names:
        with (DATA / name).open(encoding="utf-8", newline="") as file:
            result += csv.DictReader(file)
    return result


# 取得輸出目錄，不存在時建立。
def folder(name="."):
    path = OUTPUT / name
    path.mkdir(parents=True, exist_ok=True)
    return path


def plot_times(data, output):
    for category in plot_results.CATEGORIES:
        plot_results.plot_time(category, [r for r in data if r["category"] == category], output)


# 依序呼叫其他繪圖腳本，只改變輸出位置。
def main():
    use_english()
    plot_times(rows("benchmark_results_summary.csv"), folder())
    plot_times(rows("growth_summary.csv", "large_merged_summary.csv"), folder("growth_charts_rerun"))
    plot_results.plot_growth_curves_3d(rows("growth_full_summary.csv"), folder("growth_full_charts"))
    energy = rows("energy_merged_summary.csv")
    plot_results.plot_energy(energy, folder("energy_charts"))
    plot_results.plot_energy_surface(energy, folder("energy_charts"))

    # 這兩支腳本的輸出位置寫死在程式中，因此分別以替換函式與命令列參數改變。
    plot_improvements.save = lambda figure, name: plot_results.save(figure, OUTPUT / name)
    plot_improvements.plot_searches()
    plot_improvements.plot_dynamic()

    sys.argv = ["plot_selection.py", "--output", str(OUTPUT / "selector_evaluation.png")]
    plot_selection.main()
    sys.argv = ["plot_cores.py", "--output", str(OUTPUT / "core_comparison.png")]
    plot_cores.main()


if __name__ == "__main__":
    main()
