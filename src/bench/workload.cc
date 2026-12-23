#include "workload.hpp"

#include <cstddef>
#include <cstdio>
#include <stdexcept>

namespace kv::bench {

    work_load::work_load(std::uint32_t seed, std::uint32_t odds_set, std::uint32_t odds_get, 
                        std::uint32_t odds_del, std::uint32_t max_size, std::uint32_t key_count): 
                        rng_(seed), odds_set_(odds_set),odds_get_(odds_get), odds_del_(odds_del), 
                        max_size_(max_size), key_count_(key_count)
    {
        if(odds_del_ + odds_get_ + odds_set_ != 100) {
            throw std::invalid_argument("total odds must be 100");
        }

        if(max_size_ == 0) {
            throw std::invalid_argument("size of data must > 0");
        }

        if(key_count_ == 0) {
            throw std::invalid_argument("size of keys must > 0");
        }
    }

    operation work_load::next() {
        std::uniform_int_distribution<std::uint32_t> dist_select_op(1, 100);
        std::uniform_int_distribution<std::uint32_t> dist_select_ky(0, key_count_ - 1);
        std::uniform_int_distribution<std::uint32_t> dist_cnt_data(1, max_size_);

        std::string key = "key-" + std::to_string(dist_select_ky(rng_));
        std::uint32_t odds = dist_select_op(rng_);
        std::string data{};
        op_type op{};
/*
        1 -- odds_del_   odds_del_ + 1 -- odds_del_ + odds_get_  other
              |                        |                           |
              v                        v                           v
             del                      get                         set
*/
        if(odds <= odds_del_) {
            op = op_type::del;
        }else if(odds > odds_del_ && odds <= odds_del_ + odds_get_) {
            op = op_type::get;
        }else {
            op = op_type::set;
            data = std::string(dist_cnt_data(rng_), 'x');
        }

        return {op, key, data};
    }

    bool run (kv::client& clnt, const operation& opt) {
        if(opt.op == op_type::set) {
            return clnt.set(opt.key, opt.data);
        } else if(opt.op == op_type::get) {
            std::string data{};
            return clnt.get(opt.key, data);
        } else {
            return clnt.del(opt.key);
        }
    }

} // namespace kv::bench