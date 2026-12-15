#include "View/BoardView.h"

#include <cstddef>
#include <string>

USING_NS_CC;

namespace {

// 默认提示文案；临时提示（无效交换、重排等）到期后恢复回它
constexpr char kDefaultHint[] = "Tap two adjacent tiles to swap. Match 3 or more to clear.";

// 设计分辨率 720x1280 下的棋布局：8x8、每格 80 → 棋盘 640x640
constexpr float kCellSize = 80.0f;
constexpr float kPieceSize = 68.0f;
constexpr float kBoardOriginX = 40.0f;    // (720 - 8 * 80) / 2
constexpr float kBoardOriginY = 380.0f;   // 底部留白，顶部 1020..1280 放 HUD

constexpr float kSwapAnimSec = 0.08f;
constexpr float kFlashSec = 0.18f;

Color4F colorForType(m3::PieceType t) {
    // 纯色块占位，不依赖任何美术资源；颜色区分 4 种棋子
    switch (t) {
        case 1: return Color4F(0.90f, 0.36f, 0.36f, 1.0f);  // 红
        case 2: return Color4F(0.36f, 0.60f, 0.92f, 1.0f);  // 蓝
        case 3: return Color4F(0.40f, 0.80f, 0.48f, 1.0f);  // 绿
        case 4: return Color4F(0.96f, 0.80f, 0.36f, 1.0f);  // 黄
        default: return Color4F(0.60f, 0.60f, 0.60f, 1.0f);
    }
}

// 重画一枚棋子：DrawNode 以节点原点为中心画一个实心方块
void paintPiece(DrawNode* node, m3::PieceType t) {
    node->clear();
    const float h = kPieceSize * 0.5f;
    node->drawSolidRect(Vec2(-h, -h), Vec2(h, h), colorForType(t));
}

}  // namespace

BoardView::BoardView() = default;
BoardView::~BoardView() = default;

Scene* BoardView::createScene() {
    Scene* scene = Scene::create();
    scene->addChild(BoardView::create());
    return scene;
}

BoardView* BoardView::create() {
    BoardView* layer = new (std::nothrow) BoardView();
    if (layer && layer->init()) {
        layer->autorelease();
        return layer;
    }
    CC_SAFE_DELETE(layer);
    return nullptr;
}

bool BoardView::init() {
    if (!Layer::init()) {
        return false;
    }

    _config = m3::LevelConfig{};  // 默认：8x8 / 4 色 / 20 步 / 目标 3000

    buildStaticUi();
    registerTouch();
    startNewGame();
    return true;
}

// ---------------------------------------------------------------------------
// 布局换算
// ---------------------------------------------------------------------------

Vec2 BoardView::cellCenter(int row, int col) const {
    const int rows = _config.rows;
    return Vec2(kBoardOriginX + (static_cast<float>(col) + 0.5f) * kCellSize,
                kBoardOriginY +
                    (static_cast<float>(rows - 1 - row) + 0.5f) * kCellSize);
}

bool BoardView::pickCell(const Vec2& localPos, int& row, int& col) const {
    const int rows = _config.rows;
    const int cols = _config.cols;

    const float fx = (localPos.x - kBoardOriginX) / kCellSize;
    const float fy = (localPos.y - kBoardOriginY) / kCellSize;
    if (fx < 0.0f || fy < 0.0f || fx >= static_cast<float>(cols) ||
        fy >= static_cast<float>(rows)) {
        return false;
    }

    col = static_cast<int>(fx);
    row = rows - 1 - static_cast<int>(fy);  // 设计坐标 y 向上，row 0 在最上面
    return true;
}

// ---------------------------------------------------------------------------
// 构建
// ---------------------------------------------------------------------------

void BoardView::buildStaticUi() {
    const int rows = _config.rows;
    const int cols = _config.cols;
    const float boardW = static_cast<float>(cols) * kCellSize;
    const float boardH = static_cast<float>(rows) * kCellSize;

    // 全屏底色
    addChild(LayerColor::create(Color4B(20, 24, 30, 255),
                                static_cast<GLfloat>(kBoardOriginX * 2.0f + boardW),
                                kBoardOriginY * 2.0f + boardH),
             -1);

    // 棋盘底板 + 格子（深浅交替，便于看清格子边界）
    _background = DrawNode::create();
    _background->drawSolidRect(Vec2(kBoardOriginX - 8.0f, kBoardOriginY - 8.0f),
                               Vec2(kBoardOriginX + boardW + 8.0f, kBoardOriginY + boardH + 8.0f),
                               Color4F(0.11f, 0.13f, 0.17f, 1.0f));
    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            const float x = kBoardOriginX + static_cast<float>(c) * kCellSize;
            const float y = kBoardOriginY + static_cast<float>(rows - 1 - r) * kCellSize;
            const bool even = ((r + c) % 2 == 0);
            const Color4F fill = even ? Color4F(0.24f, 0.28f, 0.35f, 1.0f)
                                      : Color4F(0.20f, 0.24f, 0.30f, 1.0f);
            _background->drawSolidRect(Vec2(x + 2.0f, y + 2.0f),
                                       Vec2(x + kCellSize - 2.0f, y + kCellSize - 2.0f), fill);
        }
    }
    addChild(_background, 0);

    // 选中框：四条边（DrawNode 不支持"挖空"，就用四条细矩形拼一个框）
    _selectionMark = DrawNode::create();
    {
        const float h = kCellSize * 0.5f - 2.0f;
        const float t = 5.0f;
        const Color4F sel(0.98f, 0.95f, 0.55f, 0.95f);
        _selectionMark->drawSolidRect(Vec2(-h, -h), Vec2(h, -h + t), sel);
        _selectionMark->drawSolidRect(Vec2(-h, h - t), Vec2(h, h), sel);
        _selectionMark->drawSolidRect(Vec2(-h, -h + t), Vec2(-h + t, h - t), sel);
        _selectionMark->drawSolidRect(Vec2(h - t, -h + t), Vec2(h, h - t), sel);
    }
    _selectionMark->setVisible(false);
    addChild(_selectionMark, 2);

    // HUD（Label::createWithSystemFont：系统字体，不打包字体文件）
    _scoreLabel = Label::createWithSystemFont("SCORE 0 / 0", "Arial", 40);
    _scoreLabel->setPosition(Vec2(360.0f, 1175.0f));
    addChild(_scoreLabel, 3);

    _movesLabel = Label::createWithSystemFont("MOVES 0", "Arial", 34);
    _movesLabel->setPosition(Vec2(360.0f, 1110.0f));
    addChild(_movesLabel, 3);

    _hintLabel = Label::createWithSystemFont(kDefaultHint, "Arial", 22);
    _hintLabel->setPosition(Vec2(360.0f, 1045.0f));
    addChild(_hintLabel, 3);
}

void BoardView::registerTouch() {
    auto listener = EventListenerTouchOneByOne::create();
    listener->setSwallowTouches(true);
    listener->onTouchBegan = CC_CALLBACK_2(BoardView::onTouchBegan, this);
    listener->onTouchEnded = CC_CALLBACK_2(BoardView::onTouchEnded, this);
    _eventDispatcher->addEventListenerWithSceneGraphPriority(listener, this);
}

void BoardView::ensurePieceNodes() {
    const std::size_t count =
        static_cast<std::size_t>(_config.rows) * static_cast<std::size_t>(_config.cols);
    if (_pieces.size() == count) {
        return;
    }

    for (DrawNode* p : _pieces) {
        p->removeFromParent();
    }
    _pieces.clear();
    _pieces.reserve(count);

    for (int r = 0; r < _config.rows; ++r) {
        for (int c = 0; c < _config.cols; ++c) {
            DrawNode* node = DrawNode::create();
            node->setPosition(cellCenter(r, c));
            addChild(node, 1);
            _pieces.push_back(node);
        }
    }
}

void BoardView::syncPiecesFromBoard() {
    const m3::Board& board = _session->board();
    for (int r = 0; r < board.rows(); ++r) {
        for (int c = 0; c < board.cols(); ++c) {
            DrawNode* node = static_cast<DrawNode*>(pieceAt(r, c));
            if (!node) {
                continue;
            }
            const m3::PieceType t = board.at(r, c);
            if (t == m3::kEmpty) {
                node->setVisible(false);
                continue;
            }
            paintPiece(node, t);
            node->setPosition(cellCenter(r, c));
            node->setOpacity(255);
            node->setScale(1.0f);
            node->setVisible(true);
        }
    }
}

Node* BoardView::pieceAt(int row, int col) const {
    const std::size_t idx = static_cast<std::size_t>(row) *
                                static_cast<std::size_t>(_config.cols) +
                            static_cast<std::size_t>(col);
    if (idx >= _pieces.size()) {
        return nullptr;
    }
    return _pieces[idx];
}

void BoardView::updateHud() {
    _scoreLabel->setString("SCORE " + std::to_string(_session->score()) + " / " +
                           std::to_string(_session->targetScore()));
    _movesLabel->setString("MOVES " + std::to_string(_session->movesLeft()));
}

void BoardView::startNewGame() {
    _gameOver = false;
    _busy = false;
    clearSelection();
    _pressRow = _pressCol = -1;

    _session.reset(new m3::GameSession(_config));

    ensurePieceNodes();
    syncPiecesFromBoard();
    updateHud();
    showHint(kDefaultHint, 0.0f);
}

// ---------------------------------------------------------------------------
// 选择状态
// ---------------------------------------------------------------------------

void BoardView::selectCell(int row, int col) {
    _selectedRow = row;
    _selectedCol = col;
    _selectionMark->setPosition(cellCenter(row, col));
    _selectionMark->setVisible(true);
}

void BoardView::clearSelection() {
    _selectedRow = -1;
    _selectedCol = -1;
    if (_selectionMark) {
        _selectionMark->setVisible(false);
    }
}

// ---------------------------------------------------------------------------
// 触摸：抬起时结算（按下的格子作为"点中的格子"）
// ---------------------------------------------------------------------------

bool BoardView::onTouchBegan(Touch* touch, Event* /*event*/) {
    _pressRow = -1;
    _pressCol = -1;
    if (_session) {
        const Vec2 p = convertToNodeSpace(touch->getLocation());
        int r = -1;
        int c = -1;
        if (pickCell(p, r, c)) {
            _pressRow = r;
            _pressCol = c;
        }
    }
    return true;  // 吞掉触摸，后面的层级不再收到
}

void BoardView::onTouchEnded(Touch* touch, Event* /*event*/) {
    if (_busy) {
        return;  // 动画期间不处理输入
    }
    if (_gameOver) {
        startNewGame();  // 结算界面：点一下重新开始
        return;
    }
    if (_pressRow < 0) {
        clearSelection();  // 点在棋盘外
        return;
    }

    const int r = _pressRow;
    const int c = _pressCol;
    _pressRow = -1;
    _pressCol = -1;

    if (_selectedRow < 0) {
        selectCell(r, c);
        return;
    }
    if (r == _selectedRow && c == _selectedCol) {
        clearSelection();  // 再点一次取消选择
        return;
    }

    const int dr = r - _selectedRow;
    const int dc = c - _selectedCol;
    const int dist = (dr < 0 ? -dr : dr) + (dc < 0 ? -dc : dc);
    if (dist == 1) {
        attemptSwap(_selectedRow, _selectedCol, r, c);
        return;
    }

    // 点了不相邻的格子：改选它
    selectCell(r, c);
}

void BoardView::attemptSwap(int r1, int c1, int r2, int c2) {
    // 所有规则判定都在 Core 里，这里只把结果拿去演动画
    const m3::MoveReport report =
        _session->trySwap(m3::Coord{r1, c1}, m3::Coord{r2, c2});
    clearSelection();

    if (!report.valid) {
        showHint("That swap makes no match", 0.8f);
        return;
    }

    _busy = true;
    playSwapAnimation(r1, c1, r2, c2, report);
}

// ---------------------------------------------------------------------------
// 最小动画（全部用 Cocos 的 Action + DrawNode 完成，不依赖美术资源）
// ---------------------------------------------------------------------------

void BoardView::playSwapAnimation(int r1, int c1, int r2, int c2,
                                  const m3::MoveReport& report) {
    Node* a = pieceAt(r1, c1);
    Node* b = pieceAt(r2, c2);
    if (!a || !b) {
        _busy = false;
        return;
    }

    const Vec2 centerA = cellCenter(r1, c1);
    const Vec2 centerB = cellCenter(r2, c2);

    // 交换的两枚棋子临时抬到上层，避免被其它棋子遮住
    a->setLocalZOrder(2);
    b->setLocalZOrder(2);

    // 落定：按 Core 的最终棋盘一次性同步，再播反馈
    CallFunc* settle = CallFunc::create([this, report]() {
        syncPiecesFromBoard();
        playClearFlash(report);
        popupScore(report.gainedScore, report.cascadeRounds);
        updateHud();

        if (report.reshuffled) {
            showHint("No moves left - board reshuffled", 1.2f);
        }
        if (_session->isWin()) {
            _gameOver = true;
            showHint("LEVEL CLEAR! Tap to replay", 0.0f);
        } else if (_session->isOutOfMoves()) {
            _gameOver = true;
            showHint("Out of moves. Tap to replay", 0.0f);
        }
        _busy = false;
    });

    // 两枚棋子滑向对方位置（0.08s），b 的动作结束后触发落定回调
    a->runAction(Sequence::create(
        MoveTo::create(kSwapAnimSec, centerB),
        CallFunc::create([a]() { a->setLocalZOrder(1); }),
        nullptr));
    b->runAction(Sequence::create(
        MoveTo::create(kSwapAnimSec, centerA),
        CallFunc::create([b]() { b->setLocalZOrder(1); }),
        settle,
        nullptr));
}

void BoardView::playClearFlash(const m3::MoveReport& report) {
    if (report.rounds.empty()) {
        return;
    }

    // 最小版：只闪第一轮（交换后直接产生的匹配）的格子。
    // 完整的"逐轮消除→下落"动画需要 Core 在 MoveReport 里补每轮中间棋盘/位移数据，
    // 现在不做，见 docs/design/board-core.md §7 后续优化候选项。
    for (const m3::Match& m : report.rounds.front()) {
        for (const m3::Coord& p : m.cells) {
            const float h = kPieceSize * 0.5f + 2.0f;
            DrawNode* flash = DrawNode::create();
            flash->drawSolidRect(Vec2(-h, -h), Vec2(h, h), Color4F(1.0f, 1.0f, 1.0f, 0.95f));
            flash->setPosition(cellCenter(p.row, p.col));
            addChild(flash, 3);
            flash->runAction(Sequence::create(FadeOut::create(kFlashSec),
                                              RemoveSelf::create(), nullptr));
        }
    }
}

void BoardView::popupScore(int gained, int cascadeRounds) {
    if (gained <= 0) {
        return;
    }

    std::string text = "+" + std::to_string(gained);
    if (cascadeRounds > 1) {
        text += "  COMBO x" + std::to_string(cascadeRounds);
    }

    Label* lb = Label::createWithSystemFont(text, "Arial", 44);
    lb->setPosition(Vec2(360.0f, kBoardOriginY + 320.0f));  // 棋盘中央
    addChild(lb, 4);
    lb->runAction(Sequence::create(MoveBy::create(0.5f, Vec2(0.0f, 60.0f)),
                                   FadeOut::create(0.3f),
                                   RemoveSelf::create(), nullptr));
}

void BoardView::showHint(const std::string& text, float duration) {
    _hintLabel->stopAllActions();
    _hintLabel->setString(text);
    _hintLabel->setOpacity(255);

    if (duration <= 0.0f) {
        return;  // 常驻文字（开局提示、通关提示）
    }

    // 临时提示到期后恢复默认提示，而不是置空
    // （之前置空，导致点一次无效交换后 hint 行就永久消失）
    _hintLabel->runAction(Sequence::create(
        DelayTime::create(duration),
        CallFunc::create([this]() {
            if (!_gameOver) {
                _hintLabel->setString(kDefaultHint);
            }
        }),
        nullptr));
}
