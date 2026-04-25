#include "tiny_kv/kv_store.hpp"
#include <iostream>
#include <string>
#include <thread>
#include <chrono>
#include <memory_resource>

// 自定义结构体作为key
struct AccountKey {
    int id;
    std::string region;

    // 必须提供相等比较，否则map不知道如何处理哈希冲突
    bool operator==(const AccountKey& other) const{
        return id == other.id && region == other.region;
    }
};

// 并在std命名空间下面特化hash模版
namespace std {
    template<>
    struct hash<AccountKey>
    {
        size_t operator()(const AccountKey& k) const {
            // 简单的哈希组合算法 (Hash Combine),在实际工程中，通常使用 boost::hash_combine 或位运算
            return hash<int>{}(k.id) ^ (hash<string>{}(k.region) << 1);
        }
    };
}

int main() {
    using namespace std::chrono_literals;

    // std::cout << "--- Phase 8: Extreme Performance with Memory Pools ---\n";

    // // std::byte stack_buffer[1024 * 1024];
    // std::vector<std::byte> arena_buffer(10 * 1024 * 1024);

    // // 将这块内存包装成一个“单调递增内存池”（Monotonic Buffer Resource）
    // // 它的原理是：每次分配内存只移动指针，不复用，分配极快（O(1)复杂度）
    // std::pmr::monotonic_buffer_resource memory_pool(arena_buffer.data(), arena_buffer.size(), std::pmr::get_default_resource());
    // // std::pmr::monotonic_buffer_resource memory_pool(stack_buffer, sizeof(stack_buffer), std::pmr::null_memory_resource());

    // tiny_kv::KVStore<std::string, int, tiny_kv::NoCleanupPolicy> fast_store(&memory_pool);

    // // 下面测试性能
    // auto start_time = std::chrono::high_resolution_clock::now();

    // // 疯狂写入 10000 条数据
    // for (int i = 0; i < 100000; ++i) {
    //     // 这些节点全部分配在我们刚才申请的 stack_buffer 数组里
    //     // 完全不与操作系统发生交互，没有 new，没有锁竞争！
    //     fast_store.put("key_" + std::to_string(i), i, 10s);
    // }

    // auto end_time = std::chrono::high_resolution_clock::now();
    // auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end_time - start_time);

    // std::cout << "Successfully inserted 10000 items WITHOUT asking OS for memory!\n";
    // std::cout << "Time taken: " << duration.count() << " microseconds.\n";

    // // 正常读取验证
    // auto val = fast_store.get("key_99999");
    // if (val) {
    //     std::cout << "Verified data: key_99999 = " << *val << std::endl;
    // }
    std::string log_file = "./logs/kv_store.log";

    {
        std::cout << "--- Session 1: Writing data ---\n";
        tiny_kv::FileWALPersistencePolicy wal(log_file);
        tiny_kv::KVStore<int, int, tiny_kv::NoCleanupPolicy, tiny_kv::FileWALPersistencePolicy> store(std::move(wal));

        store.put(1, 100, 10s);
        store.put(2, 200, 20s);
        std::cout << "Data saved to WAL. Closing store...\n";
    } // 此时 store 析构，模拟程序退出

    std::cout << "\n--- Session 2: Recovering data ---\n";
    {
        tiny_kv::FileWALPersistencePolicy wal(log_file);
        tiny_kv::KVStore<int, int, tiny_kv::NoCleanupPolicy, tiny_kv::FileWALPersistencePolicy> store(std::move(wal));

        auto v1 = store.get(1);
        auto v2 = store.get(2);

        if (v1 && *v1 == 100) std::cout << "Recovered Key 1: 100\n";
        if (v2 && *v2 == 200) std::cout << "Recovered Key 2: 200\n";
    }
    return 0;
}