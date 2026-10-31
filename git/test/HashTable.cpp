#include <iostream>
#include <vector>
#include <string>
#include <sstream>
#include <iomanip>
#include <cstdint>
#include <cmath>
#include <list>

using namespace std;

// ==========================================
// 1. SHA-256 加密類別 (純 C++ 手動實作)
// ==========================================
class SHA256 {
private:
    uint32_t m_state[8];
    static const uint32_t K[64];

    uint32_t rotr        (uint32_t x, uint32_t n            ) { return (x >> n) | (x << (32 - n));             }
    uint32_t choose      (uint32_t x, uint32_t y, uint32_t z) { return (x & y) ^ (~x & z);                     }
    uint32_t majority    (uint32_t x, uint32_t y, uint32_t z) { return (x & y) ^ (x & z) ^ (y & z);            }
    uint32_t sig0        (uint32_t x                        ) { return rotr(x, 7) ^ rotr(x, 18) ^ (x >> 3);    }
    uint32_t sig1        (uint32_t x                        ) { return rotr(x, 17) ^ rotr(x, 19) ^ (x >> 10);  }
    uint32_t sig_zero    (uint32_t x                        ) { return rotr(x, 2) ^ rotr(x, 13) ^ rotr(x, 22); }
    uint32_t sig_one     (uint32_t x                        ) { return rotr(x, 6) ^ rotr(x, 11) ^ rotr(x, 25); }

    void transform(const uint8_t* message) {
        uint32_t w[64];
        for (int i = 0, j = 0; i < 16; ++i, j += 4) {
            w[i] = (message[j] << 24)     | 
                   (message[j + 1] << 16) | 
                   (message[j + 2] << 8)  | 
                   (message[j + 3]);
        }
        for (int i = 16; i < 64; ++i) {
            w[i] = sig1(w[i - 2]) + w[i - 7] + sig0(w[i - 15]) + w[i - 16];
        }

        uint32_t a = m_state[0], 
                 b = m_state[1], 
                 c = m_state[2], 
                 d = m_state[3];
        uint32_t e = m_state[4], 
                 f = m_state[5], 
                 g = m_state[6], 
                 h = m_state[7];

        for (int i = 0; i < 64; ++i) {
            uint32_t t1 = h + sig_one(e) + choose(e, f, g) + K[i] + w[i];
            uint32_t t2 = sig_zero(a) + majority(a, b, c);
            h = g; 
            g = f; 
            f = e;
            e = d + t1;
            d = c; 
            c = b; 
            b = a;
            a = t1 + t2;
        }

        m_state[0] += a; 
        m_state[1] += b; 
        m_state[2] += c; 
        m_state[3] += d;
        m_state[4] += e;
        m_state[5] += f; 
        m_state[6] += g; 
        m_state[7] += h;
    }

public:
    SHA256() {
        m_state[0] = 0x6a09e667; 
        m_state[1] = 0xbb67ae85; 
        m_state[2] = 0x3c6ef372; 
        m_state[3] = 0xa54ff53a;
        m_state[4] = 0x510e527f; 
        m_state[5] = 0x9b05688c; 
        m_state[6] = 0x1f83d9ab; 
        m_state[7] = 0x5be0cd19;
    }

    string hash(const string& input) {
        vector<uint8_t> msg(input.begin(), input.end());
        uint64_t bit_len = msg.size() * 8;

        msg.push_back(0x80);
        while ((msg.size() + 8) % 64 != 0) {
            msg.push_back(0x00);
        }
        for (int i = 7; i >= 0; --i) {
            msg.push_back((bit_len >> (i * 8)) & 0xFF);
        }

        for (size_t i = 0; i < msg.size(); i += 64) {
            transform(&msg[i]);
        }

        stringstream ss;
        for (int i = 0; i < 8; ++i) {
            ss << hex << setw(8) << setfill('0') << m_state[i];
        }
        return ss.str();
    }
};

// 初始化 SHA256 常數 Key
const uint32_t SHA256::K[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76ca1422,
    0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2, 0x3956c25b, 0x59f111f1,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
    0xca62c1d6, 0xe31b655f, 0xf42e1a4c, 0x98406731, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3,
    0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354
};


// ==========================================
// 2. 容量為 256 的自訂雜湊表 (HashTable256)
// ==========================================
namespace HashTable {

    class HashTable256 {
    private:
        int capacity;
        vector<list<int>> table;

        int hashFunction(int key) {
            return abs(key) % capacity;
        }

    public:
        HashTable256() : capacity(256) {
            table.resize(capacity);
        }

        void insert(int key) {
            int index = hashFunction(key);
            table[index].push_back(key);
        }

        void remove(int key) {
            int index = hashFunction(key);
            for (auto it = table[index].begin(); it != table[index].end(); ++it) {
                if (*it == key) {
                    table[index].erase(it);
                    return;
                }
            }
        }

        bool search(int key) {
            int index = hashFunction(key);
            for (const auto& item : table[index]) {
                if (item == key)
                    return true;
            }
            return false;
        }

        void display() {
            for (int i = 0; i < capacity; ++i) {
                if (!table[i].empty()) {
                    cout << "Bucket " << i << ": ";
                    for (const auto& item : table[i]) {
                        cout << item << " -> ";
                    }
                    cout << "nullptr" << endl;
                }
            }
        }
    };

}


// ==========================================
// 3. 統一測試模組與單一入口 Main 函數
// ==========================================
namespace TestUtils {
    void testAll() {
        // --- 測試 SHA-256 ---
        cout << "========================================" << endl;
        cout << "1. 測試 SHA-256 密碼學雜湊演算法" << endl;
        cout << "========================================" << endl;
        SHA256 sha;
        string input = "Hello, World!";
        cout << "輸入字串: " << input << endl;
        cout << "SHA-256 結果: " << sha.hash(input) << endl;
        cout << endl;

        // --- 測試 HashTable256 ---
        cout << "========================================" << endl;
        cout << "2. 測試容量為 256 的自訂雜湊表" << endl;
        cout << "========================================" << endl;
        HashTable::HashTable256 ht;

        ht.insert(15);
        ht.insert(271); // 271 % 256 = 15 (製造雜湊衝突)
        ht.insert(-15); // 負數安全映射測試
        ht.insert(5);

        cout << "【插入資料後非空雜湊桶狀態】" << endl;
        ht.display();

        cout << "\n【搜尋功能測試】" << endl;
        cout << "搜尋 271: " << (ht.search(271) ? "找到 (Found)" : "未找到 (Not Found)") << endl;
        cout << "搜尋 -15: " << (ht.search(-15) ? "找到 (Found)" : "未找到 (Not Found)") << endl;
        cout << "搜尋 100: " << (ht.search(100) ? "找到 (Found)" : "未找到 (Not Found)") << endl;

        ht.remove(271);
        cout << "\n【移除 271 後非空雜湊桶狀態】" << endl;
        ht.display();
        cout << "========================================" << endl;
    }
}

int main() {
    // 呼叫統一測試函式
    TestUtils::testAll();
    return 0;
}
