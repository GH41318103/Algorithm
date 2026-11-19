#include <iostream>
#include <vector>
#include <algorithm>
#include <random>

// ==========================================
// 1. 核心演算法命名空間：專注於排序演算法的實作
// ==========================================
namespace Algo {
    
    // 使用內部匿名命名空間 (Anonymous Namespace)
    // 僅限此檔案內部使用，避免暴露給外部
    namespace {
        // 三數取中法（輔助函式）
        void medianOfThree(std::vector<int>& arr, int low, int mid, int high) {
            if (arr[low] > arr[mid] ) std::swap(arr[low], arr[mid] );
            if (arr[low] > arr[high]) std::swap(arr[low], arr[high]);
            if (arr[mid] > arr[high]) std::swap(arr[mid], arr[high]);
        }
    }

    // 外部可呼叫的 Quick Sort 實作
    void quickSort(std::vector<int>& arr, int low, int high) {
        if (low >= high) return;

        int mid = low + (high - low) / 2;
        medianOfThree(arr, low, mid, high); // 呼叫內部的輔助函式
        
        int pivot = arr[mid];
        std::swap(arr[mid], arr[low]);

        int i = low - 1;
        int j = high + 1;
        while (true) {
            do { i++; } while (arr[i] < pivot);
            do { j--; } while (arr[j] > pivot);
            if (i >= j) break;
            std::swap(arr[i], arr[j]);
        }

        quickSort(arr, low, j);
        quickSort(arr, j + 1, high);
    }
}

// ==========================================
// 2. 基礎設施命名空間：處理記憶體、記憶體對齊與資料結構
// ==========================================
namespace Infra::Memory { // C++17 巢狀命名空間簡寫法
    
    // 封裝記憶體對齊的資料結構
    struct alignas(64) AlignedData {
        std::vector<int> numbers;
    };
}

// ==========================================
// 3. 測試工具命名空間：專門負責生成與處理測試資料
// ==========================================
namespace TestUtils {
    // 透過 using 引入其他命名空間的型態，提高內部程式碼可讀性
    using Infra::Memory::AlignedData;

    // 產生隨機測試資料
    AlignedData generateData(size_t size) {
        AlignedData data;
        data.numbers.reserve(size); // 預先分配空間以提高效能
        for (size_t i = 0; i < size; ++i) {
            data.numbers.push_back(static_cast<int>(i));
        }
        
        std::random_device rd; // 獲取隨機數種子
        std::mt19937 g(rd()); // 使用 Mersenne Twister 隨機數生成器
        std::shuffle(data.numbers.begin(), data.numbers.end(), g); // 隨機打亂資料順序
        
        return data;
    }
}

// ==========================================
// 主程式執行
// ==========================================
int main() {
    std::ios_base::sync_with_stdio(false);
    std::cin.tie(NULL);

    // 使用明確的命名空間路徑
    Infra::Memory::AlignedData testData = TestUtils::generateData(10);

    std::cout << "排序前: ";
    for (int num : testData.numbers) std::cout << num << " ";
    std::cout << "\n";

    if (!testData.numbers.empty()) {
        // 呼叫演算法命名空間中的 quickSort
        Algo::quickSort(testData.numbers, 0, testData.numbers.size() - 1);
    }

    std::cout << "排序後: ";
    for (int num : testData.numbers) std::cout << num << " ";
    std::cout << "\n";

    return 0;
}
