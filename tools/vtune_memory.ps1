# 以 VTune Memory Access 比較不同資料量下的記憶體停頓，驗證「資料超出快取後變慢」。
# 必須在系統管理員 PowerShell 執行，約 9 分鐘；期間請接上電源並關閉其他程式。
#   powershell -ExecutionPolicy Bypass -File tools\vtune_memory.ps1
# 結果輸出到 results\vtune\cache_<演算法>_<資料量>.tsv；
# 二分搜尋與兩種改良版另以 Microarchitecture Exploration 分析，輸出 uarch_<演算法>_<資料量>.tsv。
# 指定 -Sizes 時請在 PowerShell 內直接執行腳本，因為 powershell -File 不會解析陣列。
# 運作原理
#   1. 對每種演算法與資料量，以 VTune 執行一次 benchmark，收集 CPU 的硬體計數器。
#   2. 全部收集完畢後，再產生以操作區段分組的報表。
#   執行檔需以 BENCHMARK_WITH_VTUNE_ITT 建置，報表才能依操作分開顯示。
param(
    # hotspots 不需要管理員權限，但沒有記憶體指標，只用來檢查流程
    [ValidateSet('memory-access', 'hotspots')][string]$Analysis = 'memory-access',
    [int[]]$Sizes = @(100000, 1000000, 2000000, 5000000),
    [switch]$SearchOnly,  # 只比較二分搜尋與改良版
    [string]$OutputDir
)

# 執行檔、暫存目錄與輸出目錄的位置。
$root = Split-Path $PSScriptRoot
$benchmark = Join-Path $root 'build-vtune\benchmark.exe'
$work = Join-Path $env:TEMP 'algorithm_vtune'
if (-not $OutputDir) { $OutputDir = Join-Path $root 'results\vtune' }

# 讀取硬體計數器需要管理員權限，先行檢查，避免執行到一半才失敗。
$identity = [Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()
$isAdmin = $identity.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
if ($Analysis -eq 'memory-access' -and -not $isAdmin) {
    Write-Host '需要系統管理員權限：請在開始功能表的 PowerShell 上按右鍵，選「以系統管理員身分執行」。'
    exit 1
}
if (-not $env:VTUNE_PROFILER_2026_DIR) { Write-Host '找不到環境變數 VTUNE_PROFILER_2026_DIR。'; exit 1 }
$vtune = Join-Path $env:VTUNE_PROFILER_2026_DIR 'bin64\vtune.exe'
foreach ($file in $vtune, $benchmark) {
    if (-not (Test-Path $file)) { Write-Host "找不到 $file，建置方式見 README.md。"; exit 1 }
}

# 計時次數依操作長短調整，讓要觀察的操作累計約 1 秒，取樣數才足夠。
$iterations = @{
    Array        = @{ 100000 = 5000; 1000000 = 4000; 2000000 = 3000; 5000000 = 700 }
    BinarySearch = @{ 100000 = 100; 1000000 = 80; 2000000 = 70; 5000000 = 50 }
    RedBlackTree = @{ 100000 = 60; 1000000 = 25; 2000000 = 20; 5000000 = 14 }
    BranchlessSearch = @{ 100000 = 250; 1000000 = 150; 2000000 = 100; 5000000 = 70 }
    EytzingerSearch = @{ 100000 = 300; 1000000 = 200; 2000000 = 150; 5000000 = 100 }
}

# 二分搜尋的停頓多半歸在分支預測錯誤，只看 Memory Bound 會誤判，因此加測整體的管線分布。
$jobs = @()
if (-not $SearchOnly) {
    foreach ($algorithm in 'Array', 'BinarySearch', 'RedBlackTree') {
        $jobs += @{ Prefix = 'cache'; Algorithm = $algorithm; Analysis = $Analysis }
    }
}
if ($Analysis -eq 'memory-access') {
    foreach ($algorithm in 'BinarySearch', 'BranchlessSearch', 'EytzingerSearch') {
        $jobs += @{ Prefix = 'uarch'; Algorithm = $algorithm; Analysis = 'uarch-exploration' }
    }
}

# 第一階段：逐一收集。
New-Item -ItemType Directory -Force $OutputDir, $work | Out-Null
$runs = @()
foreach ($job in $jobs) {
    $algorithm = $job.Algorithm
    foreach ($size in $Sizes) {
        $count = $iterations[$algorithm][$size]
        if (-not $count) { Write-Host "不支援的資料量：$size"; exit 1 }
        $name = "$($job.Prefix)_${algorithm}_$size"
        $result = Join-Path $work $name
        if (Test-Path $result) { Remove-Item -Recurse -Force $result }
        Write-Host "[$($runs.Count + 1)/$($jobs.Count * $Sizes.Count)] $algorithm N=$size ($($job.Analysis))"
        $options = @('-collect', $job.Analysis)
        if ($job.Analysis -eq 'memory-access') { $options += '-knob', 'dram-bandwidth-limits=false' }
        # 收集必須逐一進行；較耗時的整理工作留到最後平行處理，不干擾量測
        $options += '-finalization-mode=none', '-result-dir', $result, '--', $benchmark,
            '--algo', $algorithm, '--dist', 'random', '--sizes', $size, '--seeds', 42,
            '--warmup', 1, '--iterations', $count, '--linear-queries', 1,
            '--output', (Join-Path $work "$name.csv")
        & $vtune $options *> (Join-Path $work "$name.log")
        if ($LASTEXITCODE -ne 0) {
            Write-Host "收集失敗，記錄檔：$(Join-Path $work "$name.log")"
            Get-Content (Join-Path $work "$name.log") | Select-String 'Error' | Select-Object -First 5
            exit 1
        }
        $runs += $name
    }
}

Write-Host '整理結果中...'
$failed = $false
for ($i = 0; $i -lt $runs.Count; $i += 4) {
    # 第二階段：每次同時產生最多 4 份報表，全部完成後再處理下一批。
    $batch = foreach ($name in $runs[$i..([Math]::Min($i + 3, $runs.Count - 1))]) {
        $arguments = "-report hotspots -r `"$(Join-Path $work $name)`" -group-by task -format csv"
        $process = Start-Process $vtune $arguments -PassThru -WindowStyle Hidden `
            -RedirectStandardOutput (Join-Path $work "$name.tsv") `
            -RedirectStandardError (Join-Path $work "$name.report.log")
        [pscustomobject]@{ Name = $name; Process = $process }
    }
    foreach ($item in $batch) {
        $item.Process.WaitForExit()
        $report = Join-Path $work "$($item.Name).tsv"
        # 報表必須包含演算法的區段，否則視為失敗
        if (Select-String -Path $report -Pattern '^(Array|RedBlackTree|\w+Search)/' -Quiet) {
            Copy-Item $report $OutputDir -Force
        } else {
            Write-Host "報表不完整：$report"
            $failed = $true
        }
    }
}
if ($failed) { exit 1 }
Write-Host "完成，結果在 $OutputDir"
