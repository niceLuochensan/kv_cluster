#ifndef KV_SERVICE_HPP
#define KV_SERVICE_HPP

#include "kv.pb.h"
#include "kv_store.hpp"

namespace kv {
    class KvServiceImpl final : public KvService {
    public:
        explicit KvServiceImpl(kv::kv_store& store) : store_(store) {}

        KvServiceImpl(const KvServiceImpl&) = delete;
        KvServiceImpl operator=(const KvServiceImpl&) = delete;
        KvServiceImpl(KvServiceImpl&&) = delete;
        KvServiceImpl operator=(KvServiceImpl&&) = delete;

        void Set(google::protobuf::RpcController* controller, const SetRequest* req,
                 SetResponse* res, google::protobuf::Closure* done) override;

        void Get(google::protobuf::RpcController* controller, const GetRequest* req,
                 GetResponse* res, google::protobuf::Closure* done) override;

        void Del(google::protobuf::RpcController* controller, const DelRequest* req,
                 DelResponse* res, google::protobuf::Closure* done) override;

    private:
        kv::kv_store& store_;
    };
}


#endif // KV_SERVICE_HPP