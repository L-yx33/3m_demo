#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "cocos2d.h"
#include "m3/core/game_session.h"
#include "m3/util/object_pool.h"

// 棋盘表现层：8x8 色块棋盘 + 触摸交换 + 逐轮连锁动画。
//
// 职责边界（见 docs/architecture.md）：
//   - 不实现任何玩法规则；一切结算都交给 m3::GameSession，只消费 MoveReport
//   - 渲染先用 DrawNode 纯色块占位，不依赖任何美术资源
//   - 棋子节点与消除闪白节点走 m3::ObjectPool 复用，不在每次消除时新建/销毁节点
class BoardView : public cocos2d::Layer {
public:
    static cocos2d::Scene* createScene();
    static BoardView* create();

    BoardView();
    ~BoardView() override;

    bool init() override;

private:
    // ---- 布局换算（设计分辨率 720x1280）----
    cocos2d::Vec2 cellCenter(int row, int col) const;
    cocos2d::Vec2 spawnStartPos(int row, int col) const;
    bool pickCell(const cocos2d::Vec2& localPos, int& row, int& col) const;
    std::size_t indexOf(int row, int col) const;

    // ---- 构建与刷新 ----
    void buildStaticUi();
    void registerTouch();
    void startNewGame();
    void rebuildPiecesFromBoard();  // 按 Core 当前棋盘重建「格子 → 节点」映射（走对象池）

    // ---- 节点池 ----
    cocos2d::Sprite* acquirePiece(m3::PieceType type);
    void recyclePiece(cocos2d::Sprite* node);
    void recycleAllPieces();
    cocos2d::DrawNode* acquireFlash(const cocos2d::Vec2& pos);
    void recycleFlash(cocos2d::DrawNode* node);
    cocos2d::Sprite* pieceAt(int row, int col) const;

    void preloadAudio();

    void updateHud();

    // ---- 选择状态 ----
    void selectCell(int row, int col);
    void clearSelection();

    // ---- 触摸 ----
    bool onTouchBegan(cocos2d::Touch* touch, cocos2d::Event* event);
    void onTouchEnded(cocos2d::Touch* touch, cocos2d::Event* event);
    void attemptSwap(int r1, int c1, int r2, int c2);

    // ---- 动画：交换 → 按 MoveReport::steps 逐轮演「消除 → 下落 → 补充」→ 收尾 ----
    void playSwapAnimation(int r1, int c1, int r2, int c2);
    void playNextStep();
    void playClearStep(const m3::ClearStep& step, int roundIndex, float& longestDuration);
    void finishSettlement();
    void popupScore(int gained, int cascadeRounds);
    void showHint(const std::string& text, float duration);  // duration <= 0 表示常驻

    m3::LevelConfig _config;
    std::unique_ptr<m3::GameSession> _session;

    // 格子 → 当前挂着哪枚棋子节点（下标 = row * cols + col，空格/不存在时为 nullptr）
    std::vector<cocos2d::Sprite*> _nodeAt;

    // 棋子节点池（Sprite，共享 pieces.png 图集）与闪白节点池（DrawNode）
    // 节点由工厂 retain，销毁回调 release
    m3::ObjectPool<cocos2d::Sprite> _piecePool;
    m3::ObjectPool<cocos2d::DrawNode> _flashPool;

    cocos2d::DrawNode* _background = nullptr;
    cocos2d::DrawNode* _selectionMark = nullptr;
    cocos2d::Label* _scoreLabel = nullptr;
    cocos2d::Label* _movesLabel = nullptr;
    cocos2d::Label* _hintLabel = nullptr;

    m3::MoveReport _pending;        // 正在演出的结算报告（动画期间持有）
    std::size_t _stepIndex = 0;     // 下一步要播的连锁轮次

    int _pressRow = -1;
    int _pressCol = -1;
    int _selectedRow = -1;
    int _selectedCol = -1;
    bool _busy = false;      // 动画期间不接受新的交换
    bool _gameOver = false;
};
