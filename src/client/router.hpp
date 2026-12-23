#ifndef ROUTER_HPP
#define ROUTER_HPP

#include "hash_ring.hpp"
#include "config.hpp"

#include <string_view>

namespace kv
{
    class router {
    public:
        explicit router(const cluster_config& cfg);

        router(const router&) = delete;
        router operator=(const router&) = delete;
        router(router&&) = delete;
        router operator=(router&&) = delete;

        const node_config* route (std::string_view key) const;

    private:
        cluster_config cfg_;
        consistent_hash ch_;

    };
} // namespace kv

#endif // ROUTER_HPP