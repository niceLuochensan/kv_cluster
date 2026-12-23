#ifndef KV_CLIENT_HPP
#define KV_CLIENT_HPP

#include "router.hpp"
#include "brpc/channel.h"

#include <unordered_map>
#include <memory>
#include <string_view>
#include <string>
#include <cstdint>
#include <shared_mutex>

namespace kv
{
    class client {
        std::shared_mutex mtx;
        kv::router router_;

//      node->addr_ -----> Channel
        std::unordered_map<std::string, std::unique_ptr<brpc::Channel>> channels_;

        brpc::Channel* get_channel(const std::string& addr);

    public:
        explicit client(const cluster_config& cfg);

        client(const client&) = delete;
        client operator=(const client&) = delete;
        client(client&&) = delete;
        client operator=(client&&) = delete;

        bool set(const std::string& key, const std::string& data);
        bool get(const std::string& key, std::string& data, std::uint64_t* version = nullptr);
        bool del(const std::string& key);
    };
} // namespace kv


#endif  // KV_CLIENT_HPP