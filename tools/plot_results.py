"""將 benchmark 的 *_summary.csv 繪製成圖表。

用法：python tools/plot_results.py [summary.csv ...] [--output-dir 目錄]
給定多個 CSV 時會合併繪製，例如將不同資料量的結果接成一條曲線。
"""
import argparse
import csv
from collections import defaultdict
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
from matplotlib.ticker import FuncFormatter, LogLocator, NullLocator

plt.rcParams["font.sans-serif"] = ["Microsoft JhengHei", "Noto Sans CJK TC", "DejaVu Sans"]
plt.rcParams["axes.unicode_minus"] = False

SURFACE, INK, MUTED, GRID = "#ffffff", "#191919", "#666666", "#e4e4e4"
PALETTE = ["#257de0", "#f47230", "#00b894"]
MARKERS = ["o", "s", "^"]

DISTRIBUTIONS = {
    "random": "隨機分佈",
    "nearly_sorted": "近乎已排序",
    "highly_duplicate": "高密度重複",
}
CATEGORIES = {
    "Linear": ("線性資料結構", ["Array", "LinkedList", "UnrolledLinkedList"]),
    "Search": ("搜尋資料結構", ["HashTable", "RedBlackTree", "BinarySearch"]),
    "Sort": ("排序演算法", ["QuickSort", "MergeSort"]),
}
NAMES = {
    "Array": "陣列",
    "LinkedList": "鏈結串列",
    "UnrolledLinkedList": "分塊鏈結串列",
    "HashTable": "雜湊表",
    "RedBlackTree": "紅黑樹",
    "BinarySearch": "陣列二分搜尋",
    "QuickSort": "快速排序",
    "MergeSort": "合併排序",
}
OPERATIONS = {"build": "建立", "traverse": "走訪", "search": "搜尋", "sort": "排序"}


def compact(value, _=None):
    if value >= 1_000_000:
        return f"{value / 1_000_000:g}M"
    return f"{value / 1000:g}K" if value >= 1000 else f"{value:g}"


def style(axis):
    axis.set_facecolor(SURFACE)
    axis.spines[["top", "right"]].set_visible(False)
    axis.spines[["left", "bottom"]].set_color(GRID)
    axis.tick_params(colors=MUTED, labelsize=9, length=0)
    axis.set_axisbelow(True)


def plot_time(category, rows, output_dir):
    title, order = CATEGORIES[category]
    series = defaultdict(list)
    variants = {}
    for row in rows:
        key = (row["operation"], row["distribution"], row["structure"])
        series[key].append((int(row["size"]), float(row["grand_average_ms"])))
        variants[row["structure"]] = row["variant"]
    operations = [o for o in OPERATIONS if any(k[0] == o for k in series)]
    distributions = [d for d in DISTRIBUTIONS if any(k[1] == d for k in series)]

    figure, axes = plt.subplots(
        len(operations), len(distributions), squeeze=False, sharex=True, sharey="row",
        figsize=(4 * len(distributions) + 0.6, 2.7 * len(operations) + 1.3),
        facecolor=SURFACE, layout="constrained")
    handles = {}
    for r, operation in enumerate(operations):
        for c, distribution in enumerate(distributions):
            axis = axes[r][c]
            style(axis)
            axis.grid(axis="y", color=GRID, linewidth=0.8)
            for slot, structure in enumerate(order):  # 顏色固定跟著演算法，不隨篩選改變
                points = sorted(series.get((operation, distribution, structure), []))
                if not points:
                    continue
                label = NAMES[structure]
                if variants[structure]:
                    label += f"（{variants[structure]}）"
                handles[label], = axis.plot(
                    *zip(*points), color=PALETTE[slot], marker=MARKERS[slot], label=label,
                    linewidth=2, markersize=7, markeredgecolor=SURFACE, markeredgewidth=1)
            axis.set_yscale("log")
            axis.yaxis.set_major_locator(LogLocator(subs=(1, 2, 5)))
            axis.yaxis.set_major_formatter(FuncFormatter(lambda v, _: f"{v:g}"))
            axis.yaxis.set_minor_locator(NullLocator())
            axis.xaxis.set_major_formatter(FuncFormatter(compact))
            if r == 0:
                axis.set_title(DISTRIBUTIONS[distribution], fontsize=11, color=INK)
            if c == 0:
                axis.set_ylabel(f"{OPERATIONS[operation]}時間（ms，對數）", color=MUTED)
            if r == len(operations) - 1:
                axis.set_xlabel("資料量 N", color=MUTED)
    figure.suptitle(f"{title}：執行時間", fontsize=14, color=INK)
    figure.legend(handles.values(), handles.keys(), loc="outside lower center",
                  ncols=len(handles), frameon=False, labelcolor=INK)
    save(figure, output_dir / f"time_{category.lower()}.png")


def plot_memory(rows, output_dir):
    largest = max(int(row["size"]) for row in rows)
    values = {(row["distribution"], row["structure"]):
              float(row["average_memory_bytes"]) / largest
              for row in rows if int(row["size"]) == largest}
    structures = [s for s in NAMES if any(k[1] == s for k in values)]
    distributions = [d for d in DISTRIBUTIONS if any(k[0] == d for k in values)]
    figure, axes = plt.subplots(
        1, len(distributions), squeeze=False, sharex=True, sharey=True,
        figsize=(4 * len(distributions) + 0.6, 0.42 * len(structures) + 1.6),
        facecolor=SURFACE, layout="constrained")
    for axis, distribution in zip(axes[0], distributions):
        style(axis)
        axis.grid(axis="x", color=GRID, linewidth=0.8)
        amounts = [values.get((distribution, s), 0) for s in structures]
        bars = axis.barh([NAMES[s] for s in structures], amounts, height=0.55, color=PALETTE[0])
        axis.bar_label(bars, labels=[f"{a:.2f}" if a < 1 else f"{a:.1f}" for a in amounts],
                       padding=4, color=INK, fontsize=9)
        axis.margins(x=0.15)
        axis.set_title(DISTRIBUTIONS[distribution], fontsize=11, color=INK)
        axis.set_xlabel("位元組 / 輸入元素", color=MUTED)
    axes[0][0].invert_yaxis()
    figure.suptitle(f"每個輸入元素佔用的記憶體（N = {largest:,}）", fontsize=14, color=INK)
    save(figure, output_dir / "memory.png")


def energy_label(operation, structure):
    if operation != "search":
        return OPERATIONS[operation]
    return "線性搜尋" if structure in CATEGORIES["Linear"][1] else "索引查詢"


def plot_energy(rows, output_dir):
    """最大資料量下，單次操作的 CPU 能量：點為平均，橫線為種子間的最小到最大值。

    使用未扣除閒置功耗的數值，因為淨能量受閒置功率估計影響，重現性較差。
    """
    measured = [row for row in rows if row.get("average_cpu_package_energy_j") not in (None, "", "N/A")]
    if not measured:
        return
    largest = max(int(row["size"]) for row in measured)
    values = {}
    for row in measured:
        if int(row["size"]) != largest:
            continue
        average, low, high = (float(row[f"{name}_cpu_package_energy_j"]) * 1000
                              for name in ("average", "min", "max"))
        values[row["distribution"], row["operation"], row["structure"]] = (average, low, high)

    items = [(o, s) for o in OPERATIONS for s in NAMES if any(k[1:] == (o, s) for k in values)]
    distributions = [d for d in DISTRIBUTIONS if any(k[0] == d for k in values)]
    figure, axes = plt.subplots(
        1, len(distributions), squeeze=False, sharex=True, sharey=True,
        figsize=(4 * len(distributions) + 1.6, 0.34 * len(items) + 1.6),
        facecolor=SURFACE, layout="constrained")
    for axis, distribution in zip(axes[0], distributions):
        style(axis)
        axis.set_xscale("log")
        axis.xaxis.set_major_formatter(FuncFormatter(lambda v, _: f"{v:,g}"))
        axis.xaxis.set_minor_locator(NullLocator())
        axis.grid(axis="x", color=GRID, linewidth=0.8)
        for position, (operation, structure) in enumerate(items):
            value = values.get((distribution, operation, structure))
            if value is None:
                continue
            average, low, high = value
            axis.plot([low, high], [position] * 2, color=PALETTE[0], linewidth=2)
            axis.plot(average, position, marker="o", markersize=8, color=PALETTE[0],
                      markeredgecolor=SURFACE, markeredgewidth=1)
            axis.annotate(f"{average:,.3g}" if average < 1000 else f"{average:,.0f}",
                          (high, position), xytext=(8, 0),
                          textcoords="offset points", va="center", fontsize=8, color=INK)
        axis.margins(x=0.18)
        axis.set_title(DISTRIBUTIONS[distribution], fontsize=11, color=INK)
        axis.set_xlabel("能量（mJ，對數）", color=MUTED)
    axes[0][0].set_yticks(range(len(items)),
                          [f"{energy_label(o, s)}：{NAMES[s]}" for o, s in items])
    axes[0][0].invert_yaxis()
    figure.suptitle(f"單次操作的 CPU 封裝能量，未扣除閒置功耗（N = {largest:,}）", fontsize=14, color=INK)
    if any(o == "search" for o, _ in items):
        figure.supxlabel("線性搜尋與索引查詢的查詢次數不同，兩者不可直接比較", fontsize=9, color=MUTED)
    save(figure, output_dir / "energy.png")


def plot_energy_surface(rows, output_dir):
    """3D 曲面：操作 x 資料分布 x 能量（對數）。

    兩個水平軸都是類別，只有白點是實測值；白點之間以線性內插連接，僅供呈現高低起伏。
    精確數值請看 energy.png。
    """
    measured = [row for row in rows
                if row.get("average_cpu_package_energy_j") not in (None, "", "N/A")]
    if not measured:
        return
    largest = max(int(row["size"]) for row in measured)
    values = {(row["distribution"], row["operation"], row["structure"]):
              float(row["average_cpu_package_energy_j"]) * 1000
              for row in measured if int(row["size"]) == largest}
    items = [(o, s) for o in OPERATIONS for s in NAMES if any(k[1:] == (o, s) for k in values)]
    distributions = [d for d in DISTRIBUTIONS if any(k[0] == d for k in values)]
    distributions.reverse()  # 能量最高的隨機資料放在後方，減少遮擋
    if len(items) < 2 or len(distributions) < 2 or len(values) != len(items) * len(distributions):
        print("略過 energy_3d.png：需要至少 2 種操作與 2 種分布，且每個組合都有能量資料")
        return

    heights = np.log10([[values[d, o, s] for o, s in items] for d in distributions])
    fine_x = np.linspace(0, len(items) - 1, (len(items) - 1) * 4 + 1)
    fine_y = np.linspace(0, len(distributions) - 1, (len(distributions) - 1) * 10 + 1)
    along_x = np.array([np.interp(fine_x, range(len(items)), row) for row in heights])
    surface = np.array([np.interp(fine_y, range(len(distributions)), column)
                        for column in along_x.T]).T

    background, ink = "#000000", "#ffffff"
    figure = plt.figure(figsize=(14, 9), facecolor=background)
    axis = figure.add_axes((0.0, 0.08, 0.92, 0.92), projection="3d", computed_zorder=False)
    axis.set_facecolor(background)
    grid_x, grid_y = np.meshgrid(fine_x, fine_y)
    drawn = axis.plot_surface(grid_x, grid_y, surface, cmap="turbo", rstride=1, cstride=1,
                              edgecolor="black", linewidth=0.5, shade=False, zorder=1,
                              clip_on=False)
    point_x, point_y = np.meshgrid(range(len(items)), range(len(distributions)))
    axis.scatter(point_x, point_y, heights + 0.03, color=ink, edgecolor="black", s=26,
                 depthshade=False, zorder=2, clip_on=False)

    for pane in (axis.xaxis, axis.yaxis, axis.zaxis):
        pane.set_pane_color((0, 0, 0, 0))
        pane.line.set_color(ink)
    axis.grid(False)
    axis.tick_params(colors=ink, labelsize=9)
    axis.set_xticks(range(len(items)), [f"{energy_label(o, s)}：{NAMES[s]}" for o, s in items],
                    rotation=45, ha="right", rotation_mode="anchor")
    axis.set_yticks(range(len(distributions)), [DISTRIBUTIONS[d] for d in distributions],
                    ha="left")
    ticks = range(int(np.floor(heights.min())), int(np.ceil(heights.max())) + 1)
    axis.set_zticks(list(ticks), [f"{10.0 ** t:,g}" for t in ticks])
    axis.set_box_aspect((2.3, 1.3, 0.95), zoom=1.12)
    axis.view_init(elev=38, azim=-62)

    bar = figure.colorbar(drawn, cax=figure.add_axes((0.92, 0.25, 0.014, 0.5)),
                          ticks=[t for t in ticks if heights.min() <= t <= heights.max()],
                          format=FuncFormatter(lambda v, _: f"{10.0 ** v:,g}"))
    bar.ax.tick_params(colors=ink)
    bar.set_label("能量（mJ，對數）", color=ink)
    figure.suptitle(f"單次操作的 CPU 封裝能量，未扣除閒置功耗（N = {largest:,}）", fontsize=15,
                    color=ink)
    figure.text(0.5, 0.92, "白點為實測平均值，之間為線性內插。"
                "線性搜尋與索引查詢的查詢次數不同，兩者不可直接比較。", ha="center", fontsize=10,
                color="#bbbbbb")
    figure.savefig(output_dir / "energy_3d.png", dpi=150, facecolor=background)
    plt.close(figure)
    print(f"已輸出 {output_dir / 'energy_3d.png'}")


def save(figure, path):
    figure.savefig(path, dpi=150, facecolor=SURFACE)
    plt.close(figure)
    print(f"已輸出 {path}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("summary", nargs="*", type=Path,
                        default=[Path("dowlond/benchmark_results_summary.csv")])
    parser.add_argument("--output-dir", type=Path, help="預設與第一個 CSV 同目錄")
    args = parser.parse_args()

    rows = []
    seen = set()
    for path in args.summary:
        with path.open(encoding="utf-8", newline="") as file:
            for row in csv.DictReader(file):
                key = tuple(row[k] for k in ("structure", "operation", "distribution", "size"))
                if key in seen:
                    parser.error(f"{path} 與前面的資料重複：{'/'.join(key)}")
                seen.add(key)
                rows.append(row)
    if not rows:
        parser.error("CSV 沒有資料")
    output_dir = args.output_dir or args.summary[0].parent
    output_dir.mkdir(parents=True, exist_ok=True)

    for category in CATEGORIES:
        selected = [row for row in rows if row["category"] == category]
        if selected:
            plot_time(category, selected, output_dir)
    plot_memory(rows, output_dir)
    plot_energy(rows, output_dir)
    plot_energy_surface(rows, output_dir)


if __name__ == "__main__":
    main()
