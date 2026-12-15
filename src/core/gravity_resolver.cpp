#include "m3/core/gravity_resolver.h"

#include <cstdint>
#include <utility>

namespace m3 {

GravityTrace collapseWithTrace(Board& board, BoardRng& rng) {
    GravityTrace trace;
    const int rows = board.rows();
    const std::uint32_t kinds = static_cast<std::uint32_t>(board.pieceKinds());

    for (int c = 0; c < board.cols(); ++c) {
        int write = rows - 1;  // 下一个可写入的位置（自底向上）

        // 1) 压缩：非空棋子保持上下相对顺序落到底部，同时记录 from -> to 轨迹
        for (int r = rows - 1; r >= 0; --r) {
            const PieceType t = board.at(r, c);
            if (t == kEmpty) {
                continue;
            }
            if (write != r) {
                board.set(write, c, t);
                board.set(r, c, kEmpty);

                FallStep fall;
                fall.fromRow = r;
                fall.fromCol = c;
                fall.toRow = write;
                fall.toCol = c;
                fall.type = t;
                trace.falls.push_back(fall);
            }
            --write;
        }

        // 2) 顶部补充：写入新棋子，并记录生成位置与类型
        for (int r = write; r >= 0; --r) {
            const PieceType t = static_cast<PieceType>(1 + rng.range(kinds));
            board.set(r, c, t);

            SpawnPiece spawn;
            spawn.row = r;
            spawn.col = c;
            spawn.type = t;
            trace.spawns.push_back(spawn);
        }
    }

    return trace;
}

std::vector<Coord> collapse(Board& board, BoardRng& rng) {
    const GravityTrace trace = collapseWithTrace(board, rng);
    std::vector<Coord> spawned;
    spawned.reserve(trace.spawns.size());
    for (const SpawnPiece& s : trace.spawns) {
        spawned.push_back(Coord{s.row, s.col});
    }
    return spawned;
}

}  // namespace m3
