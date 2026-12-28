# 建置設定。
#
# 運作原理
#   演算法與測試框架先編譯成一個靜態程式庫 benchmark_core，再分別連結到四個執行檔：
#     benchmark          主要評測
#     auto_select        自動選擇的校準與驗證
#     dynamic_benchmark  動態工作負載
#     unit_tests         單元測試
#   因此測試檢查的與評測執行的是同一份程式碼，而且只需編譯一次。
#
# 使用方式：
#   cmake -S . -B build
#   cmake --build build
#   ctest --test-dir build
cmake_minimum_required(VERSION 3.16)
project(AlgorithmBenchmark LANGUAGES C CXX)

# 只有以 VTune 分析時才需要啟用，一般評測不受影響。
option(BENCHMARK_WITH_VTUNE_ITT "以 Intel ITT API 標記測試區段" OFF)

# 未指定時採用 Release。未經最佳化的 Debug 版本不能用來評測效能。
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "建置類型" FORCE)
endif()

# 使用標準 C++17，並關閉編譯器專屬的語法擴充。
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 演算法與測試框架；主程式與單元測試共用
add_library(benchmark_core STATIC
    # 1-3 線性結構
    src/array_list.cpp
    src/linked_list.cpp
    src/unrolled_linked_list.cpp
    # 4-6 搜尋結構
    src/hash_table.cpp
    src/red_black_tree.cpp
    src/binary_search.cpp
    src/branchless_search.cpp
    src/eytzinger_search.cpp
    # 7-8 排序
    src/quick_sort.cpp
    src/merge_sort.cpp
    # 標準函式庫對照組
    src/std_baseline.cpp
    # 自動選擇
    src/dynamic_workload.cpp
    src/algorithm_selector.cpp
    # 測試框架
    src/memory_pool.cpp
    src/data_generator.cpp
    src/benchmark_case.cpp
    src/test_runner.cpp
    src/csv_writer.cpp
    src/options.cpp
    src/platform.cpp
    src/energy_meter.cpp
    src/vtune_marker.cpp
)
target_include_directories(benchmark_core PUBLIC include)

if(WIN32)
    target_link_libraries(benchmark_core PUBLIC pdh)  # Energy Meter 計數器
endif()
# 開啟編譯警告；MSVC 另需指定原始碼為 UTF-8。
if(MSVC)
    target_compile_options(benchmark_core PUBLIC $<$<COMPILE_LANGUAGE:CXX>:/W4 /utf-8>)
else()
    target_compile_options(benchmark_core PUBLIC $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra>)
endif()
if(MINGW)
    # 靜態連結執行階段，避免 PATH 中其他版本的 libstdc++ DLL 被誤載入
    target_link_options(benchmark_core PUBLIC -static)
endif()

# VTune 標記：找出 SDK、編譯它的原始碼，再連結到 benchmark_core。
if(BENCHMARK_WITH_VTUNE_ITT)
    set(VTUNE_DIR "$ENV{VTUNE_PROFILER_2026_DIR}" CACHE PATH "VTune 安裝目錄")
    file(TO_CMAKE_PATH "${VTUNE_DIR}" VTUNE_ROOT)
    set(ITT_SOURCE "${VTUNE_ROOT}/sdk/src/ittnotify/ittnotify_static.c")
    if(NOT EXISTS "${ITT_SOURCE}")
        message(FATAL_ERROR "找不到 ITT SDK：${ITT_SOURCE}\n請設定環境變數 VTUNE_PROFILER_2026_DIR 或 -DVTUNE_DIR=...")
    endif()
    # 直接編譯 SDK 附的原始碼，MinGW 與 MSVC 皆適用
    add_library(ittnotify STATIC "${ITT_SOURCE}")
    target_include_directories(ittnotify SYSTEM PUBLIC
        "${VTUNE_ROOT}/sdk/include" "${VTUNE_ROOT}/sdk/src/ittnotify")
    target_link_libraries(ittnotify PUBLIC ${CMAKE_DL_LIBS})
    target_compile_definitions(benchmark_core PRIVATE BENCHMARK_WITH_VTUNE_ITT)
    target_link_libraries(benchmark_core PRIVATE ittnotify)
endif()

# 執行檔，各自只有一個主程式檔案。
add_executable(benchmark src/benchmark.cpp)
target_link_libraries(benchmark PRIVATE benchmark_core)

add_executable(auto_select src/auto_select.cpp)
target_link_libraries(auto_select PRIVATE benchmark_core)

add_executable(dynamic_benchmark src/dynamic_benchmark.cpp)
target_link_libraries(dynamic_benchmark PRIVATE benchmark_core)

# 單元測試。以群組名稱作為參數，ctest 就能分別顯示每一組的結果。
enable_testing()
add_executable(unit_tests test/unit_tests.cpp)
target_link_libraries(unit_tests PRIVATE benchmark_core)
# 各組互相獨立，可用 ctest -j 平行執行
foreach(group linear search sort memory_pool data_generator runner options selector dynamic)
    add_test(NAME ${group} COMMAND unit_tests ${group})
endforeach()
