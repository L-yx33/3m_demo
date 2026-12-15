#include "m3/core/deadlock_detector.h"

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "m3/core/board_fill.h"
#include "m3/core/match_finder.h"

namespace m3 {

bool hasAvailableMove(const Board& board) {
    // 拷贝一份棋盘做暴力试换：8x8 只有 64 字节，拷贝成本可忽略，
    // 好处是不必在 Board 上暴露「临时交换 / 回滚」接口。
    Board copy = board;
    const int rows = copy.rows();
    const int cols = copy.cols();

    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            if (c + 1 < cols) {
                copy.swapCells(r, c, r, c + 1);
                const bool ok = hasAnyMatch(copy);
                copy.swapCells(r, c, r, c + 1);
                if (ok) {
                    return true;
                }
            }
            if (r + 1 < rows) {
                copy.swapCells(r, c, r + 1, c);
                const bool ok = hasAnyMatch(copy);
                copy.swapCells(r, c, r + 1, c);
                if (ok) {
                    return true;
                }
            }
        }
    }
    return false;
}

bool reshuffleUntilPlayable(Board& board, BoardRng& rng, int maxAttempts) {
    std::vector<PieceType>& cells = board.cells();

    // 前置条件检查：棋盘必须已填满
    for (PieceType t : cells) {
        if (t == kEmpty) {
            return false;
        }
    }

    if (maxAttempts <= 0) {
        maxAttempts = 1;
    }

    for (int attempt = 0; attempt < maxAttempts; ++attempt) {
        // 1) Fisher–Yates 洗牌（原地、等概率）
        for (std::size_t i = cells.size(); i > 1; --i) {
            const std::uint32_t bound = static_cast<std::uint32_t>(i);
            const std::size_t j = static_cast<std::size_t>(rng.range(bound));
            std::swap(cells[i - 1], cells[j]);
        }
        // 2) 洗牌后必然产生新的现成匹配 → 做局部修复（只重掷参与匹配的格子）
        if (!repairMatches(board, rng, 16)) {
            continue;
        }
        // 3) 还要有一步可走
        if (hasAvailableMove(board)) {
            return true;
        }
    }
    return false;
}

}  // namespace m3
