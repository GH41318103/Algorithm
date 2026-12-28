// CSV 輸出的實作。先寫一列欄位名稱，之後每筆結果一列。
#include "csv_writer.h"

#include <fstream>
#include <initializer_list>
#include <iomanip>
#include <stdexcept>

namespace {

// 建立所需的目錄並開啟檔案，數值固定輸出到小數點後六位。
std::ofstream open_csv(const std::filesystem::path& path) {
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path());
    }
    std::ofstream file(path);
    if (!file) {
        throw std::runtime_error("無法寫入檔案（是否正被 Excel 開啟？）：" + path.string());
    }
    file << std::fixed << std::setprecision(6);
    return file;
}

// 單次操作的能量可能只有數微焦耳，因此使用科學記號保留有效位數。
void write_joules(std::ofstream& file, double joules) {
    file << ',' << std::scientific << joules << std::fixed;
}

// 寫完後再檢查一次，才能發現磁碟空間不足等中途發生的錯誤。
void finish(std::ofstream& file, const std::filesystem::path& path) {
    file.flush();
    if (!file) {
        throw std::runtime_error("寫入檔案時發生錯誤：" + path.string());
    }
}

}  // namespace

// 每個種子一列。
void write_records_csv(const std::filesystem::path& path,
                       const std::vector<BenchmarkRecord>& records) {
    std::ofstream file = open_csv(path);
    file << "category,structure,operation,variant,distribution,size,seed,median_time_ms,"
            "memory_bytes,cpu_energy_j,dram_energy_j,cpu_package_energy_j,idle_power_w\n";
    for (const BenchmarkRecord& r : records) {
        file << r.category << ',' << r.structure << ',' << r.operation << ',' << r.variant << ','
             << to_string(r.distribution) << ',' << r.size << ',' << r.seed << ',' << r.median_ms
             << ',' << r.memory_bytes;
        if (r.energy) {
            write_joules(file, r.energy->net_joules);
            file << ",N/A";
            write_joules(file, r.energy->package_joules);
            file << ',' << r.energy->idle_watts << '\n';
        } else {
            file << ",N/A,N/A,N/A,N/A\n";
        }
    }
    finish(file, path);
}

// 各種子彙整後一列，附上最小與最大值。
void write_summary_csv(const std::filesystem::path& path,
                       const std::vector<SummaryRecord>& summaries) {
    std::ofstream file = open_csv(path);
    file << "category,structure,operation,variant,distribution,size,seed_count,"
            "grand_average_ms,min_seed_ms,max_seed_ms,average_memory_bytes,"
            "average_cpu_energy_j,min_cpu_energy_j,max_cpu_energy_j,"
            "average_cpu_package_energy_j,min_cpu_package_energy_j,"
            "max_cpu_package_energy_j\n";
    for (const SummaryRecord& s : summaries) {
        file << s.category << ',' << s.structure << ',' << s.operation << ',' << s.variant << ','
             << to_string(s.distribution) << ',' << s.size << ',' << s.seed_count << ','
             << s.average_ms << ',' << s.min_ms << ',' << s.max_ms << ','
             << s.average_memory_bytes;
        if (s.energy_count > 0) {
            for (double joules : {s.average_net_joules, s.min_net_joules, s.max_net_joules,
                                  s.average_package_joules, s.min_package_joules,
                                  s.max_package_joules}) {
                write_joules(file, joules);
            }
            file << '\n';
        } else {
            file << ",N/A,N/A,N/A,N/A,N/A,N/A\n";
        }
    }
    finish(file, path);
}
