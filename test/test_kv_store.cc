#include "kv_store.hpp"
#include "test_check.hpp"

#include <string>
#include <vector>
#include <algorithm>
#include <thread>

int main() {
//  test 1: set
    {
//      test 1 - 1: a new key is absent, then readable with version 1
        kv::kv_store store;
        std::string key1 = "key1", value1 = "value1";
        TEST_CHECK(!store.get(key1).has_value());
        store.set(key1, value1);
        auto v = store.get(key1);
        TEST_CHECK(v->data == value1);
        TEST_CHECK(v->version == 1u);
//      test 1 - 2: overwriting bumps the version and keeps the count
        std::string value2 = "value2";
        store.set(key1, value2);
        v = store.get(key1);
        TEST_CHECK(v->version == 2u);
        TEST_CHECK(store.size() == 1u);
//      test 1 - 3: an empty value is a legal value
        std::string key2 = "key2", value3 = "";
        store.set(key2, value3);
        v = store.get(key2);
        TEST_CHECK(v.has_value() && v->data.empty());
    }
    {
//      test 1 - 4: a 1 MiB binary value round-trips unchanged
        kv::kv_store store;
        std::string big_value(1u << 20, '\0');
        store.set("big_key", big_value);
        auto v = store.get("big_key");
        TEST_CHECK(v.has_value() && v->data == big_value);
        TEST_CHECK(store.size() == 1u);
    }
//  test 2: get
    {
//      test 2 - 1: a missing key returns nullopt
        kv::kv_store store;
        TEST_CHECK(!store.get("nonexistent_key").has_value());
        //test 2 - 2: the returned value is a snapshot, not a live view
        std::string key = "key", value = "value";
        store.set(key, value);
        const auto snapshot = *store.get(key);
        store.set(key, "data2");
        TEST_CHECK(snapshot.data == "value");
        TEST_CHECK(snapshot.version == 1u);
        TEST_CHECK(store.get(key)->data == "data2");
    }
//  test 3: del
    {
//      test 3 - 1: deleting a missing key reports false
        kv::kv_store store;
        TEST_CHECK(!store.del("nonexistent_key"));
//      test 3 - 2: deleting an existing key removes it and decrements size
        std::string key = "key", value = "value";
        store.set(key, value);
        TEST_CHECK(store.del(key));
//      test 3 - 3: deleting twice reports false the second time
        TEST_CHECK(!store.del(key));
        TEST_CHECK(store.size() == 0u);
    }
//  test 4: merge_if_newer
    {
//      test 4 - 1: a missing key is inserted with its own version
        kv::kv_store store;
        std::string key = "key", value1 = "value1", value2 = "value2";
        kv::Value v1{value1, 1}, v2{value2, 2};
        TEST_CHECK(store.merge_if_newer(key, v1));
        auto v = store.get(key);
        TEST_CHECK(v.has_value() && v->data == value1 && v->version == 1u);
        TEST_CHECK(store.size() == 1u);
//      test 4 - 2: a newer version overwrites
        TEST_CHECK(store.merge_if_newer(key, v2));
        v = store.get(key);
        TEST_CHECK(v.has_value() && v->data == value2 && v->version == 2u);   
        TEST_CHECK(store.size() == 1u);
//      test 4 - 3: an older version is rejected
        kv::Value v3{value1, 1};
        TEST_CHECK(!store.merge_if_newer(key, v3));
        v = store.get(key);
        TEST_CHECK(v.has_value() && v->data == value2 && v->version == 2u);
        TEST_CHECK(store.size() == 1u);
//      test 4 - 4: an equal version is rejected
        kv::Value v4{value2, 2};
        TEST_CHECK(!store.merge_if_newer(key, v4));
        v = store.get(key);
        TEST_CHECK(v.has_value() && v->data == value2 && v->version == 2u);
        TEST_CHECK(store.size() == 1u);
    }
//  test 5: size && export_all + test 6: global variable
    {
//      test 5 - 1: an empty store has size 0 and an empty export
        kv::kv_store store;
        TEST_CHECK(store.size() == 0u && store.export_all().empty());
//      test 5 - 2: three values are seeded with distinct versions
        const auto by_key = [](const auto& a, const auto& b) { return a.first < b.first; };

        kv::store_val stores{
            {"key1", {"value1", 1}},
            {"key2", {"value2", 2}},
            {"key3", {"value3", 3}}
        };
        std::ranges::sort(stores, by_key);
        for (const auto& pair : stores) {
            TEST_CHECK(store.merge_if_newer(pair.first, pair.second));
        }
        TEST_CHECK(store.size() == 3u);
//      test 5 - 3: the export size matches
        auto exported = store.export_all();
        TEST_CHECK(exported.size() == 3u);
//      test 5 - 4: the export content matches, after sorting by key
        std::ranges::sort(exported, by_key);
        TEST_CHECK(exported == stores);
//      test 6 - 1: size() always equals export_all().size()
        TEST_CHECK(store.size() == store.export_all().size());
//      test 6 - 2: delete_all removes everything and returns true
        TEST_CHECK(store.delete_all());
        TEST_CHECK(store.size() == 0u);
        TEST_CHECK(store.export_all().empty());
    }
// test 7: concurrent set from 8 threads
{
    kv::kv_store store;
    constexpr int kThreads   = 8;
    constexpr int kPerThread = 1000;

    std::vector<std::thread> ts;
    for (int t = 0; t < kThreads; ++t) {
        ts.emplace_back([&store, t] {
            for (int i = 0; i < kPerThread; ++i) {
                store.set("k" + std::to_string(t * kPerThread + i), "v");
            }
        });
    }
    for (auto& th : ts) th.join();

    TEST_CHECK(store.size() == static_cast<std::uint32_t>(kThreads * kPerThread));
}
    return test::summary();
}