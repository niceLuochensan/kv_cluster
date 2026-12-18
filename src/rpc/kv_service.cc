#include "kv_service.hpp"
#include "kv_store.hpp"

#include <brpc/closure_guard.h>

void kv::KvServiceImpl::Set(google::protobuf::RpcController*, const SetRequest* req,
                            SetResponse* res, google::protobuf::Closure* done) {
    brpc::ClosureGuard done_guard(done);
    store_.set(req->key(), req->data());
    res->set_success(true);
}

void kv::KvServiceImpl::Get(google::protobuf::RpcController*, const GetRequest* req,
                            GetResponse* res, google::protobuf::Closure* done) {
    brpc::ClosureGuard done_guard(done);
    
    auto v = store_.get(req->key());
    if(v) {
        res->set_found(true);
        res->set_data(v->data);
        res->set_version(v->version);
    }else {
        res->set_found(false);
    }
}

void kv::KvServiceImpl::Del(google::protobuf::RpcController*, const DelRequest* req,
                            DelResponse* res, google::protobuf::Closure* done) {
    brpc::ClosureGuard done_guard(done);
    res->set_deleted(store_.del(req->key()));
}