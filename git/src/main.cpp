#include "../head/DataGenerator.h"
#include "../head/Algorithms.h"
#include "../head/VtuneProfiler.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#endif

namespace {

struct Config {
    std::vector<std::size_t> sizes{20000, 30000, 40000, 50000, 60000, 70000, 80000, 90000, 100000};
    std::vector<std::uint32_t> seeds{42, 100, 777, 2026, 99999};
    int iterations = 5;
};

void printUsage(const char* program) {
    std::cout
        << "Usage: " << program
        << " [--size N] [--sizes N1,N2] [--iterations N] [--full]\n"
        << "  default sizes: 20,000 through 100,000 in 10,000 increments\n"
        << "  --full uses 5,000,000 elements and 5 fixed seeds\n";
}

Config parseArgs(int argc, char** argv) {
    Config config;
    for (int i = 1; i < argc; ++i) {
        std::string arg(argv[i]);
        if (arg == "--size" && i + 1 < argc) {
            config.sizes = {static_cast<std::size_t>(std::stoull(argv[++i]))};
        } else if (arg == "--sizes" && i + 1 < argc) {
            config.sizes.clear();
            std::string text(argv[++i]);
            std::size_t begin = 0;
            while (begin <= text.size()) {
                std::size_t comma = text.find(',', begin);
                std::string token = text.substr(begin, comma - begin);
                if (!token.empty()) config.sizes.push_back(static_cast<std::size_t>(std::stoull(token)));
                if (comma == std::string::npos) break;
                begin = comma + 1;
            }
        } else if (arg == "--iterations" && i + 1 < argc) {
            config.iterations = std::max(1, std::stoi(argv[++i]));
        } else if (arg == "--full") {
            config.sizes = {5000000};
        } else if (arg == "--help" || arg == "-h") {
            printUsage(argv[0]);
            std::exit(0);
        }
    }
    return config;
}

double medianMilliseconds(std::vector<double> values) {
    std::sort(values.begin(), values.end());
    return values[values.size() / 2];
}

template <class Operation>
double measure(const std::string& taskName, Operation operation, int iterations) {
    std::vector<double> samples;
    samples.reserve(static_cast<std::size_t>(iterations));
    for (int i = 0; i < iterations; ++i) {
        double sample;
        {
            benchmark::ScopedVtuneTask task(taskName.c_str());
            auto start = std::chrono::steady_clock::now();
            operation();
            auto end = std::chrono::steady_clock::now();
            sample = std::chrono::duration<double, std::milli>(end - start).count();
        }
        samples.push_back(sample);
    }
    return medianMilliseconds(std::move(samples));
}

std::string profileTaskName(
    const char* category,
    const char* structure,
    benchmark::DataDistribution distribution,
    std::size_t size,
    std::uint32_t seed
) {
    return std::string(category) + "/" + structure
        + " [" + benchmark::distributionName(distribution)
        + ", size=" + std::to_string(size)
        + ", seed=" + std::to_string(seed) + "]";
}

void addRow(
    std::ofstream& csv,
    const char* category,
    const char* structure,
    benchmark::DataDistribution distribution,
    std::size_t size,
    std::uint32_t seed,
    double medianMs
) {
    csv << category << ','
        << structure << ','
        << benchmark::distributionName(distribution) << ','
        << size << ','
        << seed << ','
        << std::fixed << std::setprecision(6) << medianMs << ",N/A,N/A\n";
}

} // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    Config config = parseArgs(argc, argv);
    std::filesystem::create_directories("git/bin");
    std::filesystem::create_directories("report");

    std::ofstream csv("report/benchmark.csv");
    if (!csv) {
        std::cerr << "Unable to open report/benchmark.csv\n";
        return 1;
    }
    csv << "category,structure,data_distribution,size,seed,median_ms,cpu_energy_j,dram_energy_j\n";

    benchmark::DataDistribution distributions[] = {
        benchmark::DataDistribution::Random,
        benchmark::DataDistribution::NearlySorted,
        benchmark::DataDistribution::HighlyDuplicate
    };

    for (std::size_t size : config.sizes) {
        for (std::uint32_t seed : config.seeds) {
            for (benchmark::DataDistribution distribution : distributions) {
                std::vector<int> data = benchmark::generateData(size, distribution, seed);

                double ms = measure(
                    profileTaskName("linear", "array", distribution, size, seed),
                    [&] { benchmark::arrayTraversal(data); },
                    config.iterations
                );
                addRow(csv, "linear", "array", distribution, size, seed, ms);

                ms = measure(
                    profileTaskName("linear", "linked_list", distribution, size, seed),
                    [&] { benchmark::linkedListTraversal(data); },
                    config.iterations
                );
                addRow(csv, "linear", "linked_list", distribution, size, seed, ms);

                ms = measure(
                    profileTaskName("linear", "unrolled_linked_list", distribution, size, seed),
                    [&] { benchmark::unrolledListTraversal(data); },
                    config.iterations
                );
                addRow(csv, "linear", "unrolled_linked_list", distribution, size, seed, ms);

                ms = measure(
                    profileTaskName("search", "hash_table", distribution, size, seed),
                    [&] {
                        std::unordered_map<int, bool> table;
                        table.reserve(data.size());
                        for (int value : data) table.emplace(value, true);
                        for (int value : data) {
                            benchmark::checksumSink += table.find(value) != table.end();
                        }
                    },
                    config.iterations
                );
                addRow(csv, "search", "hash_table", distribution, size, seed, ms);

                ms = measure(
                    profileTaskName("search", "red_black_tree", distribution, size, seed),
                    [&] {
                        std::map<int, bool> tree;
                        for (int value : data) tree.emplace(value, true);
                        for (int value : data) {
                            benchmark::checksumSink += tree.find(value) != tree.end();
                        }
                    },
                    config.iterations
                );
                addRow(csv, "search", "red_black_tree", distribution, size, seed, ms);

                ms = measure(
                    profileTaskName("search", "binary_search_sorted_array", distribution, size, seed),
                    [&] {
                        std::vector<int> sorted = data;
                        std::sort(sorted.begin(), sorted.end());
                        for (int value : data) {
                            benchmark::checksumSink +=
                                std::binary_search(sorted.begin(), sorted.end(), value);
                        }
                    },
                    config.iterations
                );
                addRow(csv, "search", "binary_search_sorted_array", distribution, size, seed, ms);

                ms = measure(
                    profileTaskName("sorting", "quick_sort", distribution, size, seed),
                    [&] {
                        std::vector<int> sorted = data;
                        if (!sorted.empty()) {
                            benchmark::quickSort(
                                sorted,
                                0,
                                static_cast<std::ptrdiff_t>(sorted.size()) - 1
                            );
                        }
                    },
                    config.iterations
                );
                addRow(csv, "sorting", "quick_sort", distribution, size, seed, ms);

                ms = measure(
                    profileTaskName("sorting", "merge_sort", distribution, size, seed),
                    [&] {
                        std::vector<int> sorted = data;
                        benchmark::mergeSort(sorted);
                    },
                    config.iterations
                );
                addRow(csv, "sorting", "merge_sort", distribution, size, seed, ms);

                std::cout << "Completed size=" << size
                          << " seed=" << seed
                          << " distribution=" << benchmark::distributionName(distribution) << '\n';
            }
        }
    }

    std::cout << "\nReport written to report/benchmark.csv\n";
    std::cout << "CPU/DRAM energy columns are N/A; VTune profiling results are saved separately.\n";
    return 0;
}
