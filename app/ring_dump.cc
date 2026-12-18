#include "hash_ring.hpp"
#include "parse.hpp"

#include <cstdio>
#include <cstdint>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>
#include <system_error>
#include <map>
#include <cinttypes>
#include <random>


int main(int arg_count, char** arg_val) {
    //提前初始化。如果没有给节点和键，用默认值
    std::uint32_t vnodes = 64;
    std::uint32_t keys = 100000u;
    std::vector<std::string> nodes;

    for(int i = 1 ; i < arg_count ; ++i) {
        std::string_view temp_val = arg_val[i];
        //前缀判断：指令：vnodes？keys？还是添加的node？还是错误数据？
        //指令 "-"
        if(temp_val.starts_with("-")) {
            //vnodes添加
            if(temp_val.starts_with("--vnodes=")) {
                //如果添加失败，说明vnodes数据有问题
                if(!parse::parse_u32(temp_val.substr(9),vnodes)) {
                    fprintf(stderr, "--vnodes get error\n");
                    return 2;
                }
            }else if(temp_val.starts_with("--keys=")) {//keys添加
                //如果添加失败，说明keys数据有问题
                if(!parse::parse_u32(temp_val.substr(7),keys)) {
                    fprintf(stderr, "--keys get error\n");
                    return 2;
                }
            }else {//如果都不是，说明是错误指令
                fprintf(stderr, "UKNOWN OPTION\n");
                return 2;
            }
        }else if(temp_val.starts_with("node-")) {//node添加
            //接收数据
            nodes.emplace_back(temp_val);
        }else {
            fprintf(stderr, "Ukown parse\n");
            return 2;
        }
    }

    //数据检验：vnodes为0？node为空？
    if(nodes.empty()) {
        fprintf(stderr, "The nodes have nothing!\n");
        return 2;
    }

    if(vnodes <= 0) {
        fprintf(stderr, "The vnode_num is zero or less than zero!\n");
        return 2;
    }

    //拿出hash_ring接口
    consistent_hash ch;

    //拿到数据了
    for(auto& node : nodes) {
        ch.add_node(node, vnodes);
    }

    //拿到node的个数
    //size_t node_sizes = nodes.size();
    //定义长度数组
    struct node_stat {
        std::uint64_t arc = 0;
        std::uint32_t counts = 0;
    };
    std::map<std::string, node_stat> node_counts;//node->states
    std::map<std::string, std::uint32_t> hits;//命中：节点->个数
    size_t miss = 0;//未命中
    double max_percent = 0;//最忙节点百分数

    {//确定temp_dump的生命周期
        auto temp_dump = ch.dump();//拿到快照
        //判空
        if(temp_dump.empty()) {
            fprintf(stderr, "The dump is empty\n");
            return 1;
        }
        auto it = temp_dump.begin();
        while(it != temp_dump.end()) {
            auto nxt = std::next(it);
            auto& cur = node_counts[(nxt == temp_dump.end() ? temp_dump.begin() : nxt)->second];
            //如果迭代器指向的是环的最后一个，则跟第一个比较
            if(nxt == temp_dump.end()) {
                cur.arc += (1ull << 32) - it->first + temp_dump.begin()->first;
            }else{
                //如果迭代器不指向最后一个 
                cur.arc += std::next(it)->first - it->first;
            }
            ++cur.counts;
            it = nxt;
        }
        //拿到随机的key
        std::mt19937 rng(42);
        std::uniform_int_distribution<std::uint32_t> dist;
        for(std::uint32_t i = 0 ; i < keys ; ++i) {
            std::string k = "key-" + std::to_string(dist(rng));
            if(auto node = ch.route(k)) ++hits[*node];
            else ++miss;
        }
    }

    //打印部分
    double total_node = 0.00;//总量
    double total_key = 0.00;//key总量
    fprintf(stdout, "     node     |   point   |    per%%    |    key%%   |   diff   |\n");
    for(const auto& nc : node_counts) {
        auto& cur = nc.first;
        double per = double(nc.second.arc) * 100 / 4294967296.0;
        double key_per = 0;
        if(hits.contains(cur)) {
            key_per = double(hits[cur]) * 100 / double(keys);
        }
        fprintf(stdout, " %-12s | %9" PRIu32 " | %10.2f |%10.2f | %8.2f |\n",nc.first.c_str(), nc.second.counts, per, key_per, per - key_per);
        total_node += per;
        total_key += key_per;
        max_percent = std::max(max_percent, per);
    }
    fprintf(stdout, "\ntotal_node = %.2f\n", total_node);
    fprintf(stdout, "total_key = %.2f\n", total_key);
    fprintf(stdout, "skew = %.3f\n", max_percent / (100.0 / nodes.size()));

}