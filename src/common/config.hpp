#ifndef CONFIG_HPP
#define CONFIG_HPP

#include "hash_ring.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// Cluster topology: parse conf text into ClusterConfig,
// then materialize it into a consistent_hash ring.
// Both live here so every entry point builds the ring identically.


namespace kv {

constexpr std::uint32_t DEFAULT_V_NODES_CNT = 64;

struct node_config {
    std::string server_name_{};
    std::string addr_{};
    std::uint32_t v_nodes_{};
};

struct cluster_config {

    //  Caller should use path instead of using conf,
    //  so that it is flexible to put config in
    /*  default path named cluster.config 
        [vnodes]
        default_nodes_size = default

        [nodes]
        nodes_name_1    addr_and_host
        ...
        nodes_name_n    addr_and_host
    */
    bool load_config(const std::string& path, std::string* err = nullptr);

    void build_ring(kv::consistent_hash& ch) const;

    const node_config* find_node(std::string_view server_name) const;

    bool empty() const;

    std::size_t count() const noexcept;
private:
    //  Caller should know that the default_vnodes only can change in function
    //  load_config, and if not declared the default the default-default has
    //  been declared on DEFAULT_V_NODES_CNT!
    std::vector<node_config> nodes_{};
    std::uint32_t default_vnodes_ = DEFAULT_V_NODES_CNT;
};

}  // namespace kv

#endif  // CONFIG_HPP