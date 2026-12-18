#include "kv_store.hpp"

#include <string>
#include <mutex>

kv::kv_store::kv_store(std::size_t n) : sl_(n), maps_(n) {}

void kv::kv_store::set(const std::string& key, const std::string& data) {
    std::size_t shrd_idx = sl_.shard_of(key);

    std::unique_lock<std::mutex> lock(sl_.mutex_at(shrd_idx));

    auto [store_place, inserted] = maps_[shrd_idx].try_emplace(key);
    if (inserted) ++store_counter_;

    store_place->second.data = data;
    ++store_place->second.version;
}

std::optional<kv::Value> kv::kv_store::get(std::string_view key) const {
    std::size_t shrd_idx = sl_.shard_of(key);

    std::unique_lock<std::mutex> lock(sl_.mutex_at(shrd_idx));

    auto it = maps_[shrd_idx].find(key);
    if(it != maps_[shrd_idx].end()) {
        return it->second;
    }else   return std::nullopt;
}

bool kv::kv_store::del(std::string_view key) {
    std::size_t shrd_idx = sl_.shard_of(key);

    std::unique_lock<std::mutex> lock(sl_.mutex_at(shrd_idx));

    auto it = maps_[shrd_idx].find(key);
    if(it != maps_[shrd_idx].end()) {
        maps_[shrd_idx].erase(it);
        --store_counter_;
        return true;
    }else   return false;
}

std::uint32_t kv::kv_store::size() const {
    return store_counter_.load(std::memory_order_relaxed);
}

//  Consistent snapshot: acquire every shard, rather than sweeping one shard
//  at a time. A sweep can read shard 3 after a delete and shard 7 before the
//  matching insert, so a key that existed the whole time is missing from the
//  snapshot — and missing from the migration.
//
//  all_lock is private, so this is the only way to acquire all shards at once.
kv::store_val kv::kv_store::export_all() const {
    const all_lock guard(sl_);

    kv::store_val result;
    result.reserve(store_counter_.load(std::memory_order_relaxed));
    for(const auto& map : maps_) {
        for(const auto& [key, value] : map) {
            result.emplace_back(key, value);
        }
    }
    return result;
}

bool kv::kv_store::delete_all(){
    const all_lock guard(sl_);
    if(store_counter_.load(std::memory_order_relaxed) == 0) return false;
    for(auto& map : maps_) {
        map.clear();
    }
    store_counter_.store(0, std::memory_order_relaxed);
    return true;
}

bool kv::kv_store::merge_if_newer(std::string_view key, const Value& v) {
    std::size_t shrd_idx = sl_.shard_of(key);

    std::unique_lock<std::mutex> lock(sl_.mutex_at(shrd_idx));

    auto it = maps_[shrd_idx].find(key);
    if (it == maps_[shrd_idx].end()) {
//      Only pay for the string allocation when the key is actually new.
        maps_[shrd_idx].emplace(std::string(key), v);
        ++store_counter_;
        return true;
    }
    if (it->second.version < v.version) {
        it->second = v;
        return true;
    }
    return false;
}

