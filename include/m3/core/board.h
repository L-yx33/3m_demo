#pragma once

#include <cstddef>
#include <vector>

#include "m3/core/types.h"

namespace m3 {

// 棋盘数据模型：只管「格子里是什么、怎么存取」，不含任何玩法规则。
// 约定：
//   - 行优先存储，index = row * cols() + col
//   - 纯 C++，不 include 任何 cocos2d 头文件（Core 层要能脱离引擎单测 / 搬服务端）
class Board {
public:
    Board(int rows, int cols, int pieceKinds);

    int rows() const { return rows_; }
    int cols() const { return cols_; }
    int pieceKinds() const { return pieceKinds_; }

    bool inBounds(int r, int c) const {
        return r >= 0 && r < rows_ && c >= 0 && c < cols_;
    }

    PieceType at(int r, int c) const {
        return cells_[static_cast<std::size_t>(r) * static_cast<std::size_t>(cols_) +
                       static_cast<std::size_t>(c)];
    }

    // 前置条件：inBounds(r, c)
    void set(int r, int c, PieceType t);

    // 仅当两格相邻（上下或左右，曼哈顿距离为 1）才交换。
    // 返回：是否真的发生交换
    bool swapCells(int r1, int c1, int r2, int c2);

    const std::vector<PieceType>& cells() const { return cells_; }
    std::vector<PieceType>& cells() { return cells_; }

private:
    int rows_ = 0;
    int cols_ = 0;
    int pieceKinds_ = 0;
    std::vector<PieceType> cells_;
};

}  // namespace m3
