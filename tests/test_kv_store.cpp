#include <gtest/gtest.h>
#include "tiny_kv/kv_store.hpp"
#include <thread>
#include <chrono>

using namespace std::chrono_literals;

// // 测试用例 1：基本功能
// TEST(KVStoreTest, BasicPutGet){
//     tiny_kv::KVStore store;
//     store.put("key1","value1",1s);

//     auto val = store.get("key1");
//     ASSERT_TRUE(val.has_value());
//     EXPECT_EQ(*val, "value1"); // expect equal
// }

// // 测试用例 2：过期逻辑
// TEST(KVStoreTest, ExpirationLogic) {
//     tiny_kv::KVStore store;
//     store.put("short_lived", "data", 100ms);

//     // 存完立即取应该是有的
//     EXPECT_TRUE(store.get("short_lived").has_value());

//     // 等待过期
//     std::this_thread::sleep_for(200ms);
//     EXPECT_FALSE(store.get("short_lived").has_value());
//     EXPECT_EQ(store.size(), 0);
// }

// // 测试用例 3：并发压力测试
// TEST(KVStoreTest, ConcurrencyStress) {
//     tiny_kv::KVStore store;
//     const int num_threads = 20;
//     const int ops_per_thread = 500;
//     std::vector<std::jthread> threads;

//     for(int i = 0;i < num_threads;i++){
//         threads.emplace_back([&store, i](){
//             for(int j = 0; j < ops_per_thread;j++){
//                 store.put("key" + std::to_string(i), "val" + std::to_string(i),500ms);
//                 store.get("key" + std::to_string(i));
//             }
//         });
//     }
//     // jthread 会自动 join
// }

// // 测试用例 4：删除功能
// TEST(KVStoreTest, RemoveFunction) {
//     tiny_kv::KVStore store;
//     store.put("to_delete", "val", 1s);
//     EXPECT_TRUE(store.get("to_delete").has_value());
//     EXPECT_TRUE(store.remove("to_delete"));
//     EXPECT_FALSE(store.get("to_delete").has_value());
//     EXPECT_FALSE(store.remove("non_exist"));
// }