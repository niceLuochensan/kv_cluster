#include "shard_lock.hpp"

#include <stdexcept>
#include <format>

namespace {
    constexpr std::size_t kMaxShards = 4096;

    std::size_t checked_count(std::size_t n) {
        if (n == 0 || (n & (n - 1)) != 0)
            throw std::invalid_argument("shard_count must be a power of two");
        if (n > kMaxShards)
            throw std::invalid_argument("shard_count exceeds 4096");   // ← 8192 走这条
        return n;
    }

}   //namespace

kv::shard_lock::shard_lock (std::size_t n): shards_(checked_count(n)){}

std::size_t kv::shard_lock::shard_of (std::string_view key) const noexcept {
    return std::hash<std::string_view>{}(key) & (shards_.size() - 1);
}

std::mutex& kv::shard_lock::mutex_at(std::size_t index) const {
    return shards_.at(index).mtx;
}

std::size_t kv::shard_lock::shard_count() const noexcept {
    return shards_.size();
}