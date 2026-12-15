# m3core 接口文档（Core 层公开接口）

> 对应 JD：「参与 iOS/Android 游戏的设计与实现，编写接口文档」。
> 头文件位于 `include/m3/core/`，实现位于 `src/core/`。
> 通用约定：**不抛异常**；用户输入错误用返回值表达；`assert` 只用于程序员错误。
> 全部接口均为**单线程**使用（渲染线程调用），不保证线程安全。

## 1. `m3/core/types.h`

| 符号 | 说明 |
| --- | --- |
| `using PieceType = uint8_t` | `0` = `kEmpty` 空格；`1..N` = 棋子类型 |
| `constexpr PieceType kEmpty` | 空格标记 |
| `struct Coord { int row, col; }` | 格子坐标，行向下增长；支持 `==` / `!=` |
| `struct Match { std::vector<Coord> cells; PieceType type; }` | 一段长度 ≥ 3 的同色连段 |
| `struct FallStep { fromRow, fromCol, toRow, toCol, type }` | 一次下落（同列向下）；只记真正发生位移的棋子 |
| `struct SpawnPiece { row, col, type }` | 顶部新生成的棋子 |

## 2. `m3/core/board.h` — `class Board`

| 方法 | 前置条件 | 后置 / 返回 |
| --- | --- | --- |
| `Board(int rows, int cols, int pieceKinds)` | `rows>0 && cols>0 && pieceKinds>0` | 全部格子为 `kEmpty` |
| `int rows() / cols() / pieceKinds() const` | — | 尺寸与棋子种类数 |
| `bool inBounds(int r, int c) const` | — | 是否在界内 |
| `PieceType at(int r, int c) const` | `inBounds(r,c)` | 该格内容 |
| `void set(int r, int c, PieceType t)` | `inBounds(r,c)` | 写入该格 |
| `bool swapCells(int r1,int c1,int r2,int c2)` | — | 越界或不相邻（曼哈顿距离 ≠ 1）返回 `false` 且不改动；否则交换并返回 `true` |
| `cells()`（const / 非 const） | — | 行优先一维数组，`index = row*cols + col` |

## 3. `m3/core/board_rng.h` — `class BoardRng`

| 方法 | 说明 |
| --- | --- |
| `explicit BoardRng(uint32_t seed = 0x9E3779B9u)` | `seed == 0` 时自动替换为非零常量（xorshift 零态不自恢复） |
| `uint32_t next()` | xorshift32，返回下一个随机值 |
| `uint32_t range(uint32_t bound)` | `[0, bound)`；`bound == 0` 返回 0 |

**保证**：同一 `seed` + 同一调用序列 ⇒ 同一结果序列（跨平台，无 `std::rand`）。

## 4. `m3/core/match_finder.h`

| 函数 | 说明 |
| --- | --- |
| `std::vector<Match> findMatches(const Board&)` | 找出所有长度 ≥ 3 的同色连段。输出顺序确定：先水平（按行升序），再竖直（按列升序）。`kEmpty` 不参与匹配。复杂度 `O(rows*cols)`。 |
| `bool hasAnyMatch(const Board&)` | 是否至少存在一处匹配。当前实现复用 `findMatches`（有一次 `vector` 分配）。 |

## 5. `m3/core/gravity_resolver.h`

| 函数 / 类型 | 说明 |
| --- | --- |
| `struct GravityTrace { std::vector<FallStep> falls; std::vector<SpawnPiece> spawns; }` | 一轮下落+补充的完整轨迹。`falls`：按列升序、列内从下到上；`spawns`：按列升序、列内从下到上 |
| `GravityTrace collapseWithTrace(Board&, BoardRng&)` | 每列：非空棋子保持相对顺序向下压缩到底部；顶部空位用 `rng` 新棋子填满。返回本轮轨迹。复杂度 `O(rows*cols)`。**后置条件**：棋盘无 `kEmpty` |
| `std::vector<Coord> collapse(Board&, BoardRng&)` | 便捷接口：只要新生成格子的坐标（= `collapseWithTrace` 的 `spawns` 转坐标） |

## 6. `m3/core/deadlock_detector.h`

| 函数 | 说明 |
| --- | --- |
| `bool hasAvailableMove(const Board&)` | 是否存在至少一次相邻交换能产生 ≥ 3 匹配。暴力枚举右/下相邻对。前置条件：棋盘已填满。 |
| `bool reshuffleUntilPlayable(Board&, BoardRng&, int maxAttempts = 64)` | Fisher–Yates 洗牌直到「无现成匹配 且 有可走步」。返回是否成功；含 `kEmpty` 时直接返回 `false`。 |

## 7. `m3/core/game_session.h`

### `struct LevelConfig`

`rows = 8`，`cols = 8`，`pieceKinds = 4`（需 ≥ 3），`movesLimit = 20`，
`targetScore = 3000`，`seed = 20260701u`。

### `struct ClearStep`

| 字段 | 含义 |
| --- | --- |
| `std::vector<Match> matches` | 本轮消掉的匹配（坐标为本轮开始时棋盘上的位置） |
| `std::vector<Coord> clearedCells` | 去重后的消除格（行优先顺序）；L/T 形交叉格只算一次 |
| `std::vector<FallStep> falls` | 本轮下落轨迹 `from → to`（同列向下，只含位移过的棋子） |
| `std::vector<SpawnPiece> spawns` | 本轮顶部新生成的棋子 |
| `int gainedScore` | 本轮得分 = `clearedCells.size() * 10 * 连锁轮数` |

### `struct MoveReport`

| 字段 | 含义 |
| --- | --- |
| `bool valid` | 交换是否成立；`false` 表示非法交换且已撤销 |
| `bool swappedBack` | 是否发生过撤销非法交换 |
| `int cascadeRounds` | 连锁轮数（1 = 只消一轮）= `steps.size()` |
| `int clearedCount` | 本回合消除的总格数（按格子并集去重）= Σ `steps[i].clearedCells.size()` |
| `int gainedScore` | 本回合得分 = Σ `steps[i].gainedScore` |
| `std::vector<ClearStep> steps` | 每一轮连锁的完整轨迹，按发生顺序 → View 逐轮演出「消除→下落→补充」 |
| `bool reshuffled` | 结算后是否成功触发死局重排 |

### `class GameSession`

| 方法 | 前置条件 | 返回 / 后置 |
| --- | --- | --- |
| `explicit GameSession(const LevelConfig&)` | `rows>=3 && cols>=3 && pieceKinds>=3` | 开局棋盘：无现成匹配且有可走步（`score = 0`, `movesLeft = movesLimit`） |
| `const Board& board() const` | — | 当前棋盘（只读） |
| `int score() const` | — | 当前分数 |
| `int movesLeft() const` | — | 剩余步数 |
| `int targetScore() const` | — | 目标分 |
| `bool isWin() const` | — | `score >= targetScore` |
| `bool isOutOfMoves() const` | — | `movesLeft <= 0 && !isWin()` |
| `MoveReport trySwap(Coord a, Coord b)` | — | 见 §3.1 流程。非法输入（越界/非相邻/步数耗尽）返回 `valid=false` 且**状态零变化** |
| `bool loadCells(const std::vector<PieceType>& cells)` | — | 尺寸匹配则载入并返回 `true`；否则 `false` 且不改动。**不做**规则校验（调用方保证是合法布局） |

## 8. `m3/core/board_fill.h`

| 函数 | 说明 |
| --- | --- |
| `void fillWithoutMatches(Board&, BoardRng&)` | 逐格拒绝式随机填充：行优先遍历，每格从 `1..pieceKinds` 中随机取一个不会与左两格 / 上两格构成三连的类型。**前置条件** `pieceKinds >= 3`。**后置条件** 棋盘填满且 `!hasAnyMatch(board)`。单次成功率 100%（不靠重试赌概率）。 |
| `bool repairMatches(Board&, BoardRng&, int maxPasses = 64)` | 把「现成匹配」的格子重新掷色（只动参与匹配的格子），最多 `maxPasses` 轮。返回是否最终无现成匹配。用途：洗牌后做局部修复。 |

## 9. 契约与保证（给表现层 / 服务端实现者）

1. **确定性**：同 `LevelConfig::seed` + 同操作序列 ⇒ 同 `MoveReport` 序列与同分数；
2. **无副作用**：非法的 `trySwap` / 非法的 `loadCells` 不改变任何状态；
3. **结算完成态**：`trySwap` 返回后，棋盘必然「填满、无现成匹配、至少一步可走（除非重排失败）」；
   且 `steps` 各轮满足：`matches` 非空、`clearedCells.size() == spawns.size()`、下落必同列且 `toRow > fromRow`；
   `clearedCount == Σ clearedCells.size()`、`gainedScore == Σ gainedScore`、`cascadeRounds == steps.size()`；
4. **不含渲染**：Core 不创建、不持有任何 `cocos2d::Node` / `Action` / 纹理对象；
5. **不抛异常**：任何用户层面错误都以返回值表达。

## 8. `m3/util/object_pool.h` — `class ObjectPool<T>`（纯 C++，引擎无关）

| 方法 | 说明 |
| --- | --- |
| `ObjectPool(Factory, Reset = {}, Destroy = {})` | 三个回调均可省（`Reset` / `Destroy` 可为空） |
| `T* acquire()` | 借出对象：优先复用空闲对象，池空才调 `Factory` 新建 |
| `void release(T* obj)` | 归还对象：先调 `Reset` 清脏状态，再入空闲表；`nullptr` 是安全空操作 |
| `void clear()` | 销毁空闲对象（已借出的不受影响）；析构函数会调用 |
| `freeCount() / createdCount() / reusedCount() const` | 统计：当前空闲数 / 累计新建数 / 累计复用数（验证池是否真的生效） |

**约定**：非线程安全（主线程使用）；析构只销毁池内空闲对象。
引擎层用法：`DrawNode::create()` 返回 autorelease 对象，工厂里 `retain()`、销毁回调里 `release()` 维持生命期；
`addChild` / `removeFromParent` 各加减一次引用计数。
