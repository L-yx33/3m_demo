#include <gtest/gtest.h>

#include "m3/core/board.h"
#include "m3/core/board_rng.h"
#include "m3/core/gravity_resolver.h"
#include "test_support.h"

using namespace m3;      // NOLINT
using namespace m3test;  // NOLINT

TEST(GravityResolverTest, CollapsesColumnAndReportsSpawnedCells) {
    const int data[8] = {
        1, 1,
        0, 2,
        2, 3,
        0, 1,
    };
    Board b(4, 2, 3);
    loadBoard(b, data);

    BoardRng rng(12345u);
    const std::vector<Coord> spawned = collapse(b, rng);

    // 第 0 列有两个空洞（(1,0) 和 (3,0)）→ 只补两个新棋子
    ASSERT_EQ(spawned.size(), 2u);
    EXPECT_EQ(spawned[0], (Coord{1, 0}));
    EXPECT_EQ(spawned[1], (Coord{0, 0}));

    // 原有棋子保持上下相对顺序落到底部
    EXPECT_EQ(b.at(3, 0), 2);  // 原位 (2,0)
    EXPECT_EQ(b.at(2, 0), 1);  // 原位 (0,0)
    EXPECT_FALSE(hasEmpty(b));

    // 没有空洞的列不应被改动
    EXPECT_EQ(b.at(0, 1), 1);
    EXPECT_EQ(b.at(1, 1), 2);
    EXPECT_EQ(b.at(2, 1), 3);
    EXPECT_EQ(b.at(3, 1), 1);
}

TEST(GravityResolverTest, SingleHoleInColumnOfThree) {
    Board b(3, 1, 3);
    b.set(0, 0, 1);
    b.set(1, 0, 2);
    // (2,0) 是空洞

    BoardRng rng(7u);
    const std::vector<Coord> spawned = collapse(b, rng);

    ASSERT_EQ(spawned.size(), 1u);
    EXPECT_EQ(spawned[0], (Coord{0, 0}));
    EXPECT_EQ(b.at(2, 0), 2);
    EXPECT_EQ(b.at(1, 0), 1);
    EXPECT_NE(b.at(0, 0), kEmpty);
}

TEST(GravityResolverTest, SameSeedSameResult) {
    Board a(6, 6, 4);
    Board b(6, 6, 4);
    // 先挖掉一些格子，再对比同 seed 的补充结果
    a.set(0, 0, 1);
    a.set(2, 3, 2);
    b.set(0, 0, 1);
    b.set(2, 3, 2);

    BoardRng rngA(2024u);
    BoardRng rngB(2024u);
    collapse(a, rngA);
    collapse(b, rngB);
    EXPECT_EQ(a.cells(), b.cells());
}

TEST(GravityResolverTest, RefilledTypesStayWithinKinds) {
    Board b(4, 4, 4);  // 全空 → 全部由 collapse 生成
    BoardRng rng(99u);
    const std::vector<Coord> spawned = collapse(b, rng);

    EXPECT_EQ(spawned.size(), 16u);
    EXPECT_FALSE(hasEmpty(b));
    for (PieceType t : b.cells()) {
        EXPECT_GE(t, 1);
        EXPECT_LE(t, 4);
    }
}
