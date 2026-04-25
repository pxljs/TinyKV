#pragma once
#include <condition_variable>
#include <concepts>
#include <optional>
#include <memory_resource>

namespace tiny_kv{

// 策略接口（Policy Concept）
// 定义一个清理策略必须具备的行为
template<typename P>
concept CleaningPolicy = requires(P p,void(*action)()){
    { p.start(action)} -> std::same_as<void>;
    { p.end()} -> std::same_as<void>;
};

// 具体的策略实现
// 策略 A：后台线程清理(适合服务器)
class BackgroundCleaningPolicy {
private:
    std::jthread cleaner_thread_;
    std::condition_variable_any cv_;
    std::mutex cv_m_;

public:
    template<typename Action>
    void start(Action&& action) {
        cleaner_thread_ = std::jthread([this, act = std::forward<Action>(action)](std::stop_token stoken) {
            while (!stoken.stop_requested()) {
                {
                // 每1s执行一次act
                std::unique_lock lock(cv_m_);
                cv_.wait_for(lock, std::chrono::seconds(1), [&stoken] {
                    return stoken.stop_requested();
                });
                if (stoken.stop_requested()) break;
                
                act(); // 执行外部传进来的清理逻辑 
                }
            }
        });
    }

    void end() {
        if(cleaner_thread_.joinable()){
            cleaner_thread_.request_stop();
        }
    }
};

// 策略 B：什么都不做的Lazy_clean(零开销，适合嵌入式)
class NoCleanupPolicy {
public:
    template<typename Action>
    void start(Action&&) {} // 把传进来的动作直接丢弃，什么都不做
    void end() {}
};

// 约束类型K必须是可哈希的，并且支持 == 比较
template<typename K>
concept Hashable = requires(K a){
    {std::hash<K>{}(a)} -> std::convertible_to<std::size_t>;
    {a == a} -> std::convertible_to<bool>;
};

template<Hashable K, typename V,CleaningPolicy Policy = NoCleanupPolicy>
class KVStore {
private:
    // 核心点：PIMPL 模式 
    // 这里只声明一个内部类，但不定义它
    struct Impl;
    std::unique_ptr<Impl> pimpl_;

    Policy policy_; // 策略对象

public:
    explicit KVStore(std::pmr::memory_resource* mem_res = std::pmr::get_default_resource());
    ~KVStore();

    // 资源类、核心管理类禁止拷贝
    KVStore(const KVStore&) = delete;
    KVStore& operator=(const KVStore&) = delete;
    KVStore(KVStore&&) noexcept;
    KVStore& operator=(KVStore&&) noexcept;

    void put(const K& key, const V& value, std::chrono::milliseconds ttl);
    std::optional<V> get(const K& key);
    bool remove(const K& key);
    size_t size() const;
};

} // namespace tiny_kv

#include "kv_store_impl.ipp"