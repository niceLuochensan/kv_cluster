#include "kv_client.hpp"
#include "kv_service.hpp"

#include <cstdio>

kv::client::client(const cluster_config& cfg) : router_(cfg){}

brpc::Channel* kv::client::get_channel(const std::string& addr) {
    {
        std::shared_lock<std::shared_mutex> lock(mtx);

        auto it = channels_.find(addr);
        if(it != channels_.end()) {
            return it->second.get();
        }
    }
/*
    shard_lock to unique_lock has no lock
    at this time the channel may be written
    so we should get the cannel twice after get the unique lock
*/
    std::unique_lock<std::shared_mutex> lock(mtx);

    auto it = channels_.find(addr);
    if(it != channels_.end()) {
        return it->second.get();
    }

    auto channel = std::make_unique<brpc::Channel>();
    if(channel->Init(addr.c_str(), nullptr) != 0) {
        return nullptr;
    }

    auto* rew = channel.get();
    channels_.emplace(addr, std::move(channel));
    return rew;
}

/*
    What it will done after called the set function?
    client                                          server
      |                                                |
      v                 node                node       v
     set  --->  router  ---->   SetRequest  ---->  store.set  ---> ....
*/
bool kv::client::set(std::string_view key, std::string_view data) {

    auto* node_config = router_.route(key);
    if(node_config == nullptr)
        return false;
    auto& addr = node_config->addr_;
    auto channel = get_channel(addr);
    if(!channel) {
        return false;
    }
    brpc::Controller ctrl;
    kv::KvService_Stub stub(channel);
    kv::SetResponse res;
    kv::SetRequest req;

    req.set_key(key);
    req.set_data(data);

    ctrl.set_timeout_ms(1000);

    stub.Set(&ctrl, &req, &res, nullptr);
    
    return !ctrl.Failed() && res.success();
}

bool kv::client::get(std::string_view key, std::string& data, std::uint64_t* version) {
    auto* node_config = router_.route(key);
    if(node_config == nullptr)
        return false;
    auto& addr = node_config->addr_;
    auto channel = get_channel(addr);
    if(!channel)
        return false;
    brpc::Controller ctrl;
    kv::KvService_Stub stub(channel);
    kv::GetRequest req;
    kv::GetResponse res;

    req.set_key(key);

    ctrl.set_timeout_ms(1000);

    stub.Get(&ctrl, &req, &res, nullptr);

    if(ctrl.Failed() || !res.found())   return false;

    data = res.data();
    if(version != nullptr) {
        *version = res.version();
    }

    return true;
}

bool kv::client::del(std::string_view key) {
    auto* node_config = router_.route(key);
    if(node_config == nullptr)
        return false;
    auto& addr = node_config->addr_;
    auto channel = get_channel(addr);
    if(!channel)
        return false;
    brpc::Controller ctrl;
    kv::KvService_Stub stub(channel);
    kv::DelRequest req;
    kv::DelResponse res;

    req.set_key(key);

    ctrl.set_timeout_ms(1000);

    stub.Del(&ctrl, &req, &res, nullptr);

    if(ctrl.Failed())   return false;

    return res.deleted();
}