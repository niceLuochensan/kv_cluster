#ifndef WORKLOAD_HPP
#define WORKLOAD_HPP

#include "kv_client.hpp"

#include <string>
#include <cstddef>
#include <random>

namespace kv::bench {

    enum class op_type {
        set, get, del,
    };

    struct operation {
        op_type op{};
        std::string key{};
        std::string data{};
    };

    class work_load {
        std::mt19937 rng_;
/*
        NOTICE:
        odds_set_ + odds_get_ + odds_del_ == 100
*/
        std::uint32_t odds_set_{};
        std::uint32_t odds_get_{};
        std::uint32_t odds_del_{};
        std::uint32_t max_size_{};
        std::uint32_t key_count_{};

    public:
        work_load(std::uint32_t seed, std::uint32_t odds_set, std::uint32_t odds_get, 
                    std::uint32_t odds_del, std::uint32_t max_size, std::uint32_t key_count);

        work_load(const work_load&) = delete;
        work_load operator=(const work_load&) = delete;
        work_load(work_load&&) = delete;
        work_load operator=(work_load&&) = delete;

        operation next();
    

    };

    bool run(kv::client& clnt, const operation& op);

} // namespace kv::bench

#endif // WORKLOAD_HPP