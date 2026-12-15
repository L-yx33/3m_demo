#include <gtest/gtest.h>

#include "m3/core/board.h"
#include "test_support.h"

using namespace m3;      // NOLINT
using namespace m3test;  // NOLINT

TEST(BoardTest, DimensionsAndBounds) {
    const Board b(4, 5, 3);
    EXPECT_EQ(b.rows(), 4);
    EXPECT_EQ(b.cols(), 5);
    EXPECT_EQ(b.pieceKinds(), 3);
    EXPECT_EQ(b.cells().size(), 20u);

    EXPECT_TRUE(b.inBounds(0, 0));
    EXPECT_TRUE(b.inBounds(3, 4));
    EXPECT_FALSE(b.inBounds(-1, 0));
    EXPECT_FALSE(b.inBounds(0, -1));
    EXPECT_FALSE(b.inBounds(4, 0));
    EXPECT_FALSE(b.inBounds(0, 5));
}

TEST(BoardTest, NewBoardIsEmptyAndSetAtRoundTrip) {
    Board b(3, 3, 3);
    for (PieceType t : b.cells()) {
        EXPECT_EQ(t, kEmpty);
    }

    b.set(1, 2, 3);
    EXPECT_EQ(b.at(1, 2), 3);
    // 行优先存储：index = row * cols + col
    EXPECT_EQ(b.cells()[1 * 3 + 2], 3);
}

TEST(BoardTest, SwapAdjacentSucceeds) {
    Board b(3, 3, 3);
    b.set(1, 1, 1);
    b.set(1, 2, 2);

    EXPECT_TRUE(b.swapCells(1, 1, 1, 2));  // 左右相邻
    EXPECT_EQ(b.at(1, 1), 2);
    EXPECT_EQ(b.at(1, 2), 1);

    EXPECT_TRUE(b.swapCells(1, 1, 2, 1));  // 上下相邻
    EXPECT_EQ(b.at(1, 1), kEmpty);
    EXPECT_EQ(b.at(2, 1), 2);
}

TEST(BoardTest, SwapRejectsIllegalPairsAndKeepsContent) {
    Board b(3, 3, 3);
    b.set(0, 0, 1);
    b.set(1, 1, 2);
    b.set(2, 2, 3);
    const std::vector<PieceType> before = b.cells();

    EXPECT_FALSE(b.swapCells(0, 0, 0, 2));  // 不相邻（隔一格）
    EXPECT_FALSE(b.swapCells(0, 0, 1, 1));  // 对角
    EXPECT_FALSE(b.swapCells(0, 0, 0, 0));  // 同一格
    EXPECT_FALSE(b.swapCells(0, 0, 9, 9));  // 越界
    EXPECT_FALSE(b.swapCells(-1, 0, 0, 0)); // 越界

    EXPECT_EQ(b.cells(), before);
}
