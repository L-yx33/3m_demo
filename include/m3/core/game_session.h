#pragma once

#include <cstdint>
#include <vector>

#include "m3/core/board.h"
#include "m3/core/board_rng.h"
#include "m3/core/types.h"

namespace m3 {

// 关卡配置：纯数据，后续由 JSON 配置加载器填充（见 docs/design/board-core.md）。
struct LevelConfig {
    int rows = 8;
    int cols = 8;
    int pieceKinds = 4;   // 必须 >= 3
    int movesLimit = 20;
    int targetScore = 3000;
    std::uint32_t seed = 20260701u;  // 关卡种子：决定初始棋盘与全部补充棋子
};

// 一轮连锁的完整轨迹：View 拿它逐轮演「消除 → 下落 → 补充」
struct ClearStep {
    std::vector<Match> matches;        // 本轮消掉的匹配（坐标为本轮开始时棋盘上的位置）
    std::vector<Coord> clearedCells;   // 去重后的消除格（行优先顺序）
    std::vector<FallStep> falls;       // 下落：from -> to（同列向下）
    std::vector<SpawnPiece> spawns;    // 顶部新生成的棋子
    int gainedScore = 0;               // 本轮得分
};

// 一次交换尝试的结算报告：Core 产出，View 据此逐轮播动画，HUD 据此刷新分数。
// 字段只增不改：View 不持有 Board 内部指针，只消费这份报告。
struct MoveReport {
    bool valid = false;        // 交换是否成立（不成立表示非法交换，已撤销）
    bool swappedBack = false;  // 是否发生过「撤销非法交换」
    int cascadeRounds = 0;     // 连锁轮数（1 = 只消一轮）
    int clearedCount = 0;      // 本回合消除的总格数（按格子并集去重）
    int gainedScore = 0;       // 本回合得分
    std::vector<ClearStep> steps;  // 每一轮连锁的完整轨迹，按发生顺序
    bool reshuffled = false;   // 结算后是否触发过死局重排
};

// 一局游戏的数据模型（唯一规则入口）。
// 设计要点：
//   - 不依赖 cocos2d，可独立单测；
//   - 「玩家操作 → 结算」是纯函数式的数据变换：给同一个 seed 和同一串操作，
//     服务端可复算出同一个分数；
//   - 不做任何阻塞 IO / 全局状态 / 单例。
class GameSession {
public:
    explicit GameSession(const LevelConfig& cfg);

    const Board& board() const { return board_; }
    int score() const { return score_; }
    int movesLeft() const { return movesLeft_; }
    int targetScore() const { return cfg_.targetScore; }
    bool isWin() const { return score_ >= cfg_.targetScore; }
    bool isOutOfMoves() const { return movesLeft_ <= 0 && !isWin(); }

    // 玩家请求交换相邻两格：校验 → 交换 → 连锁消除/下落/补充 → 计分 → 死局处理。
    // 非法输入（越界 / 不相邻 / 步数已用尽）只返回 valid=false，不改变任何状态。
    MoveReport trySwap(Coord a, Coord b);

    // 直接载入指定棋盘（跳过随机初始化），用于关卡自定义布局。
    // 返回 false 表示 cells 尺寸与棋盘不匹配。
    bool loadCells(const std::vector<PieceType>& cells);

private:
    void initBoard_();
    // 去重收集本轮要消除的格子（行优先顺序）；L/T 形交叉格只算一次
    static std::vector<Coord> collectClearedCells(const std::vector<Match>& matches,
                                                  const Board& board);

    LevelConfig cfg_;
    Board board_;
    BoardRng rng_;
    int score_ = 0;
    int movesLeft_ = 0;
};

}  // namespace m3
