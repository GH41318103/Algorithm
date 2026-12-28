"""繪製二分搜尋改良版與動態工作負載的結果。

用法：python tools/plot_improvements.py
讀取 dowlond/search_variants_summary.csv 與 dowlond/dynamic_workload.csv，輸出同名的 .png。
"""
# 運作原理：一張圖比較三種二分搜尋的查詢時間，另一張比較三種結構在不同操作比例下的平均時間。
# 兩張圖共用 draw()，因此線條與座標軸的樣式一致。
import csv
from collections import defaultdict
from pathlib import Path

from plot_results import (GRID, INK, MARKERS, MUTED, PALETTE, SURFACE, FuncFormatter, NullLocator,
                          compact, plt, style)

# 資料位置，以及 CSV 名稱對應到圖表上的文字。
FOLDER = Path("dowlond")
SEARCHES = {"BinarySearch": "原版", "BranchlessSearch": "無分支", "EytzingerSearch": "Eytzinger"}
STRUCTURES = {"HashTable": "雜湊表", "RedBlackTree": "紅黑樹", "SortedArray": "排序陣列"}
WORKLOADS = {"lookup_heavy": "查詢為主\n90% 查詢、10% 更新",
             "update_heavy": "頻繁更新\n50% 查詢、50% 更新",
             "update_range": "更新加範圍查詢\n50% 查詢、40% 更新、10% 範圍"}


# 逐列讀取 CSV；utf-8-sig 會自動略過檔案開頭可能存在的 BOM。
def rows(name):
    with (FOLDER / name).open(encoding="utf-8-sig", newline="") as file:
        yield from csv.DictReader(file)


# 將奈秒換成容易閱讀的單位。
def duration(ns, _=None):
    if ns >= 1e6:
        return f"{ns / 1e6:g} ms"
    return f"{ns / 1e3:g} µs" if ns >= 1e3 else f"{ns:g} ns"


# 在指定的座標軸上畫出每個系列，橫軸為對數。
def draw(axis, series, labels):
    for slot, (key, label) in enumerate(labels.items()):
        points = sorted(series[key])
        axis.plot(*zip(*points), color=PALETTE[slot], marker=MARKERS[slot], linewidth=2,
                  markersize=8, markeredgecolor=SURFACE, markeredgewidth=1, label=label)
    style(axis)
    axis.set_xscale("log")
    axis.grid(axis="y", color=GRID, linewidth=0.8)
    axis.xaxis.set_major_formatter(FuncFormatter(compact))
    axis.xaxis.set_minor_locator(NullLocator())
    axis.tick_params(labelsize=11)
    axis.set_xlabel("資料量（對數）", fontsize=12, color=MUTED)


# 二分搜尋改良版的折線圖。
def plot_searches():
    series = defaultdict(list)
    for row in rows("search_variants_summary.csv"):
        if row["operation"] == "search":
            series[row["structure"]].append((int(row["size"]), float(row["grand_average_ms"])))
    figure, axis = plt.subplots(figsize=(8, 4.4), facecolor=SURFACE, layout="constrained")
    draw(axis, series, SEARCHES)
    axis.set_xticks([20_000, 100_000, 500_000, 1_000_000, 5_000_000])
    axis.set_ylim(0)
    axis.set_ylabel("查詢 10 萬次（ms）", fontsize=12, color=MUTED)
    axis.legend(frameon=False, fontsize=12, labelcolor=INK, loc="upper left")
    save(figure, "search_variants.png")


# 動態工作負載的折線圖。CSV 每個種子一列，因此先依組合收集再取平均。
def plot_dynamic():
    samples = defaultdict(list)
    for row in rows("dynamic_workload.csv"):
        samples[row["workload"], row["structure"], int(row["size"])].append(
            float(row["ns_per_operation"]))
    # 三種操作比例並排，共用縱軸才能直接比較。
    figure, axes = plt.subplots(1, 3, figsize=(11, 4.6), sharey=True, facecolor=SURFACE,
                                layout="constrained")
    for axis, (workload, title) in zip(axes, WORKLOADS.items()):
        series = defaultdict(list)
        for (name, structure, size), values in samples.items():
            if name == workload:
                series[structure].append((size, sum(values) / len(values)))
        draw(axis, series, STRUCTURES)
        axis.set_yscale("log")
        axis.yaxis.set_major_formatter(FuncFormatter(duration))
        axis.yaxis.set_minor_locator(NullLocator())
        axis.set_xticks([1000, 10_000, 100_000, 1_000_000])
        axis.set_title(title, fontsize=13, color=INK, loc="left")
    axes[0].set_ylabel("平均每次操作（對數）", fontsize=12, color=MUTED)
    handles, labels = axes[0].get_legend_handles_labels()
    figure.legend(handles, labels, frameon=False, fontsize=12, labelcolor=INK, ncols=3,
                  loc="outside upper left")
    save(figure, "dynamic_workload.png")


def save(figure, name):
    figure.savefig(FOLDER / name, dpi=150, facecolor=SURFACE)
    print(f"已輸出 {FOLDER / name}")


if __name__ == "__main__":
    plot_searches()
    plot_dynamic()
