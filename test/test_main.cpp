// Core 层自测：刻意不引第三方测试框架（避免多一个网络依赖），
// 用最小断言宏即可覆盖「算法正确性 + 状态一致性 + 可复现性」。
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <vector>

#include "m3/core/board.h"
#include "m3/core/board_fill.h"
#include "m3/core/board_rng.h"
#include "m3/core/deadlock_detector.h"
#include "m3/core/game_session.h"
#include "m3/core/gravity_resolver.h"
#include "m3/core/match_finder.h"

namespace {

int g_total = 0;
int g_failed = 0;

void checkImpl(bool ok, const char* expr, const char* file, int line) {
    ++g_total;
    if (!ok) {
        ++g_failed;
        std::printf("FAIL %s:%d  %s\n", file, line, expr);
    }
}

}  // namespace

// 宏必须在使用点之前定义（textual include，不受命名空间影响）
#define CHECK(expr) checkImpl((expr), #expr, __FILE__, __LINE__)

namespace {

using namespace m3;  // NOLINT

void loadBoard(Board& b, const int* data) {
    std::vector<PieceType>& cells = b.cells();
    for (std::size_t i = 0; i < cells.size(); ++i) {
        cells[i] = static_cast<PieceType>(data[i]);
    }
}

bool hasEmpty(const Board& b) {
    for (PieceType t : b.cells()) {
        if (t == kEmpty) {
            return true;
        }
    }
    return false;
}

// 真死局样本：3 色拉丁方阵 P(r,c) = (r + c) % 3 + 1。
// 每行每列都没有三连，且任意一次相邻交换也都凑不出三连。
// （之前的 2 色棋盘样本是错的：把中心格换给相邻位置会凑出 1 1 1）
Board makeDeadlockBoard(int n) {
    Board b(n, n, 3);
    for (int r = 0; r < n; ++r) {
        for (int c = 0; c < n; ++c) {
            b.set(r, c, static_cast<PieceType>(((r + c) % 3) + 1));
        }
    }
    return b;
}

// ---------------------------------------------------------------- 匹配查找

void testFindMatchesHorizontal() {
    const int data[16] = {
        1, 1, 1, 2,
        2, 1, 2, 3,
        3, 2, 1, 3,
        2, 3, 2, 1,
    };
    Board b(4, 4, 3);
    loadBoard(b, data);

    const std::vector<Match> ms = findMatches(b);
    CHECK(ms.size() == 1);
    if (ms.size() == 1) {
        CHECK(ms[0].type == 1);
        CHECK(ms[0].cells.size() == 3);
        CHECK((ms[0].cells[0] == Coord{0, 0}));
        CHECK((ms[0].cells[2] == Coord{0, 2}));
    }
    CHECK(hasAnyMatch(b));
}

void testFindMatchesVertical() {
    const int data[16] = {
        1, 2, 3, 1,
        2, 2, 1, 3,
        3, 2, 1, 2,
        1, 2, 3, 1,
    };
    Board b(4, 4, 3);
    loadBoard(b, data);

    const std::vector<Match> ms = findMatches(b);
    CHECK(ms.size() == 1);
    if (ms.size() == 1) {
        CHECK(ms[0].type == 2);
        CHECK(ms[0].cells.size() == 4);
        CHECK((ms[0].cells[0] == Coord{0, 1}));
        CHECK((ms[0].cells[3] == Coord{3, 1}));
    }
}

void testNoMatchOnFreshBoard() {
    LevelConfig cfg;
    GameSession s(cfg);
    CHECK(!hasAnyMatch(s.board()));
    CHECK(hasAvailableMove(s.board()));
    CHECK(!hasEmpty(s.board()));
}

// ---------------------------------------------------------------- 死局检测

void testDeadlockBoardHasNoMove() {
    const Board b = makeDeadlockBoard(4);
    CHECK(!hasAnyMatch(b));
    CHECK(!hasAvailableMove(b));
}

void testReshuffleProducesPlayableBoard() {
    Board b = makeDeadlockBoard(5);
    CHECK(!hasAnyMatch(b));
    CHECK(!hasAvailableMove(b));

    BoardRng rng(7u);
    const bool ok = reshuffleUntilPlayable(b, rng, 64);
    CHECK(ok);
    CHECK(!hasAnyMatch(b));
    CHECK(hasAvailableMove(b));
    CHECK(!hasEmpty(b));
}

// ---------------------------------------------------------------- 填充与修复

void testFillWithoutMatches() {
    Board b(8, 8, 4);
    BoardRng rng(42u);
    fillWithoutMatches(b, rng);
    CHECK(!hasAnyMatch(b));
    CHECK(!hasEmpty(b));

    // 同 seed 必可复现
    Board b2(8, 8, 4);
    BoardRng rng2(42u);
    fillWithoutMatches(b2, rng2);
    CHECK(b.cells() == b2.cells());
}

void testRepairMatches() {
    const int data[16] = {
        1, 1, 1, 2,
        2, 3, 1, 2,
        3, 2, 3, 1,
        1, 3, 2, 3,
    };
    Board b(4, 4, 3);
    loadBoard(b, data);
    CHECK(hasAnyMatch(b));

    BoardRng rng(9u);
    const bool ok = repairMatches(b, rng, 64);
    CHECK(ok);
    CHECK(!hasAnyMatch(b));
    CHECK(!hasEmpty(b));
}

// ---------------------------------------------------------------- 下落补充

void testCollapse() {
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

    CHECK(spawned.size() == 2);
    CHECK(b.at(3, 0) == 2);  // 原位 (2,0) 的 2 落到底
    CHECK(b.at(2, 0) == 1);  // 原位 (0,0) 的 1 落在其上
    CHECK(!hasEmpty(b));
    // 没有空洞的列不应被改动
    CHECK(b.at(0, 1) == 1 && b.at(1, 1) == 2 && b.at(2, 1) == 3 && b.at(3, 1) == 1);
}

// ---------------------------------------------------------------- 对局规则

void testDeterministicBySeed() {
    LevelConfig cfg;
    GameSession a(cfg);
    GameSession b(cfg);
    CHECK(a.board().cells() == b.board().cells());

    LevelConfig other = cfg;
    other.seed = 1u;
    GameSession c(other);
    CHECK(!(c.board().cells() == a.board().cells()));
}

void testIllegalSwapKeepsState() {
    LevelConfig cfg;
    GameSession s(cfg);
    const std::vector<PieceType> before = s.board().cells();
    const int movesBefore = s.movesLeft();

    MoveReport r = s.trySwap(Coord{0, 0}, Coord{0, 0});  // 同一格
    CHECK(!r.valid);
    r = s.trySwap(Coord{0, 0}, Coord{2, 2});             // 非相邻
    CHECK(!r.valid);
    r = s.trySwap(Coord{0, 0}, Coord{99, 99});           // 越界
    CHECK(!r.valid);

    CHECK(s.board().cells() == before);
    CHECK(s.movesLeft() == movesBefore);
    CHECK(s.score() == 0);
}

void testSwapRules() {
    LevelConfig cfg;
    GameSession s(cfg);
    const int initialMoves = s.movesLeft();
    const int rows = s.board().rows();
    const int cols = s.board().cols();

    int validMoves = 0;
    int guard = 0;

    while (s.movesLeft() > 0 && guard < 5000) {
        ++guard;
        bool played = false;

        for (int r = 0; r < rows && !played; ++r) {
            for (int c = 0; c < cols && !played; ++c) {
                const Coord targets[2] = {Coord{r, c + 1}, Coord{r + 1, c}};
                for (int k = 0; k < 2 && !played; ++k) {
                    if (!s.board().inBounds(targets[k].row, targets[k].col)) {
                        continue;
                    }
                    const std::vector<PieceType> snapshot = s.board().cells();
                    const int scoreBefore = s.score();
                    const int movesBefore = s.movesLeft();

                    const MoveReport rep =
                        s.trySwap(Coord{r, c}, targets[k]);

                    if (!rep.valid) {
                        // 非法交换：棋盘、分数、步数都不能变
                        CHECK(s.board().cells() == snapshot);
                        CHECK(s.score() == scoreBefore);
                        CHECK(s.movesLeft() == movesBefore);
                        continue;
                    }

                    // 合法交换的结算不变量
                    CHECK(rep.clearedCount > 0);
                    CHECK(rep.cascadeRounds >= 1);
                    CHECK(rep.gainedScore > 0);
                    CHECK(rep.gainedScore == s.score() - scoreBefore);
                    CHECK(s.movesLeft() == movesBefore - 1);
                    CHECK(!hasEmpty(s.board()));          // 结算后棋盘填满
                    CHECK(!hasAnyMatch(s.board()));       // 不留现成匹配
                    CHECK(hasAvailableMove(s.board()));   // 死局已被重排处理
                    ++validMoves;
                    played = true;
                }
            }
        }

        if (!played) {
            break;  // 理论上不该出现（hasAvailableMove 兜底），出现即为 bug
        }
    }

    CHECK(validMoves == initialMoves);
    CHECK(s.movesLeft() == 0);

    // 步数用尽后，任何操作都被忽略
    const std::vector<PieceType> snapshot = s.board().cells();
    const MoveReport after = s.trySwap(Coord{0, 0}, Coord{0, 1});
    CHECK(!after.valid);
    CHECK(s.board().cells() == snapshot);
}

}  // namespace

int main() {
    testFindMatchesHorizontal();
    testFindMatchesVertical();
    testNoMatchOnFreshBoard();
    testDeadlockBoardHasNoMove();
    testReshuffleProducesPlayableBoard();
    testFillWithoutMatches();
    testRepairMatches();
    testCollapse();
    testDeterministicBySeed();
    testIllegalSwapKeepsState();
    testSwapRules();

    std::printf("m3core_test: %d checks, %d failed\n", g_total, g_failed);
    return g_failed == 0 ? 0 : 1;
}
