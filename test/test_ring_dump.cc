#include "hash_ring.hpp"

#include <random>
#include <optional>
#include <map>
#include <string>
#include <cstdio>
#include <vector>

//  This test cpp file only depend on hash_ring

int main() {
    std::mt19937 rng(42);
    std::uniform_int_distribution<std::uint32_t> dist;

    //Tester can modify the keys_size and vnde_size by
    const std::uint32_t keys_size = 100000;
    const std::uint32_t vnde_size = 64;

    kv::consistent_hash ch;
    
    {//测试1：
        ch.add_node("server-a", vnde_size);

        std::map<std::string, std::uint32_t> hits;
        std::size_t miss{};

        for(std::uint32_t i = 0 ; i < keys_size ; ++i) {
            auto k = std::string("key-") + std::to_string(dist(rng));
            if(auto node = ch.route(k)) ++hits[*node];
            else    ++miss;
        }

        //单节点测试
        if(miss != 0 || hits.size() != 1 || hits["server-a"] != keys_size) {
            fprintf(stderr, "Test1 : singal node countered all error\n");
            return 1;
        }
        ch.clear();
    }

    {//测试2：
        //重复add，得到的结果应该相同
        ch.add_node("server-a", vnde_size);
        auto temp_dump = ch.dump();
        ch.add_node("server-a", vnde_size);

        if(temp_dump != ch.dump()) {
            fprintf(stderr, "Test2 : repeat to add error\n");
            return 1;
        }
        ch.clear();
    }

    {//测试3：
        //删了重新添加，为了防止节点未清理干净
        ch.add_node("server-a", vnde_size);
        ch.add_node("server-b", vnde_size);
        auto temp_dump = ch.dump();
        ch.delete_node("server-a");
        ch.add_node("server-a", vnde_size);

        if(temp_dump != ch.dump()) {
            fprintf(stderr, "Test3 : deleted then add error\n");
            return 1;
        }
        ch.clear();
    }

    {//测试4：
        //删除了之后并未误伤其他节点
        ch.add_node("server-a", vnde_size);
        ch.add_node("server-b", vnde_size);
        ch.add_node("server-c", vnde_size);
        auto before = ch.dump();

        //删除操作
        ch.delete_node("server-b");
        auto after = ch.dump();

        //实质删除操作，期望删除之后的快照
        std::vector<kv::point> expected;
        for(const auto& p : before)
            if(p.second != "server-b")
                expected.emplace_back(p);
        
        if(expected != after) {
            fprintf(stderr, "Test4 : delete error\n");
            return 1;
        }

        ch.clear();
    }

    {//测试5：
        //边界测试：0 与 1 << 30
        constexpr std::uint32_t test_keys_cnt = 1 << 30;
        ch.add_node("server-a", 0);
        if(ch.node_count() != 0) {
            fprintf(stderr, "Test5 : v_num=0 should add nothing\n");
            return 1;
        }

        ch.add_node("server-a", test_keys_cnt);
        const std::size_t n = ch.ring_size();
        if(n > kv::consistent_hash::MaxVNodes || n < kv::consistent_hash::MaxVNodes / 2) {
            fprintf(stderr, "Test5 : clamp failed, got %zu\n", ch.ring_size());
            return 1;
        }
        ch.clear();
    }

    {//测试6：
        //归零测试
        for (int round = 0; round < 100; ++round) {
            ch.add_node("x" + std::to_string(round % 5), 64);
        }
        for (int round = 0; round < 100; ++round) {
            ch.delete_node("x" + std::to_string(round % 5));
        }
        if(!(ch.dump().empty() && ch.ring_size() == 0 && ch.node_count() == 0)) {
            fprintf(stderr, "Test6 : not back to zero\n");
            return 1;
        }
    }

    {//测试7：
        ch.clear();
        if(ch.route("NOTHING") != std::nullopt) {
            fprintf(stderr, "Test7 : route is useless\n");
            return 1;
        }
        ch.clear();
    }

    {//测试8：
        if(ch.delete_node("never-existed")) {
            fprintf(stderr, "Test8 : delete with nothing!\n");
            return 1;
        }
    }

    fprintf(stdout, "all passed!\n");

    return 0;
}