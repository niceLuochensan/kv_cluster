#ifndef SHARD_LOCK_HPP
#define SHARD_LOCK_HPP

#include <cstdint>
#include <mutex>
#include <shared_mutex>
#include <vector>
#include <string_view>

namespace kv
{
    class shard_lock {
    public:
//      If n is not a power of 2, throws invalid argument.
        explicit shard_lock(std::size_t n = 16);

//      The lock set is non-copyable and non-movable: copying yields a separate lock 
//      (equivalent to no lock), while moving leaves the source as an empty set, 
//      whose 'shard_of' will underflow and cause out-of-bounds access.
        shard_lock(const shard_lock&) = delete;
        shard_lock& operator=(const shard_lock&) = delete;
        shard_lock(shard_lock&&) = delete;
        shard_lock& operator=(shard_lock&&) = delete;

        std::mutex& mutex_at(std::size_t index) const;

        std::size_t shard_of(std::string_view key) const noexcept;

        std::size_t shard_count() const noexcept;

    private:

//      Alignas(64) makes the mutex in diffirent lines,
//      she prevents false sharing
        struct alignas(64) Shard {std::mutex mtx;};
        mutable std::vector<Shard> shards_;
    };
} // namespace kv



#endif //SHARD_LOCK_HPP