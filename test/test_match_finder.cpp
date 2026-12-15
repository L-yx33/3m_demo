#include <gtest/gtest.h>

#include "m3/core/board.h"
#include "m3/core/match_finder.h"
#include "test_support.h"

using namespace m3;      // NOLINT
using namespace m3test;  // NOLINT

TEST(MatchFinderTest, FindsHorizontalTriple) {
    const int data[16] = {
        1, 1, 1, 2,
        2, 1, 2, 3,
        3, 2, 1, 3,
        2, 3, 2, 1,
    };
    Board b(4, 4, 3);
    loadBoard(b, data);

    const std::vector<Match> ms = findMatches(b);
    ASSERT_EQ(ms.size(), 1u);
    EXPECT_EQ(ms[0].type, 1);
    ASSERT_EQ(ms[0].cells.size(), 3u);
    EXPECT_EQ(ms[0].cells[0], (Coord{0, 0}));
    EXPECT_EQ(ms[0].cells[1], (Coord{0, 1}));
    EXPECT_EQ(ms[0].cells[2], (Coord{0, 2}));
    EXPECT_TRUE(hasAnyMatch(b));
}

TEST(MatchFinderTest, FindsVerticalRunOfFour) {
    const int data[16] = {
        1, 2, 3, 1,
        2, 2, 1, 3,
        3, 2, 1, 2,
        1, 2, 3, 1,
    };
    Board b(4, 4, 3);
    loadBoard(b, data);

    const std::vector<Match> ms = findMatches(b);
    ASSERT_EQ(ms.size(), 1u);
    EXPECT_EQ(ms[0].type, 2);
    ASSERT_EQ(ms[0].cells.size(), 4u);
    EXPECT_EQ(ms[0].cells[0], (Coord{0, 1}));
    EXPECT_EQ(ms[0].cells[3], (Coord{3, 1}));
}

TEST(MatchFinderTest, OverlappingRunsBothReported) {
    // 水平方向 (1,0)-(1,2) 三个 1；竖直方向 (0,1)-(3,1) 四个 1；
    // 交叉格 (1,1) 同时出现在两个 Match 里 —— 结算时按格子并集去重（共 6 格）。
    const int data[25] = {
        2, 1, 3, 2, 1,
        1, 1, 1, 2, 3,
        3, 1, 2, 3, 1,
        2, 1, 3, 1, 2,
        1, 2, 1, 2, 3,
    };
    Board b(5, 5, 3);
    loadBoard(b, data);

    const std::vector<Match> ms = findMatches(b);
    ASSERT_EQ(ms.size(), 2u);
    // 水平扫描在前
    EXPECT_EQ(ms[0].cells.size(), 3u);
    EXPECT_EQ(ms[1].cells.size(), 4u);

    // 并集去重后共 6 格（3 + 4 - 1 个交叉格）
    std::vector<Coord> uniq;
    for (const Match& m : ms) {
        for (const Coord& p : m.cells) {
            bool seen = false;
            for (const Coord& q : uniq) {
                if (q == p) {
                    seen = true;
                    break;
                }
            }
            if (!seen) {
                uniq.push_back(p);
            }
        }
    }
    EXPECT_EQ(uniq.size(), 6u);
}

TEST(MatchFinderTest, EmptyCellsNeverMatch) {
    const int data[9] = {
        0, 0, 0,
        1, 2, 3,
        2, 3, 1,
    };
    Board b(3, 3, 3);
    loadBoard(b, data);

    EXPECT_TRUE(findMatches(b).empty());
    EXPECT_FALSE(hasAnyMatch(b));
}

TEST(MatchFinderTest, DeadlockLatinSquareHasNoMatch) {
    const Board b = makeDeadlockBoard(4);
    EXPECT_FALSE(hasAnyMatch(b));
}
