"""繪製自動選擇演算法的驗證結果。

用法：python tools/plot_selection.py [驗證 CSV] [--output 圖檔]
圓點為相對最佳解的倍率（幾何平均），橫線延伸到最差的一次。
"""
# 運作原理：
#   驗證 CSV 的每列是一個工作，包含自動選擇的成本與每種演算法的實測成本。
#   以其中最低者為基準（1 倍），計算每種策略慢了幾倍，再統計平均與最差的情況。
#   平均採用幾何平均，因為比較的是倍率。
import argparse
import csv
import math
from pathlib import Path

from plot_results import GRID, INK, MUTED, NAMES, PALETTE, SURFACE, NullLocator, plt, style

# 在索引工作中，BinarySearch 代表「排序陣列加二分搜尋」這種結構。
LABELS = NAMES | {"BinarySearch": "排序陣列"}
TASKS = {
    "sort": ("排序", ["QuickSort", "MergeSort"]),
    "index": ("建立索引並查詢", ["HashTable", "RedBlackTree", "BinarySearch"]),
}


# 讀取指定類型的工作，回傳「策略 -> 相對最佳解的倍率」。
def load_ratios(path, task, structures):
    ratios = {"auto": []} | {s: [] for s in structures}
    with path.open(encoding="utf-8", newline="") as file:
        reader = csv.DictReader(file)
        # 由欄位名稱判斷這份檔案驗證的是時間（ms）還是能量（mj）。
        unit = "ms" if "auto_ms" in reader.fieldnames else "mj"
        for row in reader:
            if row["task"] != task:
                continue
            costs = {s: float(row[f"{s}_{unit}"]) for s in structures}
            best = min(costs.values())
            ratios["auto"].append(float(row[f"auto_{unit}"]) / best)
            for structure, cost in costs.items():
                ratios[structure].append(cost / best)
    return ratios


# 上方為排序，下方為索引，共用同一個橫軸。
def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("evaluation", nargs="?", type=Path,
                        default=Path("results/selector_evaluation.csv"))
    parser.add_argument("--output", type=Path, help="預設與 CSV 同名的 .png")
    args = parser.parse_args()
    output = args.output or args.evaluation.with_suffix(".png")

    figure, axes = plt.subplots(2, 1, figsize=(8, 5), sharex=True, facecolor=SURFACE,
                                layout="constrained", height_ratios=[3, 4])
    for axis, (task, (title, structures)) in zip(axes, TASKS.items()):
        ratios = load_ratios(args.evaluation, task, structures)
        style(axis)
        axis.set_xscale("log")
        axis.grid(axis="x", color=GRID, linewidth=0.8)
        for position, (name, values) in enumerate(ratios.items()):
            # 幾何平均：取對數後平均，再取指數還原。
            mean = math.exp(sum(map(math.log, values)) / len(values))
            worst = max(values)
            color = PALETTE[1] if name == "auto" else PALETTE[0]
            axis.plot([mean, worst], [position] * 2, color=color, linewidth=2)
            axis.plot(mean, position, marker="o", markersize=9, color=color,
                      markeredgecolor=SURFACE, markeredgewidth=1)
            axis.annotate(f"平均 {mean:.2f}，最差 {worst:,.3g}", (worst, position), xytext=(10, 0),
                          textcoords="offset points", va="center", fontsize=11, color=INK)
        axis.set_yticks(range(len(ratios)),
                        ["自動選擇" if n == "auto" else f"固定{LABELS[n]}" for n in ratios])
        axis.tick_params(axis="y", labelsize=12, labelcolor=INK)
        axis.tick_params(axis="x", labelsize=11)
        axis.set_ylim(len(ratios) - 0.5, -0.5)
        axis.set_title(f"{title}（{len(ratios['auto'])} 個工作）", fontsize=13, color=INK, loc="left")
    axes[-1].set_xlim(0.9, 6000)
    axes[-1].set_xticks([1, 10, 100, 1000], ["1", "10", "100", "1,000"])
    axes[-1].xaxis.set_minor_locator(NullLocator())
    axes[-1].set_xlabel("相對最佳解的成本倍率（對數，1 為最佳）", fontsize=12, color=MUTED)
    figure.savefig(output, dpi=150, facecolor=SURFACE)
    print(f"已輸出 {output}")


if __name__ == "__main__":
    main()
