#include "kv_store.hpp"
#include "kv_service.hpp"
#include "test_check.hpp"
#include "kv.pb.h"

#include <cstddef>

struct FakeClosure : public google::protobuf::Closure {
public:
    std::size_t called = 0;
    void Run() override { ++called; }
};

int main() {
    kv::kv_store store;
    kv::KvServiceImpl impl(store);

    // test 1: Set succeeds
    kv::SetRequest req_s1;
    kv::SetResponse res_s1;
    req_s1.set_key("key-1");
    req_s1.set_data("data-1");

    FakeClosure done;
    impl.Set(nullptr, &req_s1, &res_s1, &done);
    TEST_CHECK(res_s1.success());

    // test 2: Get miss
    kv::GetRequest req_g1;
    kv::GetResponse res_g1;
    req_g1.set_key("nonExistent-key");
    impl.Get(nullptr, &req_g1, &res_g1, &done);
    TEST_CHECK(!res_g1.found());
    TEST_CHECK(res_g1.data().empty());

    // test 3: Get hit
    kv::GetRequest req_g2;
    kv::GetResponse res_g2;
    req_g2.set_key("key-1");
    impl.Get(nullptr, &req_g2, &res_g2, &done);
    TEST_CHECK(res_g2.found());
    TEST_CHECK(res_g2.data() == "data-1");
    TEST_CHECK(res_g2.version() == 1);

    // test 4: Del miss
    kv::DelRequest req_d1;
    kv::DelResponse res_d1;
    req_d1.set_key("nonExistent-key");
    impl.Del(nullptr, &req_d1, &res_d1, &done);
    TEST_CHECK(!res_d1.deleted());

    // test 5: Del hit
    kv::DelRequest req_d2;
    kv::DelResponse res_d2;
    req_d2.set_key("key-1");
    impl.Del(nullptr, &req_d2, &res_d2, &done);
    TEST_CHECK(res_d2.deleted());

    TEST_CHECK(done.called == 5);
    return test::summary();
}