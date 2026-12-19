#include "router.hpp"
#include "test_check.hpp"
#include "config.hpp"
#include "hash_ring.hpp"

#include <string>
#include <cstdio>
#include <vector>
#include <random>
#include <cstdint>
#include <map>
#include <cinttypes>

namespace {
    constexpr std::uint32_t keys_counts = 100000;
}

int main(int argc, char** argv) {
    kv::cluster_config cfg;
    if (argc != 2) {
        std::fprintf(stderr, "usage: %s <conf>\n", argv[0]);
        return 2;
    }

    cfg.load_config(argv[1]);

    //  if empty
    if(cfg.empty()) {
        std::fprintf(stderr, "the conf is empty\n");
        return 1;
    }

    kv::router r(cfg);

    {// test 1: route's result as same as hash_ring's route
        kv::consistent_hash ch;
        cfg.build_ring(ch);
        
        const std::vector<std::string> keys = {
            "key-1", "key-2", "user:1001", "user1002", "apple"
        };
        
        for(const auto& key : keys) {
            auto expected_name = ch.route(key);
            TEST_CHECK(expected_name.has_value());
            if(!expected_name) {
                continue;
            }
            auto expected_node = cfg.find_node(*expected_name);
            TEST_CHECK(expected_node != nullptr);
            auto actual_node = r.route(key);
            TEST_CHECK(actual_node != nullptr);
            TEST_CHECK(actual_node->server_name_ == expected_node->server_name_);
            TEST_CHECK(actual_node->addr_ == expected_node->addr_);
            TEST_CHECK(actual_node->v_nodes_ == expected_node->v_nodes_);
        }
    }
    {// test 2: route same with a same key
        auto a = r.route("key-1");
        auto b = r.route("key-1");
        TEST_CHECK(a != nullptr);
        TEST_CHECK(b != nullptr);
        if(a && b) {
            TEST_CHECK(a->server_name_ == b->server_name_);
            TEST_CHECK(a->addr_ == b->addr_);
        }
    }
    {// test 3: multi-key examination
        std::map<std::string, std::uint32_t> hits;
        std::mt19937 rng{42};
        std::uniform_int_distribution<std::uint32_t> dist;
        std::uint32_t cnt{};

        for(std::uint32_t i = 0 ; i < keys_counts ; ++i) {
            std::string key = "key-" + std::to_string(dist(rng));
            auto node = r.route(key);
            TEST_CHECK(node != nullptr);
            if(node) {
                ++hits[node->server_name_];
            }
        }

        for (const auto& [name, count] : hits) {
            std::fprintf(stdout, "node=%12s: hits=%8" PRIu32 "\n", name.c_str(), count);
            cnt += count;
        }

        std::fprintf(stdout, "total = %" PRIu32 "\n", cnt);
        TEST_CHECK(hits.size() == cfg.count());
    }

    return test::summary();
}