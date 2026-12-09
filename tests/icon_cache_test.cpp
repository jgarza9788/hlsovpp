// Unit tests for IconCache.hpp (no Hyprland needed). Run with: make test
#include "../IconCache.hpp"

#include <cstdio>
#include <memory>
#include <string>

static int g_failures = 0;

#define CHECK(cond)                                                                                                                                                                \
    do {                                                                                                                                                                           \
        if (cond)                                                                                                                                                                  \
            std::printf("PASS %s\n", #cond);                                                                                                                                       \
        else {                                                                                                                                                                     \
            std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond);                                                                                                             \
            ++g_failures;                                                                                                                                                          \
        }                                                                                                                                                                          \
    } while (0)

using Cache = IconCache::Lru<std::shared_ptr<int>>;
static constexpr size_t OVERHEAD = Cache::ENTRY_OVERHEAD;

int main() {
    {   // hit and miss
        Cache c(4, 1 << 20);
        CHECK(!c.get("a"));
        c.put("a", std::make_shared<int>(1), 100);
        auto hit = c.get("a");
        CHECK(hit && **hit == 1);
        CHECK(c.size() == 1 && c.bytes() == 100 + OVERHEAD);
    }
    {   // the entry count is bounded and the coldest entry goes first
        Cache c(3, 1 << 20);
        for (int i = 0; i < 10; ++i)
            c.put("k" + std::to_string(i), std::make_shared<int>(i), 10);
        CHECK(c.size() == 3);
        CHECK(!c.contains("k0") && !c.contains("k6"));
        CHECK(c.contains("k7") && c.contains("k8") && c.contains("k9"));
    }
    {   // a get refreshes recency
        Cache c(2, 1 << 20);
        c.put("a", std::make_shared<int>(1), 10);
        c.put("b", std::make_shared<int>(2), 10);
        c.get("a");
        c.put("c", std::make_shared<int>(3), 10);
        CHECK(c.contains("a") && !c.contains("b") && c.contains("c"));
    }
    {   // the byte budget is bounded
        const size_t budget = 10 * (1000 + OVERHEAD);
        Cache        c(1000, budget);
        for (int i = 0; i < 500; ++i)
            c.put("k" + std::to_string(i), std::make_shared<int>(i), 1000);
        CHECK(c.bytes() <= budget);
        CHECK(c.size() == 10);
        CHECK(c.contains("k499") && !c.contains("k489"));
    }
    {   // failed loads (cost 0) are cached but still bounded
        Cache c(64, 8u * 1024 * 1024);
        for (int i = 0; i < 100000; ++i)
            c.put("missing" + std::to_string(i), nullptr, 0);
        CHECK(c.size() == 64);
        auto neg = c.get("missing99999");
        CHECK(neg && *neg == nullptr);
    }
    {   // replacing a key keeps the accounting right
        Cache c(4, 1 << 20);
        c.put("a", std::make_shared<int>(1), 500);
        c.put("a", std::make_shared<int>(2), 100);
        CHECK(c.size() == 1 && c.bytes() == 100 + OVERHEAD);
        auto hit = c.get("a");
        CHECK(hit && **hit == 2);
    }
    {   // an entry bigger than the whole budget is not stored
        Cache c(4, 1000);
        c.put("big", std::make_shared<int>(1), 5000);
        CHECK(c.size() == 0 && c.bytes() == 0 && !c.get("big"));
    }
    {   // evicting an entry in use leaves the caller's copy alive
        Cache c(1, 1 << 20);
        c.put("a", std::make_shared<int>(7), 10);
        auto held = c.get("a");
        c.put("b", std::make_shared<int>(8), 10);
        CHECK(!c.contains("a") && held && **held == 7);
    }
    if (g_failures == 0)
        std::printf("all icon cache tests passed\n");
    return g_failures ? 1 : 0;
}
