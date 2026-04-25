#pragma once
#include <condition_variable>
#include <concepts>
#include <optional>
#include <memory_resource>
#include <fstream>
#include <filesystem>

namespace tiny_kv{

// 约束类型K必须是可哈希的，并且支持 == 比较
template<typename K>
concept Hashable = requires(K a){
    {std::hash<K>{}(a)} -> std::convertible_to<std::size_t>;
    {a == a} -> std::convertible_to<bool>;
};

// 清理策略接口（Policy Concept）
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


// 持久化策略接口（Policy Concept）
template<typename P, typename K, typename V>
concept PersistencePolicy = requires(P p, const K& key, const V& value, std::chrono::milliseconds ttl){
    {p.record_put(key, value, ttl)} -> std::same_as<void>;
    {p.recover([&](K k, V v, std::chrono::milliseconds ttl){})} -> std::same_as<void>;
};
// 策略 1：无持久化（纯内存）
class NoPersistencePolicy {
public:
    template<typename K, typename V>
    void record_put(const K&, const V&, std::chrono::milliseconds) {} // 不记录任何东西

    template<typename RecoverFunc>
    void recover(RecoverFunc&&) {} // 不恢复任何东西
};
// 策略 2：基于文件追加的 WAL 持久化（Write-Ahead Logging）
// 这个策略会在每次 put 操作时，把数据追加写入一个日志文件中，程序启动时再从这个日志文件中恢复数据
// 这种方式简单易实现，但性能较差，适合对性能要求不高的场景
class FileWALPersistencePolicy {
private:
    std::ofstream log_file_;
    std::string log_filename_;

public:
    explicit FileWALPersistencePolicy(const std::string& filename) : log_filename_(filename) {
        // 以二进制、追加模式打开文件
        log_file_.open(log_filename_, std::ios::binary | std::ios::app);
    }

    // 真正的二进制序列化写入
    template<typename K, typename V>
    void record_put(const K& key, const V& value, std::chrono::milliseconds ttl) {
        if (!log_file_.is_open()) {
            return; // 无法打开日志文件，直接放弃记录
        }

        // 简单的二进制序列化示例（实际工程中需要更复杂的格式和错误处理）
        std::string key_str = std::to_string(key); // 假设K是std::string
        std::string value_str = std::to_string(value); // 假设V是std::string

        uint32_t key_len = static_cast<uint32_t>(key_str.size());
        uint32_t value_len = static_cast<uint32_t>(value_str.size());
        int64_t ttl_ms = ttl.count();


        // // 顺序写入磁盘 , 写入键长、键、值长、值和TTL
        log_file_.write(reinterpret_cast<const char*>(&key_len), sizeof(key_len));
        log_file_.write(key_str.data(), key_len);
        log_file_.write(reinterpret_cast<const char*>(&value_len), sizeof(value_len));
        log_file_.write(value_str.data(), value_len);
        log_file_.write(reinterpret_cast<const char*>(&ttl_ms), sizeof(ttl_ms));

        log_file_.flush(); // 强制刷入操作系统缓存
    }

    template<typename RecoverFunc>
    void recover(RecoverFunc&& callback) {
        std::ifstream file(log_filename_, std::ios::binary);
        if (!file.is_open()) return;

        while (file) {
            uint32_t key_len, value_len;
            int64_t ttl_ms;

            // 读取键长
            if (!file.read(reinterpret_cast<char*>(&key_len), sizeof(key_len))) break;
            std::string key(key_len, '\0');
            if (!file.read(&key[0], key_len)) break;

            // 读取值长
            if (!file.read(reinterpret_cast<char*>(&value_len), sizeof(value_len))) break;
            std::string value(value_len, '\0');
            if (!file.read(&value[0], value_len)) break;

            // 读取TTL
            if (!file.read(reinterpret_cast<char*>(&ttl_ms), sizeof(ttl_ms))) break;

            // 调用恢复函数

            callback(key, value, std::chrono::milliseconds(ttl_ms));
        }
    }
};
    
template<Hashable K, typename V,
         typename CleaningPolicyT = NoCleanupPolicy,
         typename PersistencePolicyT = NoPersistencePolicy>
requires CleaningPolicy<CleaningPolicyT> && PersistencePolicy<PersistencePolicyT, K, V> 
// template<Hashable K, typename V, CleaningPolicy CleaningPolicy, PersistencePolicy<K, V> PersistencePolicy>
class KVStore {
private:
    // 核心点：PIMPL 模式 
    // 这里只声明一个内部类，但不定义它
    struct Impl;
    std::unique_ptr<Impl> pimpl_;

    CleaningPolicyT cleaning_policy_;
    PersistencePolicyT persistence_policy_;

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