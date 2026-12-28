"""比較同一工作在 E-Core 與 P-Core 上的時間與能量。

用法：python tools/plot_cores.py [--folder results] [--output 圖檔]
讀取 tools/measure_cores.py 產生的 core_performance.csv 與 core_efficiency.csv，
印出對照表與最佳演算法是否改變，並繪製 core_comparison.png。
"""
# 運作原理：
#   同一個種子在兩種核心上使用完全相同的資料，因此先逐種子計算「E-Core / P-Core」的倍率，
#   再取幾何平均。這比先平均再相除更能抵銷各種子本身的差異。
#   倍率大於 1 代表 E-Core 較慢或較耗能，小於 1 則相反。
import argparse
import csv
import math
from collections import defaultdict
from pathlib import Path

from plot_results import (DISTRIBUTIONS, GRID, INK, MUTED, NAMES, OPERATIONS, PALETTE, SURFACE,
                          FuncFormatter, NullLocator, energy_label, plt, style)

LABELS = NAMES | {"BinarySearch": "排序陣列"}
METRICS = {"time": ("時間", "o"), "energy": ("能量", "s")}
TIE = {"time": 1.2, "energy": 1.3}  # 差距在此倍率以內不判定優劣，與報告相同


# 讀取一種核心的結果：(分布, 操作, 結構) -> {種子: {time: 毫秒, energy: 毫焦耳, net: 毫焦耳}}
def load(path):
    values = defaultdict(dict)
    with path.open(encoding="utf-8", newline="") as file:
        for row in csv.DictReader(file):
            values[row["distribution"], row["operation"], row["structure"]][row["seed"]] = {
                "time": float(row["median_time_ms"]),
                "energy": float(row["cpu_package_energy_j"]) * 1000,
                "net": float(row["cpu_energy_j"]) * 1000}
    return values


def mean(samples, metric):
    return sum(sample[metric] for sample in samples.values()) / len(samples)


# 逐種子的倍率：幾何平均、最小與最大值。
def ratio(performance, efficiency, metric):
    ratios = [efficiency[seed][metric] / performance[seed][metric] for seed in performance]
    return math.exp(sum(map(math.log, ratios)) / len(ratios)), min(ratios), max(ratios)


# 成本最低者；前兩名差距太小時一併列出。
def winners(values, distribution, operation, structures, metric):
    costs = {s: mean(values[distribution, operation, s], metric) for s in structures}
    best = min(costs.values())
    return {s for s, cost in costs.items() if cost < best * TIE[metric]}


def report(performance, efficiency):
    print("分布 操作 結構 | P 時間ms E 時間ms 倍率 [最小,最大] | P 能量mJ E 能量mJ 倍率 [最小,最大] "
          "| 平均功率 W P E | 淨能量 mJ P E")
    for key, samples in performance.items():
        other = efficiency[key]
        cells = [" ".join(key)]
        for metric in METRICS:
            middle, low, high = ratio(samples, other, metric)
            cells.append(f"{mean(samples, metric):.4g} {mean(other, metric):.4g} "
                         f"{middle:.2f} [{low:.2f},{high:.2f}]")
        cells.append(" ".join(f"{mean(v, 'energy') / mean(v, 'time'):.1f}"
                              for v in (samples, other)))
        cells.append(f"{mean(samples, 'net'):.4g} {mean(other, 'net'):.4g}")
        print(" | ".join(cells))

    groups = defaultdict(list)
    for distribution, operation, structure in performance:
        kind = energy_label(operation, structure)
        if operation == "build":
            linear = structure in ("Array", "LinkedList", "UnrolledLinkedList")
            kind = "建立線性結構" if linear else "建立索引"
        groups[distribution, operation, kind].append(structure)
    for metric, (title, _) in METRICS.items():
        print(f"\n{title}最佳者（P-Core -> E-Core）")
        for (distribution, operation, kind), structures in groups.items():
            before, after = (winners(v, distribution, operation, structures, metric)
                             for v in (performance, efficiency))
            mark = "相同" if before == after else "部分改變" if before & after else "改變"
            print(f"  {mark} {distribution} {kind}：{sorted(before)} -> {sorted(after)}")

    print("\n索引平衡點：雜湊表總能量開始低於排序陣列的查詢次數")
    for distribution in DISTRIBUTIONS:
        for name, values in (("P", performance), ("E", efficiency)):
            cost = {(o, s): mean(values[distribution, o, s], "energy")
                    for o in ("build", "search") for s in ("HashTable", "BinarySearch")}
            build = cost["build", "HashTable"] - cost["build", "BinarySearch"]
            search = (cost["search", "BinarySearch"] - cost["search", "HashTable"]) / 1e5
            print(f"  {distribution} {name}：{max(build / search, 0):,.0f}" if search > 0
                  else f"  {distribution} {name}：無")


def draw(performance, efficiency, output):
    items = [(o, s) for o in OPERATIONS for s in NAMES if ("random", o, s) in performance]
    figure, axes = plt.subplots(1, len(DISTRIBUTIONS), figsize=(13, 7.6), sharex=True, sharey=True,
                                facecolor=SURFACE, layout="constrained")
    for axis, (distribution, title) in zip(axes, DISTRIBUTIONS.items()):
        style(axis)
        axis.set_xscale("log")
        axis.grid(axis="x", color=GRID, linewidth=0.8)
        axis.axvline(1, color=MUTED, linewidth=1.2)
        for slot, (metric, (name, marker)) in enumerate(METRICS.items()):
            for position, item in enumerate(items):
                middle, low, high = ratio(performance[distribution, *item],
                                          efficiency[distribution, *item], metric)
                y = position + (slot - 0.5) * 0.36  # 兩項指標上下錯開，避免重疊
                axis.plot([low, high], [y, y], color=PALETTE[slot], linewidth=2)
                axis.plot(middle, y, marker=marker, markersize=8, color=PALETTE[slot],
                          markeredgecolor=SURFACE, markeredgewidth=1, linestyle="none",
                          label=name if position == 0 else None)
        axis.set_title(title, fontsize=12, color=INK)
        axis.set_xlabel("E-Core 相對 P-Core 的倍率（對數）", fontsize=11, color=MUTED)
        axis.set_xticks([0.4, 0.6, 1, 1.5, 2, 3])
        axis.xaxis.set_major_formatter(FuncFormatter(lambda v, _: f"{v:g}"))
        axis.xaxis.set_minor_locator(NullLocator())
    axes[0].set_yticks(range(len(items)),
                       [f"{energy_label(o, s)}：{LABELS[s]}" for o, s in items])
    axes[0].tick_params(axis="y", labelsize=11, labelcolor=INK)
    axes[0].set_ylim(len(items) - 0.4, -0.6)
    handles, labels = axes[0].get_legend_handles_labels()
    figure.legend(handles, labels, frameon=False, fontsize=12, labelcolor=INK, ncols=2,
                  loc="outside upper left")
    figure.savefig(output, dpi=150, facecolor=SURFACE)
    print(f"\n已輸出 {output}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--folder", type=Path, default=Path("results"))
    parser.add_argument("--output", type=Path, help="預設為同目錄的 core_comparison.png")
    args = parser.parse_args()
    performance, efficiency = (load(args.folder / f"core_{core}.csv")
                               for core in ("performance", "efficiency"))
    if {k: set(v) for k, v in performance.items()} != {k: set(v) for k, v in efficiency.items()}:
        raise SystemExit("兩種核心的測試項目或種子不一致")
    report(performance, efficiency)
    draw(performance, efficiency, args.output or args.folder / "core_comparison.png")


if __name__ == "__main__":
    main()
