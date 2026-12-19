#include "router.hpp"
#include "test_check.hpp"

#include <string>
#include <cstdio>

int main(int argc, char** argv) {
    kv::cluster_config cfg;
    if (argc != 2) {
        std::fprintf(stderr, "usage: %s <conf>\n", argv[0]);
        return 2;
    }

    cfg.load_config(argv[1]);

    {// test 1: route's result as same as hash_ring's route
        kv::consistent_hash ch;
        cfg.build_ring(ch);
        
        
    }
}