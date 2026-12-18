#include "config.hpp"
#include "hash_ring.hpp"

#include <cstdio>
#include <string>

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: %s <conf>\n", argv[0]);
        return 2;
    }

    kv::cluster_config cc;
    std::string err;
    if (!cc.load_config(argv[1], &err)) {
        std::fprintf(stderr, "%s\n", err.c_str());
        return 1;
    }

    kv::consistent_hash ch;
    cc.build_ring(ch);

    std::fprintf(stdout, "[config] nodes=%zu points=%zu\n", ch.node_count(), ch.ring_size());
    return 0;
}