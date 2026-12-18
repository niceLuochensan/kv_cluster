#include "brpc/channel.h"
#include "brpc/controller.h"
#include "kv.pb.h"
#include "test_check.hpp"

#include <string>
#include <cstdio>

namespace {
    constexpr std::string default_addr_and_host = "127.0.0.1:8000";
}

int main(int argc, char** argv) {
    std::string addr = default_addr_and_host;
    if (argc > 2) {
        std::fprintf(stderr, "usage: %s [addr]\n", argv[0]);
        return 2;
    }
    if (argc == 2) {
        addr = argv[1];
    }

    brpc::Channel channel;
    if(channel.Init(addr.c_str(), nullptr) != 0) {
        std::fprintf(stderr, "init failed\n");
        return 1;
    }

    kv::KvService_Stub stub(&channel);

    {// first case: set
        brpc::Controller ctrller;
        kv::SetRequest req;
        kv::SetResponse res;

        req.set_key("key-1");
        req.set_data("data-1");

        ctrller.set_timeout_ms(1000);

        stub.Set(&ctrller, &req, &res, nullptr);

        if (ctrller.Failed()) {
            std::fprintf(stderr, "Set failed: %s\n", ctrller.ErrorText().c_str());
            return 1;
        }

        TEST_CHECK(res.success());
    }
    {// second case: get the key
        brpc::Controller ctrller;
        kv::GetRequest req;
        kv::GetResponse res;

        req.set_key("key-1");

        ctrller.set_timeout_ms(1000);

        stub.Get(&ctrller, &req, &res, nullptr);

        if (ctrller.Failed()) {
            std::fprintf(stderr, "Get failed: %s\n", ctrller.ErrorText().c_str());
            return 1;
        }

        TEST_CHECK(res.found());
        TEST_CHECK(res.data() == "data-1");
    }
    {// third case: get non-existent key
        brpc::Controller ctrller;
        kv::GetRequest req;
        kv::GetResponse res;

        req.set_key("non-existent-key");

        ctrller.set_timeout_ms(1000);

        stub.Get(&ctrller, &req, &res, nullptr);

        if (ctrller.Failed()) {
            std::fprintf(stderr, "Get failed: %s\n", ctrller.ErrorText().c_str());
            return 1;
        }

        TEST_CHECK(!res.found());
    }
    {// 4th case: del existent key
        brpc::Controller ctrller;
        kv::DelRequest req;
        kv::DelResponse res;

        req.set_key("key-1");

        ctrller.set_timeout_ms(1000);

        stub.Del(&ctrller, &req, &res, nullptr);

        if (ctrller.Failed()) {
            std::fprintf(stderr, "Del failed: %s\n", ctrller.ErrorText().c_str());
            return 1;
        }

        TEST_CHECK(res.deleted());
    }
    {// 5th case: get deleted key
        brpc::Controller ctrller;
        kv::GetRequest req;
        kv::GetResponse res;

        req.set_key("key-1");

        ctrller.set_timeout_ms(1000);

        stub.Get(&ctrller, &req, &res, nullptr);

        if (ctrller.Failed()) {
            std::fprintf(stderr, "Get failed: %s\n", ctrller.ErrorText().c_str());
            return 1;
        }

        TEST_CHECK(!res.found());
    }
    {// 6th case: deleted non-existent key
        brpc::Controller ctrller;
        kv::DelRequest req;
        kv::DelResponse res;

        req.set_key("non-existent-key");

        ctrller.set_timeout_ms(1000);

        stub.Del(&ctrller, &req, &res, nullptr);

        if (ctrller.Failed()) {
            std::fprintf(stderr, "Del failed: %s\n", ctrller.ErrorText().c_str());
            return 1;
        }

        TEST_CHECK(!res.deleted());
    }

    return test::summary();
}

