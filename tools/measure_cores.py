"""在 P-Core 與 E-Core 上執行相同的評測，比較時間與能量。

用法：python tools/measure_cores.py [--sizes 1000000] [--seeds 42,100,...] [--output-dir results]
輸出 core_performance.csv 與 core_efficiency.csv，每個種子一列。預設約需 25 分鐘；
期間請接上電源並關閉其他程式，因為能量讀數涵蓋整顆 CPU。
"""
# 運作原理：
#   若先測完一種核心再測另一種，溫度或背景程式的變化會被誤認為核心的差異。
#   因此每個種子都連續量測兩種核心，並輪流決定先後，讓這些變化平均影響兩邊。
#   兩種核心使用相同的執行檔、種子與資料，唯一的差別是執行緒固定的位置。
#   每輪結束時印出其他程式的 CPU 用量；明顯偏高的種子受到干擾，應重測。
import argparse
import ctypes
import subprocess
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BENCHMARK = ROOT / "build" / "benchmark.exe"
CORES = ["performance", "efficiency"]


# 開機至今，所有邏輯處理器的忙碌時間總和（秒）。核心時間已包含閒置時間，因此要扣除。
def busy_seconds():
    idle, kernel, user = (ctypes.c_ulonglong() for _ in range(3))
    ctypes.windll.kernel32.GetSystemTimes(*map(ctypes.byref, (idle, kernel, user)))
    return (kernel.value + user.value - idle.value) / 1e7  # 單位為 100 奈秒


# 執行一輪評測，回傳其他程式平均占用幾顆邏輯處理器。
def run(arguments):
    start, busy = time.monotonic(), busy_seconds()
    process = subprocess.Popen(arguments, stdout=subprocess.DEVNULL)
    if process.wait() != 0:
        raise SystemExit("評測失敗")
    created, ended, kernel, user = (ctypes.c_ulonglong() for _ in range(4))
    ctypes.windll.kernel32.GetProcessTimes(
        ctypes.c_void_p(int(process._handle)),
        *map(ctypes.byref, (created, ended, kernel, user)))
    used = busy_seconds() - busy - (kernel.value + user.value) / 1e7
    return used / (time.monotonic() - start)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sizes", default="1000000")
    parser.add_argument("--seeds", default="42,100,777,2026,99999")
    parser.add_argument("--output-dir", type=Path, default=ROOT / "results")
    args = parser.parse_args()

    lines = {core: [] for core in CORES}
    with tempfile.TemporaryDirectory() as folder:
        for i, seed in enumerate(args.seeds.split(",")):
            for core in CORES if i % 2 == 0 else reversed(CORES):
                path = Path(folder) / "run.csv"
                others = run([BENCHMARK, "--core", core, "--energy", "--sizes", args.sizes,
                              "--seeds", seed, "--output", path])
                print(f"種子 {seed}：{core}，其他程式平均使用 {others:.2f} 顆邏輯處理器", flush=True)
                header, *rows = path.read_text(encoding="utf-8").splitlines()
                lines[core] += rows if lines[core] else [header, *rows]
    # 全部完成後才寫入，中途停止時不會留下不完整的結果。
    args.output_dir.mkdir(parents=True, exist_ok=True)
    for core in CORES:
        path = args.output_dir / f"core_{core}.csv"
        path.write_text("\n".join(lines[core]) + "\n", encoding="utf-8", newline="\n")
        print(f"已輸出 {path}")


if __name__ == "__main__":
    main()
