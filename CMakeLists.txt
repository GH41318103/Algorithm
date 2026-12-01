cmake_minimum_required(VERSION 3.16)
project(ALGORITHMS LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(benchmark
    git/src/main.cpp
)

option(BENCHMARK_WITH_VTUNE_ITT "Add Intel VTune ITT task annotations" OFF)
set(
    VTUNE_PROFILER_ROOT
    "$ENV{VTUNE_PROFILER_2026_DIR}"
    CACHE PATH "Intel VTune Profiler installation directory"
)

if(BENCHMARK_WITH_VTUNE_ITT)
    if(NOT VTUNE_PROFILER_ROOT)
        message(FATAL_ERROR "Set VTUNE_PROFILER_ROOT or VTUNE_PROFILER_2026_DIR to the VTune installation.")
    endif()

    target_compile_definitions(benchmark PRIVATE BENCHMARK_WITH_VTUNE_ITT)
    target_include_directories(benchmark PRIVATE "${VTUNE_PROFILER_ROOT}/sdk/include")
    target_link_libraries(benchmark PRIVATE "${VTUNE_PROFILER_ROOT}/lib64/libittnotify.lib")
endif()
