#pragma once

// 各测试文件共用的夹具与小工具（不做任何断言，只造数据）

#include <cstddef>
#include <vector>

#include "m3/core/board.h"
#include "m3/core/game_session.h"
#include "m3/core/types.h"

namespace m3test {

// 用一维数组（行优先）整体覆盖棋盘内容
inline void loadBoard(m3::Board& b, const int* data) {
    std::vector<m3::PieceType>& cells = b.cells();
    for (std::size_t i = 0; i < cells.size(); ++i) {
        cells[i] = static_cast<m3::PieceType>(data[i]);
    }
}

inline bool hasEmpty(const m3::Board& b) {
    for (m3::PieceType t : b.cells()) {
        if (t == m3::kEmpty) {
            return true;
        }
    }
    return false;
}

// 真死局样本：3 色拉丁方阵 P(r,c) = (r + c) % 3 + 1
// 每行每列均无三连，且任意一次相邻交换都凑不出三连。
// 注意：2 色棋盘不是死局（中心格换给相邻位置会凑出 1 1 1）。
inline m3::Board makeDeadlockBoard(int n) {
    m3::Board b(n, n, 3);
    for (int r = 0; r < n; ++r) {
        for (int c = 0; c < n; ++c) {
            b.set(r, c, static_cast<m3::PieceType>(((r + c) % 3) + 1));
        }
    }
    return b;
}

}  // namespace m3test
