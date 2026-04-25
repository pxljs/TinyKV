#include <unordered_map>
#include <shared_mutex>
#include <iostream>
#include <optional>

namespace tiny_kv {
// 实现内部的 Impl 结构体
template<Hashable K, typename V,typename CleaningPolicyT,typename PersistencePolicyT>
struct KVStore<K, V, CleaningPolicyT, PersistencePolicyT>::Impl {
    // 别名：使用 steady_clock 保证时间的单调递增（不受系统修改时间影响）
    using TimePoint = std::chrono::steady_clock::time_point;

    // 内部结构：不仅存值，还要存过期时间
    struct Item{
        V value;
        TimePoint expiration;
    };

    // 哈希表，key -> value
    std::pmr::unordered_map<K, Item> data_;

    // 正常来说const的成员函数是不允许修改类变量的，但是加了mutable修饰符，即使在const成员函数中也能实现加锁/解锁
    mutable std::shared_mutex mutex_;

    // 构造函数，将内存资源指针传给 map
    Impl(std::pmr::memory_resource* mem_res) : data_(mem_res) {}

    void do_sweep() {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto now = std::chrono::steady_clock::now();
        size_t count = 0;
        for (auto it = data_.begin(); it != data_.end(); ) {
            if (now > it->second.expiration) {
                it = data_.erase(it);
                count++;
            } else {
                ++it;
            }
        }
        if (count > 0) {
            std::cout << "[Policy Activated] Cleared " << count << " items in background.\n";
        }
    }

};

// 构造函数
template<Hashable K, typename V, typename CleaningPolicyT, typename PersistencePolicyT>
KVStore<K, V, CleaningPolicyT, PersistencePolicyT>::KVStore(std::pmr::memory_resource* mem_res) : pimpl_(std::make_unique<Impl>(mem_res)) {
    persistence_policy_.recover([this](K key, V value, std::chrono::milliseconds ttl){
        this ->pimpl_ -> data_[key] = typename Impl::Item{value, std::chrono::steady_clock::now() + ttl};
    });
    // 把内部的 do_sweep() 函数交给策略去管理
    // 如果是 NoCleanupPolicy，这个函数直接被丢弃。
    // 如果是 BackgroundCleanupPolicy，这个函数会被放到后台线程定期执行。
    cleaning_policy_.start([this]() {
        this -> pimpl_->do_sweep();
    });
}

// 析构函数
template<Hashable K, typename V, typename CleaningPolicyT, typename PersistencePolicyT>
KVStore<K, V, CleaningPolicyT, PersistencePolicyT>::~KVStore(){
    cleaning_policy_.end();
}

// 移动构造
template<Hashable K, typename V, typename CleaningPolicyT, typename PersistencePolicyT>
KVStore<K, V, CleaningPolicyT, PersistencePolicyT>::KVStore(KVStore&&) noexcept = default;

// 赋值
template<Hashable K, typename V, typename CleaningPolicyT, typename PersistencePolicyT>
KVStore<K, V, CleaningPolicyT, PersistencePolicyT>& KVStore<K, V, CleaningPolicyT, PersistencePolicyT>::operator=(KVStore&&) noexcept = default;

// put 实现
template<Hashable K, typename V, typename CleaningPolicyT, typename PersistencePolicyT>
void KVStore<K, V, CleaningPolicyT, PersistencePolicyT>::put(const K& key,const V& value,std::chrono::milliseconds ttl) {
    auto expiration = std::chrono::steady_clock::now() + ttl;
    // 先写日志（持久化）
    persistence_policy_.record_put(key, value, ttl);

    // 写操作加独占锁，作用域结束时自动解锁(RAII)
    std::unique_lock<std::shared_mutex> lock(this -> pimpl_ -> mutex_);
    this -> pimpl_ -> data_[key] = typename Impl::Item{value,expiration};
}

// get实现
template<Hashable K, typename V, typename CleaningPolicyT, typename PersistencePolicyT>
std::optional<V> KVStore<K, V, CleaningPolicyT, PersistencePolicyT>::get(const K& key) {
{
    // 读操作加共享锁，允许多个线程并发读
    std::shared_lock<std::shared_mutex> lock(this -> pimpl_ -> mutex_);
    auto it = this -> pimpl_ -> data_.find(key);

    // 先检查key是否存在
    if(it == this -> pimpl_ -> data_.end()){
        return std::nullopt; // C++17特性，表示没有值
    }

    // 如果没有过期，直接返回
    if(std::chrono::steady_clock::now() <= it->second.expiration){
        return it->second.value;
    }
    // 如果代码运行到这里，说明值过期了，退出大括号作用域，自动释放读锁
}

    // 由于过期需要执行删除操作，因此必须加写锁
    std::unique_lock<std::shared_mutex> lock(this -> pimpl_ -> mutex_);

    // 需要再次查找，因为在释放读锁获取写锁这一瞬间可能有其他线程更新了这个key
    auto it = this -> pimpl_ -> data_.find(key);
    if(it != this -> pimpl_ -> data_.end() && std::chrono::steady_clock::now() > it->second.expiration){
        // 发现过期直接删除，防止内存泄露
        this -> pimpl_ -> data_.erase(it);
    }

    return std::nullopt;
}
    
template<Hashable K, typename V, typename CleaningPolicyT, typename PersistencePolicyT>
// 删除数据，返回值为true表示成功，false表示失败
bool KVStore<K, V, CleaningPolicyT, PersistencePolicyT>::remove(const K& key) {
    std::unique_lock lock(pimpl_ -> mutex_);
    // erase函数返回删除的数量，大于0表示确实有东西删除了
    return pimpl_ -> data_.erase(key) > 0;
}

template<Hashable K, typename V, typename CleaningPolicyT, typename PersistencePolicyT>
// 当前缓存里有多少条数据
size_t KVStore<K, V, CleaningPolicyT, PersistencePolicyT>::size() const{
    std::shared_lock lock(pimpl_ -> mutex_);
    return pimpl_ -> data_.size();
}

} // namespace tiny_kv