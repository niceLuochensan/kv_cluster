#ifndef KV_HASH_RING_HPP
#define KV_HASH_RING_HPP

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

// Consistent hash ring: maps a key to the server owning the clockwise 
// successor position. Every server must build an identical ring from the same
// node list, so all hashing here is deterministic and insertion-order agnostic.
namespace kv {
    using point = std::pair<std::uint32_t, std::string>;

    class consistent_hash {
    public:
        // Upper bound on vnodes per server. Without it a bad config (or a stray
        // 1e9) would allocate until the process dies; inputs are clamped to this.
        static constexpr std::uint32_t MaxVNodes = 1 << 20;

        // Domain separator for key hashing. Must never change: a different value
        // remaps every key in the cluster while all nodes still agree, so nothing
        // would report an error.
        static constexpr std::uint32_t KeySalt = 0x12345679u;

    private:
        // Positions owned by one server, kept in sync with ring_ inside the same
        // critical section. This reverse index is what keeps delete O(vnodes)
        // instead of a full ring scan.
        struct node_meta {
            std::unordered_set<std::uint32_t> positions;
        };

        std::map<std::uint32_t, std::string> ring_;  // position -> owner; ordered, since
                                                // route() needs lower_bound
        mutable std::shared_mutex mtx_;         // shared for reads, exclusive for writes
        std::unordered_map<std::string, node_meta> v_node_;  // server -> its positions

        // Building blocks of the position hash. mix() is murmur3's fmix32: without
        // it, adjacent ids ("server#0", "server#1") land on adjacent positions and
        // the vnodes collapse into a handful of clusters.
        static std::uint32_t mix(std::uint32_t hashed) noexcept;
        static std::uint32_t fnv1a(std::string_view server_name) noexcept;
        static std::uint32_t hash(std::string_view server_name, std::uint32_t id) noexcept;
        // Salted so a key can never coincide with an id-based hash by construction.
        static std::uint32_t hash_key(std::string_view key) noexcept;

        // Caller must already hold mtx_ exclusively; it is not recursive, so
        // re-locking from here would deadlock on itself.
        bool remove_locked(const std::string& server_name);

    public:

        consistent_hash() = default;
        // Copying would fork the ring; the mutex is not copyable either.
        consistent_hash(const consistent_hash&) = delete;
        consistent_hash& operator=(const consistent_hash&) = delete;
        consistent_hash(consistent_hash&&) = delete;
        consistent_hash& operator=(consistent_hash&&) = delete;

        // Idempotent: re-adding a server rebuilds its vnodes instead of appending a
        // second set. v_num is clamped to [1, MaxVNodes].
        void add_node(const std::string& server_name, std::uint32_t v_num = 256);

        // Returns false if the server was not on the ring.
        bool delete_node(const std::string& server_name);

        // Clockwise successor of key; nullopt only when the ring is empty.
        std::optional<std::string> route(std::string_view key) const;

        // Snapshot in position order. Must be a value, not a reference: anything
        // pointing into ring_ dies once the lock is released.
        std::vector<point> dump() const;

        size_t node_count() const;  // servers currently on the ring
        size_t ring_size() const;   // total positions, <= node_count * vnodes
        void clear();
    };
}   //namespace kv

#endif  // KV_HASH_RING_HPP