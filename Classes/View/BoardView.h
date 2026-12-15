#pragma once

#include <memory>
#include <string>
#include <vector>

#include "cocos2d.h"
#include "m3/core/game_session.h"

// 棋盘表现层：8x8 色块棋盘 + 触摸交换 + 最小动画。
//
// 职责边界（见 docs/architecture.md）：
//   - 不实现任何玩法规则；一切结算都交给 m3::GameSession，只消费 MoveReport
//   - 渲染先用 DrawNode 纯色块占位，不依赖任何美术资源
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
    bool pickCell(const cocos2d::Vec2& localPos, int& row, int& col) const;

    // ---- 构建与刷新 ----
    void buildStaticUi();
    void registerTouch();
    void startNewGame();
    void ensurePieceNodes();
    void syncPiecesFromBoard();
    void updateHud();
    cocos2d::Node* pieceAt(int row, int col) const;

    // ---- 选择状态 ----
    void selectCell(int row, int col);
    void clearSelection();

    // ---- 触摸 ----
    bool onTouchBegan(cocos2d::Touch* touch, cocos2d::Event* event);
    void onTouchEnded(cocos2d::Touch* touch, cocos2d::Event* event);
    void attemptSwap(int r1, int c1, int r2, int c2);

    // ---- 最小动画 ----
    void playSwapAnimation(int r1, int c1, int r2, int c2, const m3::MoveReport& report);
    void playClearFlash(const m3::MoveReport& report);
    void popupScore(int gained, int cascadeRounds);
    void showHint(const std::string& text, float duration);  // duration <= 0 表示常驻

    m3::LevelConfig _config;

    // 非空时才允许调 session；唯一持有者，杜绝 View 里残留裸指针
    std::unique_ptr<m3::GameSession> _session;

    std::vector<cocos2d::DrawNode*> _pieces;  // 下标 = row * cols + col

    cocos2d::DrawNode* _background = nullptr;
    cocos2d::DrawNode* _selectionMark = nullptr;
    cocos2d::Label* _scoreLabel = nullptr;
    cocos2d::Label* _movesLabel = nullptr;
    cocos2d::Label* _hintLabel = nullptr;

    int _pressRow = -1;
    int _pressCol = -1;
    int _selectedRow = -1;
    int _selectedCol = -1;
    bool _busy = false;      // 动画期间不接受新的交换
    bool _gameOver = false;
};
