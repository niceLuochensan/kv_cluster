#include "hash_ring.hpp"
#include "parse.hpp"

#include <algorithm>
#include <cinttypes>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <map>
#include <random>
#include <set>
#include <string>
#include <string_view>
#include <vector>

int main(int argc, char** argv) {
    std::uint32_t vnodes = 64;
    std::uint32_t keys = 100000u;

    std::vector<std::string> nodes;
    std::set<std::string> node_set;

    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];

        if (arg.starts_with("--vnodes=")) {
            if (!parse::parse_u32(arg.substr(9), vnodes)) {
                std::fprintf(stderr, "invalid --vnodes value\n");
                return 2;
            }
        } else if (arg.starts_with("--keys=")) {
            if (!parse::parse_u32(arg.substr(7), keys)) {
                std::fprintf(stderr, "invalid --keys value\n");
                return 2;
            }
        } else if (arg.starts_with("-")) {
            std::fprintf(stderr, "unknown option: %.*s\n",
                         static_cast<int>(arg.size()), arg.data());
            return 2;
        } else {
            std::string name(arg);
            if (!node_set.insert(name).second) {
                std::fprintf(stderr, "duplicate node: %s\n", name.c_str());
                return 2;
            }
            nodes.push_back(name);
        }
    }

    if (nodes.empty()) {
        std::fprintf(stderr, "no nodes provided\n");
        return 2;
    }

    if (vnodes == 0 || vnodes > kv::consistent_hash::MaxVNodes) {
        std::fprintf(stderr, "vnode count must be in [1, %u]\n",
                     static_cast<unsigned>(kv::consistent_hash::MaxVNodes));
        return 2;
    }

    if (keys == 0) {
        std::fprintf(stderr, "keys must be greater than 0\n");
        return 2;
    }

    kv::consistent_hash ring;
    for (const auto& node : nodes) {
        ring.add_node(node, vnodes);
    }

    struct node_stat {
        std::uint64_t arc = 0;
        std::uint32_t points = 0;
    };

    std::map<std::string, node_stat> stats;
    for (const auto& node : nodes) {
        stats[node];
    }

    auto points = ring.dump();
    if (points.empty()) {
        std::fprintf(stderr, "ring is empty\n");
        return 1;
    }

    for (auto it = points.begin(); it != points.end(); ++it) {
        auto next = std::next(it);
        const auto& owner =
            (next == points.end() ? points.begin() : next)->second;
        auto& stat = stats[owner];

        if (next == points.end()) {
            stat.arc += (1ULL << 32) - it->first + points.begin()->first;
        } else {
            stat.arc += next->first - it->first;
        }
        ++stat.points;
    }

    std::map<std::string, std::uint32_t> hits;
    std::mt19937 rng(42);
    std::uniform_int_distribution<std::uint32_t> dist;

    for (std::uint32_t i = 0; i < keys; ++i) {
        std::string key = "key-" + std::to_string(dist(rng));
        auto node = ring.route(key);
        if (!node) {
            std::fprintf(stderr, "route failed\n");
            return 1;
        }
        ++hits[*node];
    }

    double total_arc = 0.0;
    double total_key = 0.0;
    double max_percent = 0.0;

    std::printf("%-12s | %9s | %10s | %10s | %10s |\n", "node", "points", "arc%", "key%", "diff");

    for (const auto& [name, stat] : stats) {
        double arc_percent = static_cast<double>(stat.arc) * 100.0 / 4294967296.0;

        auto hit_it = hits.find(name);
        double key_percent =
            hit_it == hits.end() ? 0.0 : static_cast<double>(hit_it->second) * 100.0 
            / static_cast<double>(keys);

        std::printf("%-12s | %9" PRIu32 " | %10.2f | %10.2f | %10.2f |\n",
                    name.c_str(), stat.points, arc_percent, key_percent, 
                    arc_percent - key_percent);

        total_arc += arc_percent;
        total_key += key_percent;
        max_percent = std::max(max_percent, arc_percent);
    }

    std::printf("\ntotal_arc = %.2f\n", total_arc);
    std::printf("total_key = %.2f\n", total_key);
    std::printf("skew = %.3f\n",
                max_percent / (100.0 / static_cast<double>(nodes.size())));

    return 0;
}