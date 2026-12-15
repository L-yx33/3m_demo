#include <gtest/gtest.h>

#include "m3/util/object_pool.h"

namespace {

struct Tracked {
    static int constructed;
    static int destroyed;
    static int resets;

    int value = 0;

    Tracked() { ++constructed; }
    ~Tracked() { ++destroyed; }
};

int Tracked::constructed = 0;
int Tracked::destroyed = 0;
int Tracked::resets = 0;

void resetCounters() {
    Tracked::constructed = 0;
    Tracked::destroyed = 0;
    Tracked::resets = 0;
}

class ObjectPoolTest : public ::testing::Test {
protected:
    void SetUp() override { resetCounters(); }
};

}  // namespace

TEST_F(ObjectPoolTest, AcquireCreatesNewWhenEmptyThenReusesAfterRelease) {
    {
        m3::ObjectPool<Tracked> pool(
            []() { return new Tracked(); },
            [](Tracked* t) {
                ++Tracked::resets;
                t->value = 0;
            },
            [](Tracked* t) { delete t; });

        Tracked* a = pool.acquire();
        ASSERT_NE(a, nullptr);
        EXPECT_EQ(Tracked::constructed, 1);
        EXPECT_EQ(pool.createdCount(), 1u);
        EXPECT_EQ(pool.reusedCount(), 0u);
        EXPECT_EQ(pool.freeCount(), 0u);

        a->value = 42;
        pool.release(a);
        EXPECT_EQ(Tracked::resets, 1);
        EXPECT_EQ(a->value, 0);  // reset 回调把脏状态清掉了
        EXPECT_EQ(pool.freeCount(), 1u);

        Tracked* b = pool.acquire();
        EXPECT_EQ(b, a);  // 复用同一个对象
        EXPECT_EQ(Tracked::constructed, 1);
        EXPECT_EQ(pool.createdCount(), 1u);
        EXPECT_EQ(pool.reusedCount(), 1u);
        EXPECT_EQ(pool.freeCount(), 0u);

        pool.release(b);
    }
    // 池析构应销毁仍在池里的空闲对象，不能泄漏
    EXPECT_EQ(Tracked::destroyed, 1);
}

TEST_F(ObjectPoolTest, ReleaseNullIsNoop) {
    m3::ObjectPool<Tracked> pool([]() { return new Tracked(); },
                                 [](Tracked* t) { ++Tracked::resets; t->value = 0; },
                                 [](Tracked* t) { delete t; });

    pool.release(nullptr);
    EXPECT_EQ(Tracked::resets, 0);
    EXPECT_EQ(pool.freeCount(), 0u);
}

TEST_F(ObjectPoolTest, ClearDestroysOnlyIdleObjects) {
    m3::ObjectPool<Tracked> pool([]() { return new Tracked(); },
                                 nullptr,
                                 [](Tracked* t) { delete t; });

    Tracked* a = pool.acquire();
    Tracked* b = pool.acquire();
    EXPECT_EQ(Tracked::constructed, 2);
    EXPECT_EQ(pool.createdCount(), 2u);

    pool.release(a);
    pool.clear();
    EXPECT_EQ(Tracked::destroyed, 1);  // 只销毁归还了的 a

    b->value = 7;  // b 仍可用
    EXPECT_EQ(b->value, 7);
    pool.release(b);
    EXPECT_EQ(Tracked::destroyed, 1);
}

TEST_F(ObjectPoolTest, NullCallbacksAreAllowed) {
    m3::ObjectPool<Tracked> pool([]() { return new Tracked(); });

    Tracked* a = pool.acquire();
    pool.release(a);
    EXPECT_EQ(pool.freeCount(), 1u);

    Tracked* b = pool.acquire();
    EXPECT_EQ(a, b);
    EXPECT_EQ(pool.reusedCount(), 1u);

    // 没有 destroy 回调：对象由上层自己销毁（此处 free_ 已空，池析构不会再碰它）
    delete b;
    EXPECT_EQ(Tracked::destroyed, 1);
}
