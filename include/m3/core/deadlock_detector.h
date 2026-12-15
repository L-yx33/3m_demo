#pragma once

#include "m3/core/board.h"
#include "m3/core/board_rng.h"

namespace m3 {

// 是否还存在「至少一次相邻交换能产生 >= 3 匹配」的走法。
// 实现：暴力枚举所有相邻对（8x8 最多 112 次交换），每次交换后检测一次匹配。
// 为什么不做「只检查受影响行列」的提前优化：正确性优先，且是否值得优化
// 必须由 profiling 证明（见 docs/perf/optimization-report.md）。
// 前置条件：棋盘已填满（无 kEmpty）。
bool hasAvailableMove(const Board& board);

// 死局重排：Fisher–Yates 洗牌 + 局部修复现成匹配，直到「没有现成匹配」且「至少有一步可走」。
// 返回：是否在 maxAttempts 次内洗牌成功（false 表示放弃，交由上层重开/换种子）。
// 前置条件：棋盘已填满（含 kEmpty 时直接返回 false）。
bool reshuffleUntilPlayable(Board& board, BoardRng& rng, int maxAttempts = 64);

}  // namespace m3
