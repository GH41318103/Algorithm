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
        if (options.pin_core) {
            std::cout << pin_to_performance_core() << '\n';
        }

        const auto records = TestRunner(options.runner).run();

        std::filesystem::path summary_path = options.output;
        summary_path.replace_filename(options.output.stem().string() + "_summary.csv");
        write_records_csv(options.output, records);
        write_summary_csv(summary_path, summarize(records));

        std::cout << "已輸出 " << options.output.string() << '\n'
                  << "已輸出 " << summary_path.string() << '\n';
        return 0;
    } catch (const std::invalid_argument& error) {
        std::cerr << "參數錯誤：" << error.what() << "\n使用 --help 查看說明。\n";
        return 2;
    } catch (const std::exception& error) {
        std::cerr << "執行失敗：" << error.what() << '\n';
        return 1;
    }
}
