#include "m3/core/game_session.h"

#include <cassert>
#include <cstddef>
#include <utility>

#include "m3/core/deadlock_detector.h"
#include "m3/core/board_fill.h"
#include "m3/core/gravity_resolver.h"
#include "m3/core/match_finder.h"

namespace m3 {
namespace {

constexpr int kMaxCascadeRounds = 128;  // 安全阀：防止异常配置下无限连锁
constexpr int kScorePerCell = 10;       // 每消除一格的基础分（连击倍率另乘）
constexpr int kInitAttempts = 32;       // 开局重试次数（拒绝式填充下单次成功率很高）

int manhattan(const Coord& a, const Coord& b) {
    const int dr = a.row - b.row;
    const int dc = a.col - b.col;
    return (dr < 0 ? -dr : dr) + (dc < 0 ? -dc : dc);
}

}  // namespace

GameSession::GameSession(const LevelConfig& cfg)
    : cfg_(cfg),
      board_(cfg.rows, cfg.cols, cfg.pieceKinds),
      rng_(cfg.seed),
      score_(0),
      movesLeft_(cfg.movesLimit) {
    assert(cfg.rows >= 3 && cfg.cols >= 3);
    assert(cfg.pieceKinds >= 3);  // 少于 3 种棋子时几乎无法保证「无初始匹配且有解」
    initBoard_();
}

void GameSession::initBoard_() {
    // 目标：开局既没有现成匹配（否则一进来就自动消），也至少有一手可走。
    // 用拒绝式填充保证「无现成匹配」是 100% 命中，不必靠重试赌运气；
    // 只需重试「有没有可走步」这一项（概率很高，32 次足够）。
    for (int attempt = 0; attempt < kInitAttempts; ++attempt) {
        fillWithoutMatches(board_, rng_);
        if (hasAvailableMove(board_)) {
            return;
        }
    }
    // 兜底：极端配置（棋子种类太少 / 棋盘太小）下先填充再做死局重排
    fillWithoutMatches(board_, rng_);
    reshuffleUntilPlayable(board_, rng_);
}

std::vector<Coord> GameSession::collectClearedCells(const std::vector<Match>& matches,
                                                     const Board& board) {
    // L/T 形会让同一格出现在多个 Match 里，必须按格子并集去重
    const std::size_t total = board.cells().size();
    std::vector<unsigned char> seen(total, 0);
    std::vector<Coord> cells;

    for (const Match& m : matches) {
        for (const Coord& p : m.cells) {
            const std::size_t idx =
                static_cast<std::size_t>(p.row) * static_cast<std::size_t>(board.cols()) +
                static_cast<std::size_t>(p.col);
            if (!seen[idx]) {
                seen[idx] = 1;
                cells.push_back(p);
            }
        }
    }
    return cells;
}

MoveReport GameSession::trySwap(Coord a, Coord b) {
    MoveReport report;

    // ---- 1) 前置校验：任何非法输入都不得改变状态 ----
    if (movesLeft_ <= 0) {
        return report;  // 步数耗尽：忽略操作
    }
    if (!board_.inBounds(a.row, a.col) || !board_.inBounds(b.row, b.col)) {
        return report;
    }
    if (manhattan(a, b) != 1) {
        return report;  // 非相邻
    }

    // ---- 2) 试换：不产生匹配则撤销 ----
    board_.swapCells(a.row, a.col, b.row, b.col);
    if (!hasAnyMatch(board_)) {
        board_.swapCells(a.row, a.col, b.row, b.col);
        report.swappedBack = true;
        return report;
    }

    report.valid = true;
    --movesLeft_;

    // ---- 3) 连锁结算：消除 → 下落补充 → 再看有没有新的匹配；
    //         每一轮都把完整轨迹（消了哪些格 / 哪些棋子从哪落到哪 / 新生成了什么）记进 ClearStep ----
    for (int round = 0; round < kMaxCascadeRounds; ++round) {
        ClearStep step;
        step.matches = findMatches(board_);
        if (step.matches.empty()) {
            break;
        }

        step.clearedCells = collectClearedCells(step.matches, board_);
        const int combo = round + 1;
        const int cleared = static_cast<int>(step.clearedCells.size());
        step.gainedScore = cleared * kScorePerCell * combo;

        report.clearedCount += cleared;
        report.gainedScore += step.gainedScore;
        report.cascadeRounds = combo;
        score_ += step.gainedScore;

        for (const Coord& p : step.clearedCells) {
            board_.set(p.row, p.col, kEmpty);
        }
        GravityTrace trace = collapseWithTrace(board_, rng_);
        step.falls = std::move(trace.falls);
        step.spawns = std::move(trace.spawns);

        report.steps.push_back(std::move(step));
    }

    // ---- 4) 死局处理：无可用步则重排 ----
    if (!hasAvailableMove(board_)) {
        report.reshuffled = reshuffleUntilPlayable(board_, rng_);
    }

    return report;
}

bool GameSession::loadCells(const std::vector<PieceType>& cells) {
    if (cells.size() != board_.cells().size()) {
        return false;
    }
    board_.cells() = cells;
    return true;
}

}  // namespace m3
