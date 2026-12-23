#include "workload.hpp"
#include "config.hpp"
#include "parse.hpp"
#include "kv_client.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <cstdio>
#include <thread>
#include <chrono>
#include <string_view>
#include <bitset>
#include <latch>
#include <cinttypes>
#include <vector>

namespace {
//  if caller wanna use the default path
//  caller should declare it in `~/kvcluser`
    const std::string default_path = "./conf/cluster.conf";

    std::uint32_t default_threads_count = 4;
    std::uint32_t default_key_count = 100000;
    std::uint32_t default_max_size = 64;

    std::uint32_t default_ops_per_thread = 10000;
    std::uint32_t default_seed = 42;
    std::uint32_t default_odds_set = 20;
    std::uint32_t default_odds_get = 70;
    std::uint32_t default_odds_del = 10;

    struct config_thrds {
        std::string path = default_path;

        std::uint32_t threads_count = default_threads_count;
        std::uint32_t key_count = default_key_count;
        std::uint32_t max_size = default_max_size;

        std::uint32_t ops_per_thread = default_ops_per_thread;
        std::uint32_t seed = default_seed;
        std::uint32_t odds_set = default_odds_set;
        std::uint32_t odds_get = default_odds_get;
        std::uint32_t odds_del = default_odds_del;
    };

    struct thread_total {
        std::uint64_t total = 0;
        std::uint64_t success = 0;
        std::uint64_t failed = 0;
    };
   
}

namespace {
//  the enum followed by config_thrds
    enum states {
        _path, _thrd, _kcnt, _size, _opst, _seed, _odds, _oddg, _oddd, _wait,
    };

    bool loading(int& argc, char** argv, config_thrds& cfg) {
        states sts = states::_wait;
        std::bitset<9> used;

        for(int i = 1 ; i < argc ; ++i) {
            std::string v = argv[i];
            switch (sts)
            {
            case _wait:
                if(v == "--conf=") sts = states::_path;
                else if(v == "--threads=") sts = states::_thrd;
                else if(v == "--keys=") sts = states::_kcnt;
                else if(v == "--max-size=") sts = states::_size;
                else if(v == "--ops=") sts = states::_opst;
                else if(v == "--seed=") sts = states::_seed;
                else if(v == "--odds-set=") sts = states::_odds;
                else if(v == "--odds-get=") sts = states::_oddg;
                else if(v == "--odds-del=") sts = states::_oddd;
                else {
                    std::fprintf(stderr, "unknown option: %s\n", v.c_str());
                    return false;
                }
                break;
            case _path:
                if(used.test(0)) {
                    std::fprintf(stderr, "option --conf= has been used\n");
                    return false;
                }
                used.set(0);
                cfg.path = v;
                sts = states::_wait;
                break;
            case _thrd:
                if(used.test(1)) {
                    std::fprintf(stderr, "option --threads= has been used\n");
                    return false;
                }
                used.set(1);
                if(!parse::parse_u32(v, cfg.threads_count)) {
                    std::fprintf(stderr, "illigal value of threads_count\n");
                    return false;
                }
                sts = states::_wait;
                break;
            case _kcnt:
                if(used.test(2)) {
                    std::fprintf(stderr, "option --keys= has been used\n");
                    return false;
                }
                used.set(2);
                if(!parse::parse_u32(v, cfg.key_count)){
                    std::fprintf(stderr, "illigal value of key_count\n");
                    return false;
                }
                sts = states::_wait;
                break;
            case _size:
                if(used.test(3)) {
                    std::fprintf(stderr, "option --max-size= has been used\n");
                    return false;
                }
                used.set(3);
                if(!parse::parse_u32(v, cfg.max_size)) {
                    std::fprintf(stderr, "illigal value of max_size\n");
                    return false;
                }
                sts = states::_wait;
                break;
            case _opst:
                if(used.test(4)) {
                    std::fprintf(stderr, "option --ops= has been used\n");
                    return false;
                }
                used.set(4);
                if(!parse::parse_u32(v, cfg.ops_per_thread)) {
                    std::fprintf(stderr, "illigal value of ops\n");
                    return false;
                }
                sts = states::_wait;
                break;
            case _seed:
                if(used.test(5)) {
                    std::fprintf(stderr, "option --seed= has been used\n");
                    return false;
                }
                used.set(5);
                if(!parse::parse_u32(v, cfg.seed)) {
                    std::fprintf(stderr, "illigal value of seed\n");
                    return false;
                }
                sts = states::_wait;
                break;
            case _odds:
                if(used.test(6)) {
                    std::fprintf(stderr, "option --odds-set= has been used\n");
                    return false;
                }
                used.set(6);
                if(!parse::parse_u32(v, cfg.odds_set)) {
                    std::fprintf(stderr, "illigal value of odds_set\n");
                    return false;
                }
                sts = states::_wait;
                break;
            case _oddg:
                if(used.test(7)) {
                    std::fprintf(stderr, "option --odds-get= has been used\n");
                    return false;
                }
                used.set(7);
                if(!parse::parse_u32(v, cfg.odds_get)) {
                    std::fprintf(stderr, "illigal value of odds_get\n");
                    return false;
                }
                sts = states::_wait;
                break;
            case _oddd:
                if(used.test(8)) {
                    std::fprintf(stderr, "option --odds-del= has been used\n");
                    return false;
                }
                used.set(8);
                if(!parse::parse_u32(v, cfg.odds_del)) {
                    std::fprintf(stderr, "illigal value of odds_del\n");
                    return false;
                }
                sts = states::_wait;
                break;

            default:
                break;
            }
        }

        if(sts != states::_wait) {
            std::fprintf(stderr, "miss option value\n");
            return false;
        }
        return true;
    }

}

int main(int argc, char** argv) {
    config_thrds cfg_t;
    if(!loading(argc, argv, cfg_t)){
        std::fprintf(stderr, "loading error\n");
        return 1;
    }

    if(cfg_t.threads_count == 0 || cfg_t.key_count == 0 || cfg_t.max_size == 0 ||
    cfg_t.ops_per_thread == 0) {
        std::fprintf(stderr, "invalid bench config\n");
        return 1;
    }

    std::uint64_t odds_sum = static_cast<std::uint64_t>(cfg_t.odds_set) +
        static_cast<std::uint64_t>(cfg_t.odds_get) + static_cast<std::uint64_t>(cfg_t.odds_del);

    if(odds_sum != 100) {
        std::fprintf(stderr, "odds sum must be 100\n");
        return 1;
    }

    kv::cluster_config cfg;
    std::string err{};
    if(!cfg.load_config(cfg_t.path, &err)) {
        std::fprintf(stderr, "%s\n", err.c_str());
        return 1;
    }

    std::vector<thread_total> stats(cfg_t.threads_count);
    std::vector<std::thread> workers;
    workers.reserve(cfg_t.threads_count);

    std::latch ready(cfg_t.threads_count);
    std::latch go(1);
    std::latch done(cfg_t.threads_count);

    for(std::uint32_t i = 0 ; i < cfg_t.threads_count ; ++i) {
        workers.emplace_back([&, i]{
            
            kv::client clnt(cfg);

            kv::bench::work_load workload(
                cfg_t.seed + i,
                cfg_t.odds_set,
                cfg_t.odds_get,
                cfg_t.odds_del,
                cfg_t.max_size,
                cfg_t.key_count
            );

            ready.count_down();
            go.wait();

            auto& local = stats[i];

            for(std::uint32_t j = 0 ; j < cfg_t.ops_per_thread ; ++j) {
                auto op = workload.next();
                auto ok = kv::bench::run(clnt, op);

                ++local.total;
                if(ok) {
                    ++local.success;
                }else {
                    ++local.failed;
                }
            }

            done.count_down();
        });
    }

    ready.wait();

    auto start = std::chrono::steady_clock::now();

    go.count_down();

    done.wait();

    auto end = std::chrono::steady_clock::now();

    for(auto& worker : workers) {
        worker.join();
    }

    auto seconds = std::chrono::duration<double>(end - start).count();

    thread_total all;
    for(uint32_t i = 0 ; i < cfg_t.threads_count ; ++i) {
        all.total += stats[i].total;
        all.success += stats[i].success;
        all.failed += stats[i].failed;
    }

    double qps = static_cast<double>(all.total) / seconds;

    std::fprintf(stdout, "%8s = %8.2f\n", "qps", qps);
    std::fprintf(stdout, "%8s = %8.2f\n", "seconds", seconds);
    std::fprintf(stdout, "%8s = %8" PRIu64 "\n", "total", all.total);
    std::fprintf(stdout, "%8s = %8" PRIu64 "\n%8s = %8" PRIu64 "\n", "success", 
                all.success, "failed", all.failed);
}