#include <gtest/gtest.h>

#include "m3/core/deadlock_detector.h"
#include "m3/core/game_session.h"
#include "m3/core/match_finder.h"
#include "test_support.h"

using namespace m3;      // NOLINT
using namespace m3test;  // NOLINT

namespace {

LevelConfig defaultConfig() {
    return LevelConfig{};
}

// 在棋盘上找一次「合法交换」并执行（找不到返回 false 且不改状态）
bool playOneValidMove(GameSession& s) {
    const int rows = s.board().rows();
    const int cols = s.board().cols();
    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            const Coord targets[2] = {Coord{r, c + 1}, Coord{r + 1, c}};
            for (int k = 0; k < 2; ++k) {
                if (!s.board().inBounds(targets[k].row, targets[k].col)) {
                    continue;
                }
                const MoveReport rep = s.trySwap(Coord{r, c}, targets[k]);
                if (rep.valid) {
                    return true;
                }
            }
        }
    }
    return false;
}

}  // namespace

TEST(GameSessionTest, OpeningBoardIsCleanAndPlayable) {
    GameSession s(defaultConfig());
    EXPECT_FALSE(hasAnyMatch(s.board()));
    EXPECT_TRUE(hasAvailableMove(s.board()));
    EXPECT_FALSE(hasEmpty(s.board()));
    EXPECT_EQ(s.score(), 0);
    EXPECT_EQ(s.movesLeft(), defaultConfig().movesLimit);
    EXPECT_FALSE(s.isWin());
    EXPECT_FALSE(s.isOutOfMoves());
}

TEST(GameSessionTest, SameSeedReproducesSameBoard) {
    const LevelConfig cfg = defaultConfig();
    GameSession a(cfg);
    GameSession b(cfg);
    EXPECT_EQ(a.board().cells(), b.board().cells());
}

TEST(GameSessionTest, DifferentSeedGivesDifferentBoard) {
    LevelConfig cfg = defaultConfig();
    cfg.seed = 1u;
    GameSession a(defaultConfig());
    GameSession b(cfg);
    EXPECT_NE(a.board().cells(), b.board().cells());
}

TEST(GameSessionTest, IllegalSwapsKeepStateUntouched) {
    GameSession s(defaultConfig());
    const std::vector<PieceType> before = s.board().cells();
    const int movesBefore = s.movesLeft();

    EXPECT_FALSE(s.trySwap(Coord{0, 0}, Coord{0, 0}).valid);    // 同一格
    EXPECT_FALSE(s.trySwap(Coord{0, 0}, Coord{2, 2}).valid);    // 不相邻
    EXPECT_FALSE(s.trySwap(Coord{0, 0}, Coord{99, 99}).valid);  // 越界
    EXPECT_FALSE(s.trySwap(Coord{-1, 0}, Coord{0, 0}).valid);   // 越界

    EXPECT_EQ(s.board().cells(), before);
    EXPECT_EQ(s.movesLeft(), movesBefore);
    EXPECT_EQ(s.score(), 0);
}

TEST(GameSessionTest, SwapWithoutMatchIsReverted) {
    GameSession s(defaultConfig());
    const int rows = s.board().rows();
    const int cols = s.board().cols();
    int revertedCount = 0;

    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c + 1 < cols; ++c) {
            // 用一份拷贝探测，避免影响原会话
            GameSession probe = s;
            const std::vector<PieceType> snapshot = probe.board().cells();
            const int movesBefore = probe.movesLeft();
            const int scoreBefore = probe.score();

            const MoveReport rep = probe.trySwap(Coord{r, c}, Coord{r, c + 1});
            if (rep.valid) {
                continue;
            }

            ++revertedCount;
            EXPECT_TRUE(rep.swappedBack) << "pair (" << r << "," << c << ")";
            EXPECT_EQ(rep.clearedCount, 0);
            EXPECT_EQ(rep.gainedScore, 0);
            EXPECT_EQ(rep.cascadeRounds, 0);
            EXPECT_TRUE(rep.steps.empty());
            EXPECT_EQ(probe.board().cells(), snapshot);
            EXPECT_EQ(probe.movesLeft(), movesBefore);
            EXPECT_EQ(probe.score(), scoreBefore);
        }
    }
    EXPECT_GT(revertedCount, 0);
}

TEST(GameSessionTest, FullPlaythroughKeepsInvariants) {
    LevelConfig cfg = defaultConfig();
    GameSession s(cfg);
    const int initialMoves = s.movesLeft();

    int validMoves = 0;
    while (s.movesLeft() > 0 && validMoves < 1000) {
        // 找一个合法交换，并顺便检查所有非法对都不改状态
        const int rows = s.board().rows();
        const int cols = s.board().cols();
        bool played = false;

        for (int r = 0; r < rows && !played; ++r) {
            for (int c = 0; c < cols && !played; ++c) {
                const Coord targets[2] = {Coord{r, c + 1}, Coord{r + 1, c}};
                for (int k = 0; k < 2 && !played; ++k) {
                    if (!s.board().inBounds(targets[k].row, targets[k].col)) {
                        continue;
                    }
                    SCOPED_TRACE(::testing::Message()
                                 << "swap (" << r << "," << c << ")-(" << targets[k].row << ","
                                 << targets[k].col << ")");

                    const std::vector<PieceType> snapshot = s.board().cells();
                    const int scoreBefore = s.score();
                    const int movesBefore = s.movesLeft();

                    const MoveReport rep = s.trySwap(Coord{r, c}, targets[k]);

                    if (!rep.valid) {
                        EXPECT_EQ(s.board().cells(), snapshot);
                        EXPECT_EQ(s.score(), scoreBefore);
                        EXPECT_EQ(s.movesLeft(), movesBefore);
                        continue;
                    }

                    EXPECT_GT(rep.clearedCount, 0);
                    EXPECT_GE(rep.cascadeRounds, 1);
                    EXPECT_GT(rep.gainedScore, 0);
                    EXPECT_EQ(rep.gainedScore, s.score() - scoreBefore);
                    EXPECT_EQ(s.movesLeft(), movesBefore - 1);
                    EXPECT_EQ(static_cast<int>(rep.steps.size()), rep.cascadeRounds);
                    EXPECT_FALSE(hasEmpty(s.board()));         // 结算后棋盘填满
                    EXPECT_FALSE(hasAnyMatch(s.board()));      // 不残留现成匹配
                    EXPECT_TRUE(hasAvailableMove(s.board()));  // 死局已被重排处理

                    // 逐轮轨迹的自洽性：
                    // 1) 每轮至少消掉一格、有得分、有匹配记录
                    // 2) clearedCount / gainedScore == 各轮之和
                    // 3) 每轮消除的格数 == 顶部补充的棋子数（消除几个洞就补几个新棋子）
                    // 4) 下落必同列向下；补充格在棋盘内
                    int sumCleared = 0;
                    int sumGained = 0;
                    for (const ClearStep& st : rep.steps) {
                        EXPECT_FALSE(st.matches.empty());
                        EXPECT_GT(st.clearedCells.size(), 0u);
                        EXPECT_GT(st.gainedScore, 0);
                        EXPECT_EQ(st.clearedCells.size(), st.spawns.size());
                        sumCleared += static_cast<int>(st.clearedCells.size());
                        sumGained += st.gainedScore;

                        for (const FallStep& f : st.falls) {
                            EXPECT_EQ(f.fromCol, f.toCol);
                            EXPECT_GT(f.toRow, f.fromRow);
                            EXPECT_LT(f.toRow, rows);
                            EXPECT_NE(f.type, kEmpty);
                        }
                        for (const SpawnPiece& sp : st.spawns) {
                            EXPECT_GE(sp.row, 0);
                            EXPECT_LE(sp.row, rows);
                            EXPECT_TRUE(s.board().inBounds(sp.row, sp.col));
                            EXPECT_NE(sp.type, kEmpty);
                        }
                    }
                    EXPECT_EQ(rep.clearedCount, sumCleared);
                    EXPECT_EQ(rep.gainedScore, sumGained);
                    ++validMoves;
                    played = true;
                }
            }
        }
        ASSERT_TRUE(played);
    }

    EXPECT_EQ(validMoves, initialMoves);
    EXPECT_EQ(s.movesLeft(), 0);
}

TEST(GameSessionTest, MovesExhaustedIgnoresFurtherInput) {
    LevelConfig cfg = defaultConfig();
    cfg.movesLimit = 1;
    cfg.targetScore = 1000000;  // 保证这一局赢不了
    GameSession s(cfg);

    ASSERT_TRUE(playOneValidMove(s));
    EXPECT_EQ(s.movesLeft(), 0);
    EXPECT_TRUE(s.isOutOfMoves());
    EXPECT_FALSE(s.isWin());

    const std::vector<PieceType> snapshot = s.board().cells();
    const int scoreBefore = s.score();
    EXPECT_FALSE(s.trySwap(Coord{0, 0}, Coord{0, 1}).valid);
    EXPECT_EQ(s.board().cells(), snapshot);
    EXPECT_EQ(s.score(), scoreBefore);
}

TEST(GameSessionTest, WinFlagWhenTargetScoreReached) {
    LevelConfig cfg = defaultConfig();
    cfg.targetScore = 1;  // 任何一次有效消除都够
    GameSession s(cfg);

    ASSERT_TRUE(playOneValidMove(s));
    EXPECT_TRUE(s.isWin());
    EXPECT_FALSE(s.isOutOfMoves());
    EXPECT_GE(s.score(), 1);
}

TEST(GameSessionTest, LoadCellsValidatesSize) {
    GameSession s(defaultConfig());

    const std::vector<PieceType> tooSmall(4, 1);
    EXPECT_FALSE(s.loadCells(tooSmall));

    std::vector<PieceType> custom(s.board().cells().size(), 1);
    // 用死局棋盘形状覆盖（值域 1..3，符合 pieceKinds = 4）
    for (int r = 0; r < s.board().rows(); ++r) {
        for (int c = 0; c < s.board().cols(); ++c) {
            custom[static_cast<std::size_t>(r) * static_cast<std::size_t>(s.board().cols()) +
                   static_cast<std::size_t>(c)] = static_cast<PieceType>(((r + c) % 3) + 1);
        }
    }
    ASSERT_TRUE(s.loadCells(custom));
    EXPECT_EQ(s.board().cells(), custom);
}
