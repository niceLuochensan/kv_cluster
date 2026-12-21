#include "kv_client.hpp"
#include "test_check.hpp"

#include <string>
#include <string_view>
#include <cstdio>

namespace {
    constexpr std::string_view default_path = "./conf/cluster.conf";
}

int main(int argc, char** argv) {
    std::string path = std::string(default_path);
    if(argc == 2) {
        path = argv[1];
    }
    if(argc > 2) {
        std::fprintf(stderr, "config file's counts > 1\n");
        return 1;
    }

    kv::cluster_config cfg;
    std::string err;

    if(!cfg.load_config(path, &err)) {
        std::fprintf(stderr, "%s\n", err.c_str());
        return 1;
    }

    kv::client client(cfg);

    TEST_CHECK(client.set("key-1", "data-1"));
    std::string data1{};
    TEST_CHECK(!client.get("non-exist", data1));
    TEST_CHECK(client.get("key-1", data1));
    TEST_CHECK(data1 == "data-1");

    TEST_CHECK(client.del("key-1"));
    TEST_CHECK(!client.del("key-1"));

    return test::summary();
}