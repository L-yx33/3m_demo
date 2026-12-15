#include <gtest/gtest.h>

#include "m3/core/board.h"
#include "m3/core/board_rng.h"
#include "m3/core/deadlock_detector.h"
#include "m3/core/match_finder.h"
#include "test_support.h"

using namespace m3;      // NOLINT
using namespace m3test;  // NOLINT

TEST(DeadlockDetectorTest, LatinSquareHasNoAvailableMove) {
    EXPECT_FALSE(hasAvailableMove(makeDeadlockBoard(4)));
    EXPECT_FALSE(hasAvailableMove(makeDeadlockBoard(5)));
}

TEST(DeadlockDetectorTest, DetectsKnownMoveOnModifiedLatinSquare) {
    // 拉丁方阵把 (0,2) 从 3 改成 1 → 交换 (0,0) 与 (0,1) 可凑出 2 1 1 1
    const int data[16] = {
        1, 2, 1, 1,
        2, 3, 1, 2,
        3, 1, 2, 3,
        1, 2, 3, 1,
    };
    Board b(4, 4, 3);
    loadBoard(b, data);

    ASSERT_FALSE(hasAnyMatch(b));
    EXPECT_TRUE(hasAvailableMove(b));
}

TEST(DeadlockDetectorTest, ReshuffleTurnsDeadlockIntoPlayableBoard) {
    Board b = makeDeadlockBoard(5);
    ASSERT_FALSE(hasAvailableMove(b));

    BoardRng rng(7u);
    ASSERT_TRUE(reshuffleUntilPlayable(b, rng, 64));
    EXPECT_FALSE(hasAnyMatch(b));
    EXPECT_TRUE(hasAvailableMove(b));
    EXPECT_FALSE(hasEmpty(b));
}

TEST(DeadlockDetectorTest, ReshuffleRejectsBoardWithEmptyCells) {
    Board b = makeDeadlockBoard(4);
    b.set(0, 0, kEmpty);

    BoardRng rng(7u);
    EXPECT_FALSE(reshuffleUntilPlayable(b, rng, 64));
}
