#include "router.hpp"

#include <optional>

kv::router::router(const cluster_config& cfg): cfg_(cfg) {
    cfg_.build_ring(ch_);
}

const kv::node_config* kv::router::route(std::string_view key) const{
    auto node = ch_.route(key);
    if(node == std::nullopt) {
        return nullptr;
    }
    return cfg_.find_node(node.value());
}