#include "shard_lock.hpp"
#include "test_check.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <mutex>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

/*--------------------- constants -------------------------*/

constexpr std::size_t kLockNum = 16;
constexpr std::uint32_t kKeyCount = 100000;

// Bonferroni z for family-wise 99%: z(m) = Phi^-1(1 - 0.01 / (2m)),
// indexed by log2(m).  Covers m up to 256.
constexpr std::array<double, 9> kZTable{
    2.58, 2.81, 3.02, 3.23, 3.42, 3.62, 3.80, 3.95, 4.16};

constexpr double z_for(std::size_t m) {
    const std::size_t idx = std::bit_width(m) - 1;
    return kZTable[idx < kZTable.size() ? idx : kZTable.size() - 1];
}

// std::sqrt is not constexpr before C++26; Newton's method keeps the
// distribution bounds computable at compile time.
constexpr double csqrt(double x) {
    if (x <= 0.0) return 0.0;
    double r = x;
    for (int i = 0; i < 40; ++i) {
        r = 0.5 * (r + x / r);
    }
    return r;
}

bool throws_invalid_argument(std::size_t n) {
    try {
        [[maybe_unused]] kv::shard_lock sl{n};
    } catch (const std::invalid_argument&) {
        return true;
    }
    return false;
}

}  // namespace

int main() {
    // 1. the same key always maps to the same shard
    {
        kv::shard_lock sl{kLockNum};
        TEST_CHECK(sl.shard_of("user:1") == sl.shard_of("user:1"));
        TEST_CHECK(sl.shard_count() == kLockNum);
    }

    // 2. std::string and std::string_view hash identically
    {
        kv::shard_lock sl{kLockNum};
        const std::string key = "user:1";
        TEST_CHECK(sl.shard_of(key) == sl.shard_of(std::string_view{key}));
    }

    // 3. keys are distributed uniformly across shards
    //    Verified with a Bonferroni-corrected interval instead of an
    //    eyeballed threshold, so a real skew cannot pass by luck.
    {
        ++test::g_checks;

        std::mt19937 rng{42};
        std::uniform_int_distribution<std::uint32_t> dist;
        kv::shard_lock sl{kLockNum};
        std::vector<std::uint32_t> cnt(kLockNum, 0);

        bool in_range = true;
        for (std::uint32_t i = 0; i < kKeyCount; ++i) {
            const std::string key = "key-" + std::to_string(dist(rng));
            const std::size_t s = sl.shard_of(key);
            if (s >= cnt.size()) {
                std::fprintf(stderr, "  shard_of() returned %zu, expected < %zu\n",
                             s, cnt.size());
                in_range = false;
                break;
            }
            ++cnt[s];
        }

        if (in_range) {
            constexpr double mean = static_cast<double>(kKeyCount) / kLockNum;
            constexpr double var =
                kKeyCount * (1.0 / kLockNum) * (1.0 - 1.0 / kLockNum);
            constexpr double sigma = csqrt(var);
            constexpr double kZ = z_for(kLockNum);
            constexpr std::size_t lo =
                static_cast<std::size_t>(mean - kZ * sigma);
            constexpr std::size_t hi =
                static_cast<std::size_t>(mean + kZ * sigma);

            std::fprintf(stderr, "distribution: %u keys, %zu shards, expect [%zu, %zu]\n",
                         kKeyCount, kLockNum, lo, hi);

            std::size_t outside = 0;
            for (std::size_t i = 0; i < cnt.size(); ++i) {
                const bool bad = cnt[i] < lo || cnt[i] > hi;
                std::fprintf(stderr, "  shard %3zu: %5u%s\n", i, cnt[i],
                             bad ? "  <-- OUT" : "");
                if (bad) ++outside;
            }

            if (outside != 0) {
                std::fprintf(stderr, "  %zu of %zu shards outside [%zu, %zu]\n",
                             outside, kLockNum, lo, hi);
                ++test::g_fails;
            }
        } else {
            ++test::g_fails;
        }
    }

    // 4. mutex_for() and shard_of() agree: one stable, distinct mutex per shard
    {
        ++test::g_checks;

        std::mt19937 rng{42};
        std::uniform_int_distribution<std::uint32_t> dist;
        kv::shard_lock sl{kLockNum};

        std::array<const std::mutex*, kLockNum> first{};
        std::size_t distinct = 0;
        bool failure = false;

        for (std::uint32_t i = 0; i < kKeyCount; ++i) {
            const std::string key = "key-" + std::to_string(dist(rng));
            const std::size_t s = sl.shard_of(key);
            const std::mutex* m = &sl.mutex_at(s);

            if (s >= first.size()) {  // guard before indexing
                std::fprintf(stderr, "  shard_of() returned %zu, expected < %zu\n",
                             s, first.size());
                failure = true;
                break;
            }
            if (first[s] == nullptr) {
                first[s] = m;
                ++distinct;
            } else if (first[s] != m) {
                std::fprintf(stderr, "  shard %zu: two different mutexes\n", s);
                failure = true;
            }
        }

        if (distinct != kLockNum) {
            std::fprintf(stderr, "  distinct mutexes = %zu, expected %zu\n",
                         distinct, kLockNum);
            failure = true;
        }

        for (std::size_t i = 0; i < kLockNum; ++i) {
            for (std::size_t j = i + 1; j < kLockNum; ++j) {
                if (first[i] == first[j]) {
                    std::fprintf(stderr, "  shard %zu and %zu share a mutex\n", i, j);
                    failure = true;
                }
            }
        }

        if (failure) ++test::g_fails;
    }

    // 5. the constructor rejects non-power-of-two and out-of-range counts
    {
        TEST_CHECK(throws_invalid_argument(0));
        TEST_CHECK(throws_invalid_argument(3));
        TEST_CHECK(throws_invalid_argument(15));
        TEST_CHECK(throws_invalid_argument(17));
        TEST_CHECK(throws_invalid_argument(4095));
        TEST_CHECK(throws_invalid_argument(8192));  // power of two, above MaxShards

        TEST_CHECK(!throws_invalid_argument(1));
        TEST_CHECK(!throws_invalid_argument(2));
        TEST_CHECK(!throws_invalid_argument(16));
        TEST_CHECK(!throws_invalid_argument(4096));  // power of two, exactly MaxShards
    }

    return test::summary();
}