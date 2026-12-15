#pragma once

#include <vector>

#include "m3/core/board.h"
#include "m3/core/board_rng.h"

namespace m3 {

// 消除后的结算：下落 + 顶部补充。
// 语义：
//   1) 每列内的非空棋子保持原有上下顺序，向下压缩到底部；
//   2) 列顶部空出的格子用 rng 生成的新棋子填满。
// 返回：本次新生成的格子坐标（供 View 层做「从棋盘外掉入」的动画）。
// 复杂度：O(rows * cols)。Core 只产出数据，不碰任何渲染/动画对象。
std::vector<Coord> collapse(Board& board, BoardRng& rng);

}  // namespace m3
