"""將 benchmark 的 *_summary.csv 繪製成圖表。

用法：python tools/plot_results.py [summary.csv ...] [--output-dir 目錄]
給定多個 CSV 時會合併繪製，例如將不同資料量的結果接成一條曲線。
"""
# 運作原理：
#   1. main() 讀取一個或多個 CSV，每列是一種「演算法 x 操作 x 分布 x 資料量」的平均結果。
#   2. 各 plot_ 函式依分布與操作分組，挑出所需的欄位畫成圖表。
#   3. 時間的差距可達數百倍，因此縱軸採用對數，快與慢的曲線才能同時看清楚。
import argparse
import csv
from collections import defaultdict
from pathlib import Path

import matplotlib

# 只輸出圖檔，不開啟視窗。
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
from matplotlib.lines import Line2D
from matplotlib.ticker import FuncFormatter, LogLocator, NullLocator
from mpl_toolkits.mplot3d.art3d import Poly3DCollection

# 依序嘗試可顯示中文的字型；並以一般減號取代字型中可能缺少的特殊負號。
plt.rcParams["font.sans-serif"] = ["Microsoft JhengHei", "Noto Sans CJK TC", "DejaVu Sans"]
plt.rcParams["axes.unicode_minus"] = False

# 所有圖表共用的顏色：背景、文字、次要文字、格線。
SURFACE, INK, MUTED, GRID = "#ffffff", "#191919", "#666666", "#e4e4e4"
PALETTE = ["#257de0", "#f47230", "#00b894"]
MARKERS = ["o", "s", "^"]

# CSV 中的英文名稱對應到圖表上的中文，字典的順序就是繪製的順序。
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


# 座標軸刻度的簡寫，例如 20000 -> 20K、5000000 -> 5M。
def compact(value, _=None):
    if value >= 1_000_000:
        return f"{value / 1_000_000:g}M"
    return f"{value / 1000:g}K" if value >= 1000 else f"{value:g}"


# 統一座標軸的外觀，只保留左側與下方的框線。
def style(axis):
    axis.set_facecolor(SURFACE)
    axis.spines[["top", "right"]].set_visible(False)
    axis.spines[["left", "bottom"]].set_color(GRID)
    axis.tick_params(colors=MUTED, labelsize=9, length=0)
    axis.set_axisbelow(True)


# 執行時間折線圖：每列為一種操作，每欄為一種資料分布，每條線為一種演算法。
def plot_time(category, rows, output_dir):
    # 將資料整理成「(操作, 分布, 演算法) -> [(資料量, 時間), ...]」。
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


# 記憶體橫條圖：取最大的資料量，以總量除以元素數，得到每個元素佔用的位元組。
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


# 線性搜尋與索引查詢的次數不同，因此以不同名稱標示，避免誤以為可以比較。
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

    # 曲面以對數高度繪製；先沿操作、再沿分布做線性內插，讓表面較為平滑。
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


def plot_growth_curves_3d(rows, output_dir):
    """3D 成長曲線：資料量（對數）x 演算法 x 時間（對數），每種資料分布一張圖。

    曲線依第一種分布在最大資料量的時間排序，慢的放在後方以減少遮擋；各圖順序與 Z 軸相同。
    """
    values = defaultdict(dict)
    for row in rows:
        key = (row["distribution"], row["operation"], row["structure"])
        values[key][int(row["size"])] = float(row["grand_average_ms"])
    sizes = sorted({size for points in values.values() for size in points})
    distributions = [d for d in DISTRIBUTIONS if any(k[0] == d for k in values)]
    items = {k[1:] for k in values}
    if len(sizes) < 3 or any(len(values.get((d, *item), {})) != len(sizes)
                             for d in distributions for item in items):
        print("略過 growth_3d_*.png：需要至少 3 種資料量，且每個組合都有資料")
        return

    items = sorted(items, key=lambda item: values[(distributions[0], *item)][sizes[-1]])
    colors = {s: ("#3ea2ff", "#ff8a4c", "#2fe0b0")[i]
              for i, (_, order) in enumerate(CATEGORIES.values()) for s in order}
    x = np.log10(sizes)
    all_heights = np.log10([v for points in values.values() for v in points.values()])
    bottom, top = np.floor(all_heights.min()), np.ceil(all_heights.max())
    background, ink = "#000000", "#ffffff"

    for distribution in distributions:
        figure = plt.figure(figsize=(10.5, 10.5), facecolor=background)
        axis = figure.add_axes((-0.065, 0.025, 1.03, 0.95), projection="3d", computed_zorder=False)
        axis.set_facecolor(background)
        # 每條曲線由半透明的面積與折線組成。遠的先畫，近的後畫，遮擋關係才正確。
        for position, item in reversed(list(enumerate(items))):  # 由後往前畫
            points = values[(distribution, *item)]
            heights = np.log10([points[size] for size in sizes])
            color = colors[item[1]]
            order = 3 * (len(items) - position)
            outline = [(a, position, b) for a, b in zip(x, heights)]
            axis.add_collection3d(Poly3DCollection(
                [[(x[0], position, bottom), *outline, (x[-1], position, bottom)]],
                facecolor=color, alpha=0.16, zorder=order))
            axis.plot(x, [position] * len(x), heights, color=color, linewidth=2.2,
                      marker="o", markersize=5, markeredgecolor=background,
                      markeredgewidth=0.6, zorder=order + 1)

        for pane in (axis.xaxis, axis.yaxis, axis.zaxis):
            pane.set_pane_color((0, 0, 0, 0))
            pane.line.set_color(ink)
            pane._axinfo["grid"].update(color="#3a3a3a", linewidth=0.6)
        axis.tick_params(colors=ink, labelsize=12)
        axis.set_xlim(x[0], x[-1])
        axis.set_ylim(-0.5, len(items) - 0.5)
        axis.set_zlim(bottom, top)
        shown = []  # 對數軸右端較密，略過會互相重疊的刻度
        for size in reversed(sizes):
            if not shown or np.log10(shown[-1] / size) > 0.28:
                shown.append(size)
        axis.set_xticks(np.log10(shown), [compact(size) for size in shown])
        axis.set_yticks(range(len(items)),
                        [f"{energy_label(o, s)}：{NAMES[s]}" for o, s in items],
                        ha="left", va="center")
        ticks = np.arange(bottom, top + 1)
        axis.set_zticks(ticks, [f"{10.0 ** t:,g}" for t in ticks])
        axis.set_xlabel("資料量 N（對數）", color=ink, labelpad=12, fontsize=13)
        axis.set_zlabel("時間（ms，對數）", color=ink, labelpad=14, fontsize=13)
        axis.set_box_aspect((1.8, 2.5, 1.4), zoom=1.02)
        axis.view_init(elev=27, azim=-75)  # X 軸接近水平，上升的曲線才不會看似下降

        handles = [Line2D([], [], color=colors[order[0]], linewidth=3, label=title)
                   for title, order in CATEGORIES.values() if any(s in order for _, s in items)]
        figure.legend(handles=handles, loc="lower center", ncols=3, frameon=False,
                      labelcolor=ink, fontsize=13)
        figure.suptitle(f"成長曲線：{DISTRIBUTIONS[distribution]}（N = {compact(sizes[0])} 至 "
                        f"{compact(sizes[-1])}）", fontsize=19, color=ink, y=0.975)
        figure.text(0.5, 0.92, "圓點為各種子的平均。"
                    "線性搜尋與索引查詢的查詢次數不同，兩者不可直接比較。",
                    ha="center", fontsize=13, color="#bbbbbb")
        path = output_dir / f"growth_3d_{distribution}.png"
        figure.savefig(path, dpi=150, facecolor=background)
        plt.close(figure)
        print(f"已輸出 {path}")


# 儲存並關閉圖表；不關閉的話，圖表會一直留在記憶體中。
def save(figure, path):
    figure.savefig(path, dpi=150, facecolor=SURFACE)
    plt.close(figure)
    print(f"已輸出 {path}")


# 解析參數、合併 CSV、依序繪製所有圖表。缺少能量等資料時，對應的圖會自動略過。
def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("summary", nargs="*", type=Path,
                        default=[Path("dowlond/benchmark_results_summary.csv")])
    parser.add_argument("--output-dir", type=Path, help="預設與第一個 CSV 同目錄")
    args = parser.parse_args()

    rows = []
    seen = set()
    # 同一種組合只能出現一次，否則同一個資料量會有兩個點。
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
    plot_growth_curves_3d(rows, output_dir)


if __name__ == "__main__":
    main()
