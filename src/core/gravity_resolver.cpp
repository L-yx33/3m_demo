#include "m3/core/gravity_resolver.h"

#include <cstdint>
#include <utility>

namespace m3 {

std::vector<Coord> collapse(Board& board, BoardRng& rng) {
    std::vector<Coord> spawned;
    const int rows = board.rows();
    const std::uint32_t kinds = static_cast<std::uint32_t>(board.pieceKinds());

    for (int c = 0; c < board.cols(); ++c) {
        int write = rows - 1;  // 下一个可写入的位置（自底向上）

        // 1) 压缩：非空棋子保持上下相对顺序落到底部
        for (int r = rows - 1; r >= 0; --r) {
            const PieceType t = board.at(r, c);
            if (t == kEmpty) {
                continue;
            }
            if (write != r) {
                board.set(write, c, t);
                board.set(r, c, kEmpty);
            }
            --write;
        }

        // 2) 顶部补充：写入新棋子，并记录坐标供 View 播动画
        for (int r = write; r >= 0; --r) {
            const PieceType t = static_cast<PieceType>(1 + rng.range(kinds));
            board.set(r, c, t);
            spawned.push_back(Coord{r, c});
        }
    }

    return spawned;
}

}  // namespace m3
