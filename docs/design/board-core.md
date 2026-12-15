# Board 子系统设计文档（Core 层）

> 对应 JD：「能够较好地独立完成子系统或者模块的设计工作，编写设计文档」。

## 1. 职责边界

**做**：棋盘数据模型、匹配查找、下落补充、死局检测与重排、一局游戏的状态机（步数/分数/输赢）。

**不做**：渲染、动画、输入、音效、存档、联网。这些都在 `Classes/` 里，通过 `MoveReport` 单向取数据。

## 2. 数据结构

| 类型 | 说明 |
| --- | --- |
| `PieceType = uint8_t` | `0` = 空格（已消除、未补充），`1..N` = 一种棋子（`N ≤ 255`） |
| `Coord{row, col}` | 行、列（0 起始，行向下增长） |
| `Board` | 行优先 `std::vector<PieceType>`，`index = row * cols + col`；只提供 `at/set/swapCells` |
| `Match{cells, type}` | 一段长度 ≥ 3 的同色连段 |
| `BoardRng` | xorshift32 确定性随机源 |
| `LevelConfig` | `rows / cols / pieceKinds / movesLimit / targetScore / seed` |
| `MoveReport` | 一次交换的结算结果，View 只读这份报告 |
| `ClearStep` | 一轮连锁的完整轨迹：matches / clearedCells / falls / spawns / gainedScore |
| `FallStep{fromRow,fromCol,toRow,toCol,type}` | 一次下落：棋子同列向下移动 |
| `SpawnPiece{row,col,type}` | 顶部新生成的棋子 |
| `GameSession` | 唯一规则入口，持有 `Board + BoardRng + score + movesLeft` |

**选择行优先一维数组而不是 `vector<vector<T>>` 的原因**：一次连续分配、内存局部性好、
拷贝棋盘（死局暴力检测要做 `Board copy`）就是一次 `memcpy` 级别操作。

## 3. 核心流程

### 3.1 一次交换（`GameSession::trySwap`）

```
前置校验：步数>0？ a、b 在界内？ 曼哈顿距离==1？
    └─ 任一不满足 → return valid=false（不改动任何状态）
交换 a、b
    └─ !hasAnyMatch() → 换回来，return valid=false（swappedBack=true）
valid=true；movesLeft--
循环（最多 128 轮安全阀）：
    step.matches = findMatches(board)
    matches 为空 → 跳出
    step.clearedCells = 本轮 Match 格子并集去重（行优先序）
    step.gainedScore = cleared * 10 * (round+1)      （连锁倍率 = 连锁轮数）
    这些格子置 kEmpty
    trace = collapseWithTrace(board, rng)            （下落 + 顶部补充，带轨迹）
    step.falls  = trace.falls                        （from → to，同列向下）
    step.spawns = trace.spawns                       （新生成的位置与颜色）
    steps.push_back(step)                            （交给 View 逐轮演出）
若 !hasAvailableMove(board) → reshuffleUntilPlayable(board, rng)
返回 MoveReport
```

### 3.2 匹配查找（`findMatches`）

每行一次线性扫描：`end` 指针向前吃同色，长度 ≥ 3 且非空则产出 `Match`。
再对每列做同样的事。**空隙（`kEmpty`）不参与匹配**，所以消除后不会出现"假连段"。

- 时间复杂度 `O(rows * cols)`，与棋盘大小成线性；
- 输出顺序确定：先全部水平（按行升序），再全部竖直（按列升序）——单测与服务端比对都靠这一点。

### 3.3 下落补充（`collapse`）

对每列从底向上扫，`write` 指针指向下一个空位：

```
write = rows - 1
for r = rows-1 downto 0:
    若 (r,c) 非空:
        若 write != r: (write,c) ← (r,c); (r,c) ← kEmpty
        write--
for r = write downto 0:
    (r,c) ← 新棋子（由 rng 生成）；记录坐标到 spawned
```

同列棋子**保持原有上下相对顺序**（玩家对棋子运动方向的预期）。
`collapseWithTrace` 除了改棋盘，还产出完整轨迹：

- `falls`：每个真的发生位移的棋子的 `from → to`（**只记位移过的**，本来就在底部的棋子不记）；
- `spawns`：顶部新棋子的位置与颜色。

顺序约定（保证确定性）：按列升序，列内从下到上。

### 3.4 死局检测（`hasAvailableMove`）

暴力枚举所有相邻对（右、下两个方向，8x8 最多 112 次），交换 → `hasAnyMatch` → 换回。

**复杂度**：`112 × O(rows·cols)` ≈ 7k 次基本操作，在一帧预算（16.6ms）里可忽略。
**为什么不做"只检查受影响的行列"的优化**：正确性优先；且是否值得优化要凭 profiling 数据决定，
而不是凭直觉（这条本身就是值得说明的工程取舍）。

### 3.5 死局重排（`reshuffleUntilPlayable`）

1. Fisher–Yates 原地等概率洗牌（保留现有棋子多重集）；
2. 洗牌必然产生现成匹配 → 调 `repairMatches` 只重掷参与匹配的格子（局部修复，不整盘重来）；
3. 检查 `hasAvailableMove`，不满足则重来。

默认最多 64 次尝试，失败返回 `false` 交上层处理（重开关卡 / 换种子）。

**已知风险**：棋盘元素全同（如只剩一种颜色）时永远洗不出有解局面 → 由 `maxAttempts` 兜底。

### 3.6 开局（`initBoard_`）与随机填充（`fillWithoutMatches`）

目标：开局棋盘「无现成匹配 且 至少一手可走」。

**踩过的坑**：最早写的是「随机填满 → 检查 → 重来（256 次）」。8×8 四色时单次成功率约 0.5%，
256 次赌不中会落到兑底分支，实测测试失败（`testNoMatchOnFreshBoard`）。

**现在的做法**：逐格拒绝式填充——行优先遍历，每格从 `1..pieceKinds` 中随机取一个
「不会与左两格/上两格凑成三连」的类型。`pieceKinds >= 3` 时每格最多被禁 2 种，
因此**单次成功率 100%**，与棋盘尺寸无关；剩下的只需重试「有没有可走步」（概率很高，32 次足够）。
`LevelConfig::seed` 决定整局所有随机：初始棋盘 + 每一轮补充的棋子。

## 4. 边界与异常约定

| 情况 | 处理 |
| --- | --- |
| 越界坐标 / 非相邻交换 / 步数耗尽 | 返回 `valid=false`，状态零变化（有单测覆盖） |
| 负/零尺寸、种类数为 0 | `assert`（程序员错误，不是用户输入） |
| 关卡配置异常（`rows<3`、`pieceKinds<3`） | ctor 里 `assert`，同时随机初始化有兜底 |
| 连锁停不下来 | 128 轮安全阀 |
| 洗牌失败 | `reshuffleUntilPlayable` 返回 `false`，`MoveReport::reshuffled = false`，上层决定重开 |

## 5. 与 View 的契约（接口边界）

- `MoveReport::steps`：按发生顺序的每一轮 `ClearStep`（`clearedCells` 去重后的消除格、
  `falls` 下落轨迹、`spawns` 顶部补充、`gainedScore` 本轮得分）→ View 拿它逐轮演
  「消除闪白 → 棋子下滑 → 顶部掉入」；
- `collapse` 已在 Core 内调用完成，View 拿到的棋盘是结算后状态；
- View 维护自己的「格子 → 节点」映射：交换时对调、消除时回收、下落时搬移、补充时新借节点，
  最后一轮结束后再按实际棋盘对齐一次；不需要从轨迹反推任何规则；
- View **不得**修改 `Board`；要改变局面只能经 `trySwap` / `loadCells`。

## 6. 取舍记录（Trade-off）

| 决策 | 选择 | 放弃的方案 | 理由 |
| --- | --- | --- | --- |
| 随机源 | 自实现 xorshift32 + seed | `std::rand` / 时间种子 | 可复现、可单测、服务端可复算防作弊 |
| 棋盘结构 | 一维数组 + 行优先 | `vector<vector<>>` | 一次分配、局部性好、拷贝便宜 |
| 死局检测 | 暴力试换 | 只检查受影响行列 | 正确性优先，实测开销可忽略 |
| 开局填充 | 逐格拒绝式（100% 命中无匹配） | 整盘随机重试 | 实测 8×8 四色单次成功率 ≈0.5%，重试 256 次仍会失败 |
| 连锁实现 | 逐轮「找→消→落→补」 | 一次算出全部连锁 | 与业务流程/动画节奏一致，便于出报告 |
| 动画轨迹 | Core 直接产出每轮 steps（含 from→to / spawns） | View 拿报告自己反推 | View 不需要重算规则，消除/下落动画与 Core 结果不会不一致 |
| 洗牌后处理 | 局部修复匹配格 | 整盘重洗 | 局部修复快且能保留大部分布局 |
| 分数重叠格 | 按格子并集去重 | 按 Match 逐个累加 | L/T 形交叉格只应算一次 |
| 报错方式 | 返回值 | 异常 | 客户端热路径不引入异常开销；异常只留给程序员错误（assert） |

## 7. 后续优化候选项（**待 profiling 证明后再做**）

- `hasAnyMatch` 目前会分配 `vector<Match>`：可加"早退 + 无分配"版本，按行→列顺序提前返回；
- 死局检测可缓存「上一次扫描结果 + 只在受影响行列重查」；
- `findMatches` 可换 `SmallVector` / 固定容量栈缓冲（8x8 最多 16 段匹配）；
- 动画期间一次性构造节点动画（目前每轮一次 Sequence + DelayTime），如轮数多可合并时间轴。
