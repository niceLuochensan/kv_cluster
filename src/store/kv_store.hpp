#ifndef KV_STORE_HPP
#define KV_STORE_HPP

#include "shard_lock.hpp"

#include <string>
#include <cstdint>
#include <unordered_map>
#include <optional>
#include <string_view>
#include <vector>
#include <utility>
#include <atomic>

namespace kv {
    struct Value {
        std::string data;
        std::uint64_t version{};
        auto operator<=>(const Value&) const = default;
    };

    using store_val = std::vector<std::pair<std::string, Value>>;

    class kv_store {
        
//      The parameter of 'find' is fixed as 'key_type'. Conversion from 'string_view' to 
//      'string' is explicit, and the templated 'find' requires 'KeyEqual' to provide 'is_transparent'.
        struct string_hash {
            using is_transparent = void;
            std::size_t operator()(std::string_view str) const noexcept {
                return std::hash<std::string_view>{}(str);
            }
        };
        using map_type = std::unordered_map<std::string, Value, string_hash, std::equal_to<>>;
//      'sl_' must be created before 'maps_'. If invalid data is detected during the creation of 'sl_', 
//      an exception will be thrown immediately to halt further initialization.
        kv::shard_lock sl_;
        std::vector<map_type> maps_;

        std::atomic<std::uint32_t> store_counter_{0};

        class all_lock {
        public:
            all_lock(const all_lock&) = delete;
            all_lock& operator=(const all_lock&) = delete;
            all_lock(all_lock&&) = delete;
            all_lock& operator=(all_lock&&) = delete;

            explicit all_lock(const kv::shard_lock& sl) {
                locks_.reserve(sl.shard_count());
//              Ascending order is mandatory: two concurrent export_all() callers taking
//              shards in opposite orders would deadlock (ABBA).
                for(std::size_t i = 0; i < sl.shard_count(); ++i) {
                    locks_.emplace_back(sl.mutex_at(i));
                }
            }
        private:
            std::vector<std::unique_lock<std::mutex>> locks_;
        };

    public:
        kv_store(std::size_t n = 16);

        kv_store(const kv_store&) = delete;
        kv_store& operator=(const kv_store&) = delete;
        kv_store(kv_store&&) = delete;
        kv_store& operator=(kv_store&&) = delete;


        void set(const std::string& key, const std::string& data);

        std::optional<Value> get(std::string_view key) const;

        bool del(std::string_view key);

        std::uint32_t size() const;
        
        store_val export_all() const;

        bool delete_all();
        
        bool merge_if_newer(std::string_view key, const Value& v);
    };

} //namespace kv



#endif //KV_STORE_HPP