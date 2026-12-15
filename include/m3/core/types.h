#pragma once

#include <cstdint>
#include <vector>

namespace m3 {

// 棋子类型：0 = 空格（刚被消掉、尚未下落补充），1..N = 一种棋子
using PieceType = std::uint8_t;

constexpr PieceType kEmpty = 0;

struct Coord {
    int row = 0;
    int col = 0;

    bool operator==(const Coord& o) const { return row == o.row && col == o.col; }
    bool operator!=(const Coord& o) const { return !(*this == o); }
};

// 一组「长度 >= 3」的同色连段。
// 注意：L / T 形会让一个格子同时出现在水平 Match 和竖直 Match 里，
// 结算时按「格子的并集」处理（见 GameSession::clearedCellCount）。
struct Match {
    std::vector<Coord> cells;
    PieceType type = kEmpty;
};

}  // namespace m3
