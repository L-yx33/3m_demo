#pragma once

#include <vector>

#include "m3/core/board.h"
#include "m3/core/types.h"

namespace m3 {

// 找出棋盘上所有「长度 >= 3」的同色连段。
// 输出顺序是确定的：先按行升序扫描出垂直无关的水平连段，再按列升序扫描竖直连段；
// 因此便于单测断言，也便于服务端与客户端逐条比对。
// 复杂度：O(rows * cols)。空格（kEmpty）不参与匹配。
std::vector<Match> findMatches(const Board& board);

// 是否存在至少一处匹配（用于判断一次交换是否有效）。
// 注意：目前直接复用 findMatches（有一次 vector 分配），
// 是否值得做「早退 + 无分配」版本要等 profiling 数据说话，见 docs/perf/optimization-report.md。
bool hasAnyMatch(const Board& board);

}  // namespace m3
