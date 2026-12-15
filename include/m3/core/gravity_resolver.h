#pragma once

#include <vector>

#include "m3/core/board.h"
#include "m3/core/board_rng.h"
#include "m3/core/types.h"

namespace m3 {

// 一轮结算的完整轨迹（供 View 逐轮演出动画；Core 只产出数据，不碰渲染对象）
struct GravityTrace {
    // 下落：按列升序，列内从下到上（先产出靠近底部的那次下落）
    std::vector<FallStep> falls;
    // 顶部补充：按列升序，列内从下到上
    std::vector<SpawnPiece> spawns;
};

// 消除后的结算：每列非空棋子保持原有上下顺序向下压缩到底部，顶部空位用 rng 生成的新棋子填满。
// 返回本轮完整轨迹；board 被原地修改为结算后的状态（无 kEmpty）。
// 复杂度：O(rows * cols)。
GravityTrace collapseWithTrace(Board& board, BoardRng& rng);

// 只关心「新生成格子的坐标」时的便捷接口（= collapseWithTrace 的 spawns 转坐标）
std::vector<Coord> collapse(Board& board, BoardRng& rng);

}  // namespace m3
