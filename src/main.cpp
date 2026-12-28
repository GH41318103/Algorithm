// benchmark 主程式：解析參數、執行評測、輸出 CSV。
//
// 結束代碼：0 為成功，1 為執行失敗，2 為參數錯誤。
#include <exception>
#include <filesystem>
#include <iostream>
#include <stdexcept>

#include "csv_writer.h"
#include "options.h"
#include "platform.h"
#include "test_runner.h"
#include "vtune_marker.h"

int main(int argc, char* argv[]) {
    enable_utf8_console();
    try {
        const Options options = parse_options(argc, argv);
        if (options.show_help) {
            std::cout << help_text();
            return 0;
        }

        std::cout << "VTune ITT 標記：" << (VtuneTask::enabled() ? "啟用" : "未啟用") << '\n';
        // 必須在評測開始前固定核心，整個過程才會在同一種核心上執行。
        if (options.pin_core) {
            std::cout << pin_to_performance_core() << '\n';
        }

        const auto records = TestRunner(options.runner).run();

        // 由輸出檔名產生彙整檔名，例如 result.csv 對應 result_summary.csv。
        std::filesystem::path summary_path = options.output;
        summary_path.replace_filename(options.output.stem().string() + "_summary.csv");
        write_records_csv(options.output, records);
        write_summary_csv(summary_path, summarize(records));

        std::cout << "已輸出 " << options.output.string() << '\n'
                  << "已輸出 " << summary_path.string() << '\n';
        return 0;
    } catch (const std::invalid_argument& error) {
        // invalid_argument 必須先攔截，因為它也屬於 std::exception。
        std::cerr << "參數錯誤：" << error.what() << "\n使用 --help 查看說明。\n";
        return 2;
    } catch (const std::exception& error) {
        std::cerr << "執行失敗：" << error.what() << '\n';
        return 1;
    }
}
