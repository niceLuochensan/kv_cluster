#include "config.hpp"
#include "kv_store.hpp"
#include "kv_service.hpp"
#include "brpc/server.h"

#include <string>
#include <vector>
#include <cstdio>
#include <string_view>

namespace{
    struct Args {
        std::string conf_path;
        std::string user_id;
    };

    enum class parse_states {
        expect_opt,
        expect_conf_value,
        expect_id_value,
    };

    bool parse_args(int argc, char** argv, Args& args) {
        bool has_conf = false;
        bool has_id = false;
        parse_states state = parse_states::expect_opt;

        for(int i = 1 ; i < argc ; ++i) {
            std::string_view arg = argv[i];

            switch(state) {
                case parse_states::expect_opt:
                    if(arg == "--conf") {
                        if(has_conf)    return false;
                        state = parse_states::expect_conf_value;
                    }else if(arg == "--id") {
                        if(has_id)  return false;
                        state = parse_states::expect_id_value;
                    }else{
                        return false;
                    }
                    break;
                
                case parse_states::expect_conf_value:
                    if(arg.starts_with("--")) {
                        return false;
                    }else {
                        args.conf_path = argv[i];
                        has_conf = true;
                        state = parse_states::expect_opt;
                        break;
                    }

                case parse_states::expect_id_value:
                    if(arg.starts_with("--")) {
                        return false;
                    }else {
                        args.user_id = argv[i];
                        has_id = true;
                        state = parse_states::expect_opt;
                        break;
                    }
            }
        }
        return state == parse_states::expect_opt && has_conf && has_id;
    }
}

int main(int argc, char** argv) {
    Args args;
    if(!parse_args(argc, argv, args)) {
        std::fprintf(stderr, "usage: %s --conf <path> --id <node-id>\n", argv[0]);
        return 2;
    }

    kv::cluster_config cfg;
    std::string err{};

    if(!cfg.load_config(args.conf_path, &err)) {
        std::fprintf(stderr, "load config failed: %s\n", err.c_str());
        return 1;
    }

    const kv::node_config* node = nullptr;

    node = cfg.find_node(args.user_id);

    if(node == nullptr) {
        std::fprintf(stderr, "unknown node: %s\n", args.user_id.c_str());
        return 1;
    }

    kv::kv_store store;
    kv::KvServiceImpl impl(store);

    brpc::Server server;
    if(server.AddService(&impl, brpc::SERVER_DOESNT_OWN_SERVICE) != 0) {
        std::fprintf(stderr, "add service failed!\n");
        return 1;
    }

    brpc::ServerOptions options;
    options.num_threads = 8;

    if(server.Start(node->addr_.c_str(), &options) != 0) {
        std::fprintf(stderr, "start server failed on %s\n", node->addr_.c_str());
        return 1;
    }

    server.RunUntilAskedToQuit();
    return 0;
}