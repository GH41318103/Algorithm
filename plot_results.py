import csv
from pathlib import Path

try:
    import matplotlib.pyplot as plt
except ImportError:
    raise SystemExit("Install matplotlib with: python -m pip install matplotlib")

report = Path("report")
csv_path = report / "benchmark.csv"
if not csv_path.exists():
    raise SystemExit("Missing report/benchmark.csv. Run the C++ benchmark first.")

rows = list(csv.DictReader(csv_path.open(encoding="utf-8")))
grouped = {}
for row in rows:
    key = (row["category"], row["data_distribution"], row["structure"])
    grouped.setdefault(key, {}).setdefault(int(row["size"]), []).append(float(row["median_ms"]))

report.mkdir(parents=True, exist_ok=True)
categories = ("linear", "search", "sorting")
distributions = ("random", "nearly_sorted", "highly_duplicate")
fig, axes = plt.subplots(
    len(categories),
    len(distributions),
    figsize=(15, 11),
    sharex=True,
    squeeze=False,
)

for row_index, category in enumerate(categories):
    for column_index, distribution in enumerate(distributions):
        ax = axes[row_index][column_index]
        for (row_category, row_distribution, structure), size_values in grouped.items():
            if row_category != category or row_distribution != distribution:
                continue
            sizes = sorted(size_values)
            averages = [sum(size_values[size]) / len(size_values[size]) for size in sizes]
            ax.plot(sizes, averages, marker="o", label=structure.replace("_", " "))

        if row_index == 0:
            ax.set_title(distribution.replace("_", " ").title())
        if column_index == 0:
            ax.set_ylabel(f"{category.title()}\nExecution time (ms)")
        if row_index == len(categories) - 1:
            ax.set_xlabel("Data size")
        ax.grid(True, alpha=0.3)
        if ax.lines:
            ax.legend(fontsize=8)

fig.suptitle("Benchmark by algorithm category and data distribution")
fig.tight_layout()
output = report / "benchmark.png"
fig.savefig(output, dpi=180)
print(f"Chart written to {output}")
