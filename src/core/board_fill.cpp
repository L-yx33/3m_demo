#include "m3/core/board_fill.h"

#include <cstddef>
#include <cstdint>
#include <vector>

#include "m3/core/match_finder.h"

namespace m3 {
namespace {

constexpr int kMaxBanned = 6;  // 上下左右最多 6 种来源，实际去重后 ≤ 6

// 收集「若把 (r,c) 掷成这些颜色之一，会立刻凑成三连」的禁用颜色。
// 只检查已经填好的邻居（空格 kEmpty 会被忽略）。
int collectBanned(const Board& b, int r, int c, PieceType* banned) {
    int n = 0;

    auto add = [&](PieceType t) {
        if (t == kEmpty) {
            return;
        }
        for (int i = 0; i < n; ++i) {
            if (banned[i] == t) {
                return;
            }
        }
        if (n < kMaxBanned) {
            banned[n++] = t;
        }
    };

    const int rows = b.rows();
    const int cols = b.cols();

    // 水平：左两格同色 / 右两格同色 / 左右各一格同色
    if (c >= 2 && b.at(r, c - 1) == b.at(r, c - 2)) {
        add(b.at(r, c - 1));
    }
    if (c + 2 < cols && b.at(r, c + 1) == b.at(r, c + 2)) {
        add(b.at(r, c + 1));
    }
    if (c >= 1 && c + 1 < cols && b.at(r, c - 1) == b.at(r, c + 1)) {
        add(b.at(r, c - 1));
    }
    // 竖直：上两格 / 下两格 / 上下各一格
    if (r >= 2 && b.at(r - 1, c) == b.at(r - 2, c)) {
        add(b.at(r - 1, c));
    }
    if (r + 2 < rows && b.at(r + 1, c) == b.at(r + 2, c)) {
        add(b.at(r + 1, c));
    }
    if (r >= 1 && r + 1 < rows && b.at(r - 1, c) == b.at(r + 1, c)) {
        add(b.at(r - 1, c));
    }
    return n;
}

// 随机取一个不在 banned 中的颜色；全部不可用时退化为随机取（交给下一轮修复）
PieceType pickAllowed(const Board& b, BoardRng& rng, const PieceType* banned, int bannedCount) {
    const std::uint32_t kinds = static_cast<std::uint32_t>(b.pieceKinds());

    for (int tries = 0; tries < static_cast<int>(kinds) * 2; ++tries) {
        const PieceType cand = static_cast<PieceType>(1 + rng.range(kinds));
        bool bad = false;
        for (int i = 0; i < bannedCount; ++i) {
            if (banned[i] == cand) {
                bad = true;
                break;
            }
        }
        if (!bad) {
            return cand;
        }
    }
    // 兜底：线性扫一个可用的
    for (std::uint32_t t = 1; t <= kinds; ++t) {
        const PieceType cand = static_cast<PieceType>(t);
        bool bad = false;
        for (int i = 0; i < bannedCount; ++i) {
            if (banned[i] == cand) {
                bad = true;
                break;
            }
        }
        if (!bad) {
            return cand;
        }
    }
    return static_cast<PieceType>(1 + rng.range(kinds));
}

}  // namespace

void fillWithoutMatches(Board& board, BoardRng& rng) {
    const int rows = board.rows();
    const int cols = board.cols();

    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            PieceType banned[kMaxBanned];
            const int n = collectBanned(board, r, c, banned);
            const PieceType t = pickAllowed(board, rng, banned, n);
            board.set(r, c, t);
        }
    }
}

bool repairMatches(Board& board, BoardRng& rng, int maxPasses) {
    const int rows = board.rows();
    const int cols = board.cols();
    const std::size_t total = board.cells().size();

    for (int pass = 0; pass < maxPasses; ++pass) {
        const std::vector<Match> matches = findMatches(board);
        if (matches.empty()) {
            return true;
        }

        // 标记本轮需要重掷的格子（只动参与匹配的格子，其余保持不动）
        std::vector<unsigned char> dirty(total, 0);
        for (const Match& m : matches) {
            for (const Coord& p : m.cells) {
                dirty[static_cast<std::size_t>(p.row) * static_cast<std::size_t>(cols) +
                      static_cast<std::size_t>(p.col)] = 1;
            }
        }

        for (int r = 0; r < rows; ++r) {
            for (int c = 0; c < cols; ++c) {
                const std::size_t idx =
                    static_cast<std::size_t>(r) * static_cast<std::size_t>(cols) +
                    static_cast<std::size_t>(c);
                if (!dirty[idx]) {
                    continue;
                }
                PieceType banned[kMaxBanned];
                const int n = collectBanned(board, r, c, banned);
                board.set(r, c, pickAllowed(board, rng, banned, n));
            }
        }
    }
    return !hasAnyMatch(board);
}

}  // namespace m3
