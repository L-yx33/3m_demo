# 性能优化报告（模板 —— 数据待测后回填）

> 对应 JD：「优化游戏性能，提升用户交互体验」「研究、优化 cocos2d-x 引擎」。
> **铁律：所有数字必须实测且可复现；没有对比数据的"优化"不算优化。**

## 1. 测量环境（每次改动都在此环境下对比）

| 项 | 值 |
| --- | --- |
| 设备 A（低端 Android） | 型号：待填 / OS：待填 / SoC：待填 |
| 设备 B（中端 Android） | 型号：待填 |
| PC（Win32） | 本机 / GPU：待填 |
| 构建类型 | Debug 还是 Release（性能数据一律用 Release） |
| 引擎版本 | cocos2d-x 3.17.2 |
| 采样方式 | 连续 5 次，取中位数（剔除首帧） |

## 2. 工具与测量方法

| 指标 | 工具 | 方法 |
| --- | --- | --- |
| 帧率 / FrameTime | `adb shell dumpsys gfxinfo <pkg> framestats`、Android Studio Profiler | 取 60s 稳定段的 P50 / P95 / 最差帧 |
| CPU 热点 | VS2022 Performance Profiler（Win）/ Android Studio CPU Profiler | 采样 30s 一局完整对局 |
| 内存 | Android Studio Memory Profiler、`adb shell dumpsys meminfo` | 取峰值 + 连续 10 局后的趋势（是否泄漏） |
| DrawCall | RenderDoc / 引擎自带 `GLProgram` 统计（或自定义计数器） | 进入关卡后稳定帧 |
| 首屏耗时 | 手动打点 `Director` 首帧到主场景 `onEnter` | 冷启动 5 次取中位数 |
| 包体 | 构建产物总大小 + 资源目录占比 | 同一构建配置 |

## 3. 指标总表

| 指标 | 优化前 | 优化后 | 变化 | 说明 |
| --- | --- | --- | --- | --- |
| 平均 FrameTime (ms) | 16.6（锁定 60 FPS 上限） | 待填 | | Win32/Debug，450×800 窗口 |
| P95 FrameTime (ms) | 待填 | 待填 | | |
| 最差帧 (ms) | 待填 | 待填 | | |
| DrawCall | 69 | 6 | -63（-91%） | 目标 < 15。引擎 Stats 面板读数（Win32/Debug，开局帧） |
| GL verts | 796 | 796 | 0 | 引擎 Stats 面板读数 |
| 内存峰值 (MB) | 待填 | 待填 | | 目标 < 120 |
| 首屏耗时 (s) | 待填 | 待填 | | 目标 < 2 |
| 包体 (MB) | 待填 | 待填 | | 目标 < 30 |
| 连续 10 局内存增长 (MB) | 待填 | 待填 | | 趋近 0 = 无泄漏 |

## 4. 优化项记录（每项一条，按此模板）

### 优化 #01 —— 标题待填

- **现象 / 问题**：观察到的可疑指标或卡顿（要具体到场景与复现步骤）
- **定位过程**：用什么工具、看了哪段源码、怎么排除其他假设
- **根因**：一句话讲清楚为什么会慢/为什么耗内存
- **改动**：改了哪些文件、大致 diff（**改引擎源码时贴 patch 路径**）
- **数据对比**：

  | 指标 | 前 | 后 |
  | --- | --- | --- |
  | | | |

- **结论 / 是否保留**：保留 / 回滚 + 原因（是否引入复杂度、是否有副作用）
- **可讲的面试点**：一句话总结这题的考点（如"合批被打断的三个条件"）

### 优化 #01 —— 64 个棋子节点从各自 DrawNode 改为共享图集 Sprite（引擎自动合批）

- **现象 / 问题**：开局帧 Stats 显示 DrawCall = 69，其中 64 个来自 64 枚棋子各自的 `DrawNode`（每个 DrawNode 一次独立 draw call）、
  背景/格子、选中框、3 个 Label、闪白等。
- **定位过程**：改动前直接读引擎 Stats（FPS / GL calls / GL verts）；69 ≈ 64 枚棋子 + 棋盘底板 + 3 个文本 + 其他。
- **根因**：`DrawNode` 是自定义几何体，每个节点各一个 draw call，彼此无法合批。
- **改动**：棋子改为 `Sprite`，统一从同一张 `textures/pieces.png` 图集（4 帧 128×128）取 `setTextureRect` 切帧，
  共享 `TextureCache` 里的同一张纹理；仍然由 `ObjectPool<Sprite>` 复用（对象池与渲染方式无关）。
- **数据对比**（Win32/Debug，450×800，开局帧，引擎 Stats 面板）：

  | 指标 | 前 | 后 |
  |---|---|---|
  | DrawCall (GL calls) | 69 | **6** |
  | GL verts | 796 | 796 |
  | 帧率 | 60.0 FPS | 60.0 FPS |

- **结论 / 保留**：保留。64 枚同纹理 `Sprite` 连续渲染被引擎自动合批，1 次 draw call 画完全部棋子。
- **可讲的面试点**：合批三条件（同纹理 / 同 shader / 渲染顺序连续）；Sprite 连续且同纹理会被引擎自动批处理；
  用 `TextureCache` 共享同一张纹理而不是每枚棋子各自加载；文本用系统字体 Label（GDI 生成纹理）会单独占 draw call。

---

### 优化 #02 —— 系统字体 Label 文本纹理缓存（引擎源码补丁）—— **实测无收益，已回退**

- **现象 / 问题**：`Label::createSpriteForSystemFont`（`cocos/2d/CCLabel.cpp`）每次新建 `Texture2D -> initWithString()`，
  Win32 上是 `Device::getTextureDataForText`（GDI `DrawTextW`）重栅格化 + `glTexImage2D` 上传；
  我们游戏里 hint、开局 HUD、重复的弹分文案会反复创建同文本的 Label，怀疑这是热点。
- **定位过程**：读 `CCLabel.cpp::createSpriteForSystemFont` → `CCTexture2D.cpp::initWithString` → `platform/win32/CCDevice-win32.cpp::getTextureDataForText`。
- **改动**：给引擎打补丁 `engine-patches/0001-label-system-font-texture-cache.patch`：
  按「文本 + 字体 + 字号 + 颜色/透明度 + 对齐/尺寸/换行/溢出/行距」做键缓存 `Texture2D`（上限 128，超出整表清）。
- **测量方法（可复现）**：游戏自带微基准，设环境变量 `M3_BENCH=1` 启动，结果写入 exe 同目录 `bench_result.txt`：
  对同一文本/每次不同文本各 `Label::createWithSystemFont` 300 次计时（`Classes/App/AppDelegate.cpp`）。
- **数据对比**（同一机器，Debug，300 次）：

  | 场景 | 原版引擎 | 打完补丁 |
  |---|---|---|
  | 同一文本反复创建（缓存命中） | 4.80 ms（0.016 ms/op） | 5.53 ms（0.018 ms/op） |
  | 每次不同文本（缓存不命中） | 5.09 ms（0.017 ms/op） | 5.46 ms（0.018 ms/op） |

- **结论 / 是否保留**：**不保留，已回退引擎源码**。没收益（key 构造/查找抵消了省下的光栅化），
  说明该路径主要开销在 `Label` 对象自身构造，而非 GDI 栅格化/上传。补丁文件与 benchmark 保留供复查。
- **可讲的面试点**：“先测再改，数据说不是热点就回退”；如何用可复现的 micro-benchmark 验证/否决优化。

---

### 待办候选清单（做之前先测基线，别盲优化）

| # | 候选项 | 预期作用 | 状态 |
| --- | --- | --- | --- |
| 1 | 棋子 Sprite 用 `ObjectPool` 复用 | 消除/下落期间无节点创建销毁 | 已实现（`m3::ObjectPool`，棋子 + 闪白节点各一个池；前后耗时待测） |
| 2 | 棋子全部打进同一张图集 + `SpriteBatchNode`/同纹理连续渲染 | DrawCall 从 N 降到个位数 | 已完成：共享 `pieces.png` 图集 Sprite，DrawCall 69 → 6（见优化 #01） |
| 3 | 消除时避免 zOrder 乱序打断合批 | 防止合批碎片 | 待做 |
| 4 | 数字/文本用 BMFont 而非系统字体 Label | 减少文本渲染开销与纹理重建 | 待做 |
| 5 | 纹理压缩（ETC2 / PVRTC）+ 异步加载 `TexureCache::addImageAsync` | 内存与加载时间 | 待做 |
| 6 | 场景切换调用 `Director::getTextureCache()->removeUnusedTextures()` | 防显存只增不减 | 待做 |
| 6b | 系统字体 Label 文本纹理缓存（引擎补丁） | 减少重复文本的 GDI 重栅格化 | 已实测：无收益，已回退（见优化 #02） |
| 7 | `Scheduler` / `ActionManager` 热路径优化（如减少每帧回调、去掉临时 `std::string` 拼接） | CPU 热点 | 待做 |
| 8 | **引擎源码级补丁**（选定后在此记录 patch 路径与原理） | 回答"研究、优化引擎" | 待做 |
| 9 | 动画期间预计算下落/匹配，避免连锁卡顿 | 消除瞬卡 | 待做 |
| 10 | `findMatches`/`hasAnyMatch` 无分配早退版本 | Core 层热点（**仅在 profiler 证明为热点时做**） | 待评估 |

## 5. 未做的事与原因（面试必答）

> 面试官常问「为什么不做 X 优化」。在此写明当时的取舍：

- **系统字体 Label 文本纹理缓存（引擎补丁）**：做了、测了、无收益 → 回退（见优化 #02）。
- **把 3 个 HUD Label 合成一次绘制**：它们字号不同（40/34/22）→ 纹理不同，不能合批；
  除非改成同一 BMFont/图集（后续美术资源方案确定后再评估）。
- **在 8×8 小棋盘上做“只查受影响行列”的死局检测/匹配提前返回**：单次开局/一次交换的 Core 耗时远小于一帧预算，
  未做 profiling 证明是热点前不引入复杂度。
- **多线程预加载**：当前资源总量 409 KB、全部启动时一次性加载完（首屏无感），不值得引入线程复杂度与竞争风险。
