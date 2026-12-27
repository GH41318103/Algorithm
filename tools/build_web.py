"""將 dowlond/ 的測試結果與 web/src/ 合併成單一檔案的互動展示網頁。

用法：python tools/build_web.py
輸出 web/index.html，可直接以瀏覽器開啟，不需要網路。
"""
import csv
import json
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DATA = ROOT / "dowlond"
SOURCE = ROOT / "web" / "src"


def rows(name, delimiter=","):
    with (DATA / name).open(encoding="utf-8-sig", newline="") as file:
        yield from csv.DictReader(file, delimiter=delimiter)


def rounded(value):
    return float(f"{float(value):.5g}")


def summary_point(row):
    return [int(row["size"])] + [
        rounded(row[k]) for k in ("grand_average_ms", "min_seed_ms", "max_seed_ms")]


def load_growth():
    growth = defaultdict(lambda: defaultdict(lambda: defaultdict(list)))
    for row in rows("growth_full_summary.csv"):
        key = f"{row['category']}/{row['operation']}"
        growth[key][row["distribution"]][row["structure"]].append(summary_point(row))
    return growth


def load_searches():
    searches = defaultdict(list)
    for row in rows("search_variants_summary.csv"):
        if row["operation"] == "search" and row["structure"] != "StdLowerBound":
            searches[row["structure"]].append(summary_point(row))
    return searches


def load_dynamic():
    samples = defaultdict(list)
    for row in rows("dynamic_workload.csv"):
        samples[row["workload"], row["structure"], int(row["size"])].append(
            float(row["ns_per_operation"]) / 1e6)
    dynamic = defaultdict(lambda: defaultdict(list))
    for (workload, structure, size), values in samples.items():
        mean = sum(values) / len(values)
        dynamic[workload][structure].append(
            [size, rounded(mean), rounded(min(values)), rounded(max(values))])
    return dynamic


def load_energy():
    """100 萬筆的單次操作能量（mJ，未扣除閒置功耗）：[平均, 最小, 最大]。"""
    energy = defaultdict(lambda: defaultdict(dict))
    for row in rows("energy_merged_summary.csv"):
        energy[f"{row['category']}/{row['operation']}"][row["distribution"]][row["structure"]] = [
            rounded(float(row[f"{name}_cpu_package_energy_j"]) * 1000) for name in ("average", "min", "max")]
    return energy


def load_memory():
    """500 萬筆時各結構的位元組數。排序陣列的列名為 BinarySearch。"""
    memory = defaultdict(dict)
    for row in rows("large_merged_summary.csv"):
        memory[row["distribution"]][row["structure"]] = round(float(row["average_memory_bytes"]))
    return memory


def load_largest():
    """500 萬筆的正式評測，與 report.md 第 2 節相同；結論的倍率由此計算。"""
    largest = defaultdict(lambda: defaultdict(dict))
    for row in rows("large_merged_summary.csv"):
        key = f"{row['category']}/{row['operation']}"
        largest[key][row["distribution"]][row["structure"]] = [summary_point(row)]
    return largest


def load_vtune():
    result = defaultdict(dict)
    prefix = "Performance-core (P-core):"
    for size in (100000, 1000000, 5000000):
        for structure in ("BinarySearch", "BranchlessSearch", "EytzingerSearch"):
            for row in rows(f"vtune/uarch_{structure}_{size}.tsv", "\t"):
                if row["Task Type"] == f"{structure}/search":
                    result[size][structure] = {
                        "mispredict": float(row[prefix + "Bad Speculation:Branch Mispredict(%)"]),
                        "memory": float(row[prefix + "Back-End Bound:Memory Bound(%)"]),
                    }
    return result


def load_evaluation():
    def count(name):
        items = [r["chosen"] == r["best"] for r in rows(name)]
        return {"total": len(items), "optimal": sum(items)}

    def count_costs(name, unit):
        total = optimal = 0
        for row in rows(name):
            costs = {k[:-len(unit) - 1]: float(v) for k, v in row.items()
                     if k.endswith(f"_{unit}") and v and not k.startswith(("auto_", "overhead"))}
            total += 1
            optimal += row["chosen"] == min(costs, key=costs.get)
        return {"total": total, "optimal": optimal}

    return {"time": count_costs("selector_evaluation.csv", "ms"),
            "energy": count_costs("selector_evaluation_energy.csv", "mj"),
            "dynamic": count("dynamic_evaluation.csv")}


def load_layout():
    """100 萬筆隨機資料的走訪時間：節點在記憶體中相鄰與散落。"""
    def traverse(name):
        return {row["structure"]: [summary_point(row)] for row in rows(name)
                if row["operation"] == "traverse" and row["distribution"] == "random"
                and row["size"] == "1000000"}

    return {"adjacent": traverse("growth_summary.csv"), "scattered": traverse("scattered_summary.csv")}


def load_sorting():
    """100 萬筆的自製排序與標準函式庫。"""
    sorting = defaultdict(dict)
    for row in rows("baseline_summary.csv"):
        if row["operation"] == "sort" and row["size"] == "1000000":
            sorting[row["distribution"]][row["structure"]] = [summary_point(row)]
    return sorting


def load_pivot():
    """完全升序的輸入。CSV 的分布欄為 nearly_sorted，但量測時的擾動比例為 0。"""
    return {key: [summary_point(row) for row in rows(f"pivot_{key}_summary.csv")]
            for key in ("first", "median3")}


def load_power():
    """能量評測中各項目平均功率（W）的最小與最大值。"""
    watts = [1000 * float(row["average_cpu_package_energy_j"]) / float(row["grand_average_ms"])
             for row in rows("energy_merged_summary.csv")]
    return [min(watts), max(watts)]


def load_hero():
    """節點散落時，鏈結串列走訪相對陣列的倍率。"""
    times = {row["structure"]: float(row["grand_average_ms"])
             for row in rows("scattered_summary.csv")
             if row["operation"] == "traverse" and row["distribution"] == "random"}
    return times["LinkedList"] / times["Array"]


def main():
    data = {
        "hero": load_hero(),
        "layout": load_layout(),
        "sorting": load_sorting(),
        "pivot": load_pivot(),
        "power": load_power(),
        "growth": load_growth(),
        "largest": load_largest(),
        "searches": load_searches(),
        "energy": load_energy(),
        "memory": load_memory(),
        "vtune": load_vtune(),
        "dynamic": load_dynamic(),
        "evaluation": load_evaluation(),
        # 校準值保留原始精度，讓估計結果與 C++ 一致
        "calibration": [
            {"s": r["structure"], "o": r["operation"], "f": r["few_distinct"] == "1",
             "d": float(r["disorder"]), "n": int(r["size"]), "ms": float(r["milliseconds"]),
             "w": float(r["watts"])} for r in rows("selector_calibration.csv")],
        "dynamicCalibration": [
            {"s": r["structure"], "o": r["operation"], "n": int(r["size"]),
             "ns": float(r["nanoseconds"])} for r in rows("dynamic_calibration.csv")],
    }
    page = (SOURCE / "page.html").read_text(encoding="utf-8")
    parts = {
        "/*{{STYLE}}*/": (SOURCE / "style.css").read_text(encoding="utf-8"),
        "/*{{DATA}}*/null": json.dumps(data, ensure_ascii=False, separators=(",", ":")),
        "/*{{SCRIPT}}*/": (SOURCE / "app.js").read_text(encoding="utf-8"),
    }
    for marker, content in parts.items():
        if page.count(marker) != 1:
            raise SystemExit(f"page.html 必須恰有一個 {marker}")
        page = page.replace(marker, content)
    output = ROOT / "web" / "index.html"
    output.write_text(page, encoding="utf-8", newline="\n")
    print(f"已輸出 {output}（{output.stat().st_size / 1024:.0f} KB）")
    print("驗證統計：", data["evaluation"], f"節點散落倍率 {data['hero']:.0f}")


if __name__ == "__main__":
    main()
