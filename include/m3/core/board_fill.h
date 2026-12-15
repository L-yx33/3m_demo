#pragma once

#include "m3/core/board.h"
#include "m3/core/board_rng.h"

namespace m3 {

// 逐格「拒绝式」随机填充：行优先遍历，每格从 1..pieceKinds 中随机取一个
// 不会与左两格 / 上两格凑成三连的类型。
// 前置条件：pieceKinds >= 3（每格最多被禁 2 种，因此一定存在可选类型）。
// 后置条件：棋盘被填满，且 !hasAnyMatch(board)。
// 相比「随机填满 → 检查 → 重来」的拒绝采样：单次成功率 100%，与棋盘尺寸无关。
void fillWithoutMatches(Board& board, BoardRng& rng);

// 把棋盘上「现成匹配」的格子重新掷色（只动参与匹配的格子），最多重复 maxPasses 轮。
// 返回：是否最终达到 !hasAnyMatch(board)。
// 用途：洗牌后必然产生新的现成匹配，用本函数做局部修复，避免整盘重来。
bool repairMatches(Board& board, BoardRng& rng, int maxPasses = 64);

}  // namespace m3
