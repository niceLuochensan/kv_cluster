#include "hash_ring.hpp"

// MurmurHash3's fmix32. Without a finalizer, two ids differing only in the low
// bits ("server#0", "server#1") land on nearly identical positions, and all the
// vnodes collapse into a handful of clusters.
std::uint32_t kv::consistent_hash::mix(std::uint32_t id) noexcept {
    id ^= id >> 16;
    id *= 0x85ebca6bu;
    id ^= id >> 13;
    id *= 0xc2b2ae35u;
    id ^= id >> 16;
    return id;
}

// FNV-1a. The cast to unsigned char keeps bytes >= 0x80 from being sign-extended
// into garbage before the xor.
std::uint32_t kv::consistent_hash::fnv1a(std::string_view server_name) noexcept {
    std::uint32_t h = 0x811c9dc5u;
    for (unsigned char c : server_name) {
        h ^= c;
        h *= 0x01000193u;
    }
    return h;
}

// Position of the i-th vnode of a server. mix(id) is what makes different
// vnodes of the same server spread out: fnv1a(name) alone would give all of
// them the same value.
std::uint32_t kv::consistent_hash::hash(std::string_view server_name, std::uint32_t id) noexcept {
    return mix(fnv1a(server_name) ^ mix(id));
}

// Same hash family, different domain: the salt guarantees a key can never
// coincide with a vnode position by construction. Changing KeySalt remaps every
// key in the cluster, and all nodes would still agree, so nothing would report
// an error -- treat it as frozen.
std::uint32_t kv::consistent_hash::hash_key(std::string_view key) noexcept {
    return mix(fnv1a(key) ^ KeySalt);
}

// Precondition: mtx_ is held exclusively. add_node() and delete_node() are the
// only callers, and both lock first; calling delete_node() from inside add_node()
// would re-lock a non-recursive mutex and deadlock on itself.
bool kv::consistent_hash::remove_locked(const std::string& server_name) {
    auto it = v_node_.find(server_name);
    if (it == v_node_.end()) return false;

    const auto& meta = it->second;
    for (std::uint32_t pos : meta.positions) {
        auto rit = ring_.find(pos);
        // A position lost to a tie-break collision belongs to someone else:
        // checking the owner keeps us from erasing a point we do not own.
        if (rit != ring_.end() && rit->second == server_name) {
            ring_.erase(rit);
        }
    }

    // The entry goes too, or the reverse index would keep claiming positions
    // that are no longer in the ring.
    v_node_.erase(it);
    return true;
}

void kv::consistent_hash::add_node(const std::string& server_name, std::uint32_t v_num) {
    if (v_num == 0) return;
    // Clamp: a bad config (or a stray 1e9) would otherwise allocate until the
    // process dies.
    if (v_num > MaxVNodes) v_num = MaxVNodes;

    // Exclusive: a reader must never observe a half-built ring.
    std::unique_lock<std::shared_mutex> lk(mtx_);

    // Rebuild rather than append, so adding the same server twice is a no-op.
    remove_locked(server_name);

    auto& meta = v_node_[server_name];

    for (std::uint32_t i = 0; i < v_num; ++i) {
        const std::uint32_t pos = hash(server_name, i);

        auto it = ring_.find(pos);
        if (it == ring_.end()) {
            // Free position: take it.
            ring_.emplace_hint(it, pos, server_name);
        } else if (it->second == server_name) {
            // Same server, two vnodes hashed alike: it is already ours, there
            // is nobody to take the position from.
            continue;
        } else if (server_name < it->second) {
            // Tie-break by name, not by who wrote first: every server has to
            // pick the same winner regardless of the order it added nodes.
            continue;
        } else {
            // Now we own pos. Drop it from the previous owner's set as well,
            // otherwise its reverse index keeps claiming a position it lost.
            if (auto old = v_node_.find(it->second); old != v_node_.end()) {
                old->second.positions.erase(pos);
            }
            it->second = server_name;
        }

        // Reachable only when the position was free or just taken over, i.e.
        // exactly when this server really owns pos now.
        meta.positions.insert(pos);
    }

    // Every position was lost to collisions: an entry with no positions would
    // make node_count() report a server that owns nothing on the ring.
    if (meta.positions.empty()) {
        v_node_.erase(server_name);
    }
}

bool kv::consistent_hash::delete_node(const std::string& server_name) {
    std::unique_lock<std::shared_mutex> lk(mtx_);
    return remove_locked(server_name);
}

std::optional<std::string> kv::consistent_hash::route(std::string_view key) const {
    std::shared_lock<std::shared_mutex> lk(mtx_);

    // nullopt here is not a failure to report but the honest answer: with no
    // nodes there is no owner, and the caller decides what that means.
    if (ring_.empty()) return std::nullopt;

    auto it = ring_.lower_bound(hash_key(key));
    // Nothing >= the key: the ring is circular, so wrap to its first position.
    if (it == ring_.end()) it = ring_.begin();

    return it->second;
}

std::vector<kv::point> kv::consistent_hash::dump() const {
    std::shared_lock<std::shared_mutex> lk(mtx_);
    // A copy, in position order, taken under the lock. Returning a reference
    // into ring_ would dangle the moment the lock is released.
    return std::vector<point>(ring_.begin(), ring_.end());
}

std::size_t kv::consistent_hash::node_count() const {
    std::shared_lock<std::shared_mutex> lk(mtx_);
    return v_node_.size();
}

std::size_t kv::consistent_hash::ring_size() const {
    std::shared_lock<std::shared_mutex> lk(mtx_);
    return ring_.size();
}

void kv::consistent_hash::clear() {
    std::unique_lock<std::shared_mutex> lk(mtx_);
    // Both containers clear in one critical section, so no reader can observe
    // a state where one is empty and the other is not.
    ring_.clear();
    v_node_.clear();
}