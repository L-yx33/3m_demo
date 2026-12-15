#include <gtest/gtest.h>

#include "m3/core/board.h"
#include "m3/core/board_fill.h"
#include "m3/core/board_rng.h"
#include "m3/core/match_finder.h"
#include "test_support.h"

using namespace m3;      // NOLINT
using namespace m3test;  // NOLINT

TEST(BoardFillTest, FillWithoutMatchesProducesCleanBoard) {
    Board b(8, 8, 4);
    BoardRng rng(42u);
    fillWithoutMatches(b, rng);

    EXPECT_FALSE(hasAnyMatch(b));
    EXPECT_FALSE(hasEmpty(b));

    for (PieceType t : b.cells()) {
        EXPECT_GE(t, 1);
        EXPECT_LE(t, 4);
    }
}

TEST(BoardFillTest, FillWithoutMatchesIsDeterministic) {
    Board a(8, 8, 4);
    Board b(8, 8, 4);
    BoardRng ra(42u);
    BoardRng rb(42u);
    fillWithoutMatches(a, ra);
    fillWithoutMatches(b, rb);

    EXPECT_EQ(a.cells(), b.cells());
}

TEST(BoardFillTest, WorksWithMinimalThreeKinds) {
    Board b(6, 6, 3);
    BoardRng rng(7u);
    fillWithoutMatches(b, rng);

    EXPECT_FALSE(hasAnyMatch(b));
    EXPECT_FALSE(hasEmpty(b));
    for (PieceType t : b.cells()) {
        EXPECT_GE(t, 1);
        EXPECT_LE(t, 3);
    }
}

TEST(BoardFillTest, RepairMatchesFixesExistingMatches) {
    const int data[16] = {
        1, 1, 1, 2,
        2, 3, 1, 2,
        3, 2, 3, 1,
        1, 3, 2, 3,
    };
    Board b(4, 4, 3);
    loadBoard(b, data);
    ASSERT_TRUE(hasAnyMatch(b));

    BoardRng rng(9u);
    EXPECT_TRUE(repairMatches(b, rng, 64));
    EXPECT_FALSE(hasAnyMatch(b));
    EXPECT_FALSE(hasEmpty(b));
}

TEST(BoardFillTest, RepairMatchesIsNoopOnCleanBoard) {
    Board b = makeDeadlockBoard(4);
    const std::vector<PieceType> before = b.cells();
    ASSERT_FALSE(hasAnyMatch(b));

    BoardRng rng(9u);
    EXPECT_TRUE(repairMatches(b, rng, 64));
    EXPECT_EQ(b.cells(), before);
}
