#include "View/BoardView.h"

#include <cstddef>
#include <string>
#include <utility>

#include "SimpleAudioEngine.h"

USING_NS_CC;

namespace {

// 设计分辨率 720x1280 下的棋盘布局：8x8、每格 80 → 棋盘 640x640
constexpr float kCellSize = 80.0f;
constexpr float kPieceSize = 68.0f;
constexpr float kBoardOriginX = 40.0f;    // (720 - 8 * 80) / 2
constexpr float kBoardOriginY = 380.0f;   // 底部留白，顶部 1020..1280 放 HUD

// 棋子图集：pieces.png = 4 帧 128x128（1 红圆 / 2 蓝圆角方 / 3 绿菱形 / 4 黄六边形）
constexpr float kFrameSize = 128.0f;
constexpr float kPieceScale = 0.60f;      // 128 * 0.6 = 76.8，贴近 80 的格子，形状本体 ~65px

// 动画时间（秒）
constexpr float kSwapAnimSec = 0.08f;
constexpr float kFlashSec = 0.18f;        // 消格闪白淡出
constexpr float kFallBaseSec = 0.08f;     // 下落/补充的基础时长
constexpr float kFallPerCellSec = 0.03f;  // 每多落一格增加的时长
constexpr float kFallMaxSec = 0.20f;      // 单次下落时长上限
constexpr float kStepGapSec = 0.04f;      // 一轮连锁结束到下一轮开始的停顿

// 默认提示文案；临时提示（无效交换、重排等）到期后恢复回它
constexpr char kDefaultHint[] = "Tap two adjacent tiles to swap. Match 3 or more to clear.";

// 棋子图集纹理（TextureCache 负责缓存与生命期，全局只加一次）
Texture2D* piecesTexture() {
    static Texture2D* tex = nullptr;
    if (!tex) {
        tex = Director::getInstance()->getTextureCache()->addImage("textures/pieces.png");
    }
    return tex;
}

// 把棋子节点切到对应帧（同图集 → 所有棋子共享一张纹理，为合批做准备）
void paintPiece(Sprite* node, m3::PieceType t) {
    int idx = 0;
    if (t >= 1 && t <= 4) {
        idx = static_cast<int>(t) - 1;
    }
    node->setTextureRect(Rect(static_cast<float>(idx) * kFrameSize, 0.0f, kFrameSize, kFrameSize));
    node->setScale(kPieceScale);
}

void playSfx(const char* path) {
    CocosDenshion::SimpleAudioEngine::getInstance()->playEffect(path);
}

// ---- 对象池回调 ----
// 注意：节点 create 返回的是 autorelease 对象，池子要长期持有 → 工厂里必须 retain；
// 放进场景（addChild）时引用计数 +1，移出（removeFromParent）再 -1，最终由销毁回调 release。
Sprite* createPooledSprite() {
    Sprite* node = Sprite::createWithTexture(piecesTexture());
    node->retain();
    return node;
}

void resetPooledSprite(Sprite* node) {
    node->stopAllActions();
    node->setVisible(true);
    node->setOpacity(255);
    node->setRotation(0.0f);
    node->setPosition(Vec2::ZERO);
    node->setLocalZOrder(0);
}

void destroyPooledSprite(Sprite* node) {
    node->removeFromParent();
    node->release();
}

DrawNode* createPooledNode() {
    DrawNode* node = DrawNode::create();
    node->retain();
    return node;
}

void resetPooledNode(DrawNode* node) {
    node->stopAllActions();
    node->setVisible(true);
    node->setOpacity(255);
    node->setScale(1.0f);
    node->setRotation(0.0f);
    node->setPosition(Vec2::ZERO);
    node->setLocalZOrder(0);
    node->clear();
}

void destroyPooledNode(DrawNode* node) {
    node->removeFromParent();
    node->release();
}

}  // namespace

BoardView::BoardView()
    : _piecePool(createPooledSprite, resetPooledSprite, destroyPooledSprite),
      _flashPool(createPooledNode, resetPooledNode, destroyPooledNode) {}

BoardView::~BoardView() {
    // 引用的节点还在场景里时先摘下（对象池析构时会 release 掉池内对象）
    recycleAllPieces();
}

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
    preloadAudio();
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

Vec2 BoardView::spawnStartPos(int row, int col) const {
    // 顶部补充棋子的入场位置：棋盘上方，row 越小离棋盘越近
    const float topCenterY = cellCenter(0, col).y;
    return Vec2(cellCenter(row, col).x,
                topCenterY + static_cast<float>(row + 1) * kCellSize);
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

std::size_t BoardView::indexOf(int row, int col) const {
    return static_cast<std::size_t>(row) * static_cast<std::size_t>(_config.cols) +
           static_cast<std::size_t>(col);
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
                                static_cast<GLfloat>(kBoardOriginY * 2.0f + boardH)),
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

void BoardView::preloadAudio() {
    auto* audio = CocosDenshion::SimpleAudioEngine::getInstance();
    audio->preloadEffect("audio/clear.wav");
    audio->preloadEffect("audio/combo.wav");
    audio->preloadEffect("audio/invalid.wav");
    audio->preloadEffect("audio/win.wav");
    audio->preloadBackgroundMusic("audio/bgm.wav");
    audio->playBackgroundMusic("audio/bgm.wav", true);  // 循环播放
}

// ---------------------------------------------------------------------------
// 棋子节点与对象池
// ---------------------------------------------------------------------------

Sprite* BoardView::acquirePiece(m3::PieceType type) {
    Sprite* node = _piecePool.acquire();
    paintPiece(node, type);
    addChild(node, 1);
    return node;
}

void BoardView::recyclePiece(Sprite* node) {
    if (!node) {
        return;
    }
    node->removeFromParent();
    _piecePool.release(node);
}

void BoardView::recycleAllPieces() {
    for (std::size_t i = 0; i < _nodeAt.size(); ++i) {
        if (_nodeAt[i]) {
            recyclePiece(_nodeAt[i]);
            _nodeAt[i] = nullptr;
        }
    }
}

DrawNode* BoardView::acquireFlash(const Vec2& pos) {
    DrawNode* node = _flashPool.acquire();
    const float h = kPieceSize * 0.5f + 2.0f;
    node->drawSolidRect(Vec2(-h, -h), Vec2(h, h), Color4F(1.0f, 1.0f, 1.0f, 0.95f));
    node->setPosition(pos);
    addChild(node, 3);
    return node;
}

void BoardView::recycleFlash(DrawNode* node) {
    if (!node) {
        return;
    }
    node->removeFromParent();
    _flashPool.release(node);
}

Sprite* BoardView::pieceAt(int row, int col) const {
    const std::size_t idx = indexOf(row, col);
    if (idx >= _nodeAt.size()) {
        return nullptr;
    }
    return _nodeAt[idx];
}

void BoardView::rebuildPiecesFromBoard() {
    recycleAllPieces();
    _nodeAt.assign(static_cast<std::size_t>(_config.rows) *
                       static_cast<std::size_t>(_config.cols),
                   nullptr);

    const m3::Board& board = _session->board();
    for (int r = 0; r < board.rows(); ++r) {
        for (int c = 0; c < board.cols(); ++c) {
            const m3::PieceType t = board.at(r, c);
            if (t == m3::kEmpty) {
                continue;
            }
            Sprite* node = acquirePiece(t);
            node->setPosition(cellCenter(r, c));
            _nodeAt[indexOf(r, c)] = node;
        }
    }
}

void BoardView::updateHud() {
    _scoreLabel->setString("SCORE " + std::to_string(_session->score()) + " / " +
                           std::to_string(_session->targetScore()));
    _movesLabel->setString("MOVES " + std::to_string(_session->movesLeft()));
}

void BoardView::startNewGame() {
    stopAllActions();  // 取消可能残留的「下一轮连锁」定时回调
    _pending = m3::MoveReport{};
    _stepIndex = 0;
    _gameOver = false;
    _busy = false;
    clearSelection();
    _pressRow = _pressCol = -1;

    _session.reset(new m3::GameSession(_config));

    rebuildPiecesFromBoard();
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
    m3::MoveReport report = _session->trySwap(m3::Coord{r1, c1}, m3::Coord{r2, c2});
    clearSelection();

    if (!report.valid) {
        playSfx("audio/invalid.wav");
        showHint("That swap makes no match", 0.8f);
        return;
    }

    // 交换的两枚棋子在「格子 → 节点」映射里先对调，让 View 的映射始终和 Core 棋盘一致
    std::swap(_nodeAt[indexOf(r1, c1)], _nodeAt[indexOf(r2, c2)]);

    _busy = true;
    _pending = std::move(report);
    playSwapAnimation(r1, c1, r2, c2);
}

// ---------------------------------------------------------------------------
// 动画：一次交换 = 交换滑动 → 逐轮（消除 → 下落 → 补充）→ 收尾
// ---------------------------------------------------------------------------

void BoardView::playSwapAnimation(int r1, int c1, int r2, int c2) {
    Sprite* a = pieceAt(r1, c1);
    Sprite* b = pieceAt(r2, c2);
    if (!a || !b) {
        // 兜底：不应该发生；直接进入逐轮演出
        _stepIndex = 0;
        playNextStep();
        return;
    }

    const Vec2 centerA = cellCenter(r1, c1);
    const Vec2 centerB = cellCenter(r2, c2);

    // 交换的瞬间：两枚棋子临时抬到上层，避免被其它棋子遮挡
    a->setLocalZOrder(2);
    b->setLocalZOrder(2);

    a->runAction(Sequence::create(
        MoveTo::create(kSwapAnimSec, centerB),
        CallFunc::create([a]() { a->setLocalZOrder(1); }),
        nullptr));
    b->runAction(Sequence::create(
        MoveTo::create(kSwapAnimSec, centerA),
        CallFunc::create([b]() { b->setLocalZOrder(1); }),
        CallFunc::create([this]() {
            _stepIndex = 0;
            playNextStep();
        }),
        nullptr));
}

void BoardView::playNextStep() {
    if (_stepIndex >= _pending.steps.size()) {
        finishSettlement();
        return;
    }

    const m3::ClearStep& step = _pending.steps[_stepIndex];
    const int roundIndex = static_cast<int>(_stepIndex);
    float longest = kFlashSec;  // 本轮最长动画时长（至少覆盖闪白）

    // ---- 1) 消除：闪白 + 回收被消掉的棋子节点 ----
    playClearStep(step, roundIndex, longest);

    // ---- 2) 下落：先取出所有要移动的节点、再统一改映射（与处理顺序无关，避免踩踏）----
    std::vector<std::pair<Sprite*, m3::FallStep>> moving;
    moving.reserve(step.falls.size());
    for (const m3::FallStep& f : step.falls) {
        Sprite* node = pieceAt(f.fromRow, f.fromCol);
        if (node) {
            moving.emplace_back(node, f);
        }
    }
    for (const auto& item : moving) {
        _nodeAt[indexOf(item.second.fromRow, item.second.fromCol)] = nullptr;
    }
    for (const auto& item : moving) {
        Sprite* node = item.first;
        const m3::FallStep& f = item.second;
        _nodeAt[indexOf(f.toRow, f.toCol)] = node;

        const float dist = static_cast<float>(f.toRow - f.fromRow);
        float secs = kFallBaseSec + dist * kFallPerCellSec;
        if (secs > kFallMaxSec) {
            secs = kFallMaxSec;
        }
        if (secs > longest) {
            longest = secs;
        }
        node->runAction(MoveTo::create(secs, cellCenter(f.toRow, f.toCol)));
    }

    // ---- 3) 补充：从对象池拿新棋子，从棋盘上方掉入 ----
    for (const m3::SpawnPiece& s : step.spawns) {
        Sprite* node = acquirePiece(s.type);
        node->setPosition(spawnStartPos(s.row, s.col));
        _nodeAt[indexOf(s.row, s.col)] = node;

        float secs = kFallBaseSec + static_cast<float>(s.row + 1) * kFallPerCellSec;
        if (secs > kFallMaxSec) {
            secs = kFallMaxSec;
        }
        if (secs > longest) {
            longest = secs;
        }
        node->runAction(MoveTo::create(secs, cellCenter(s.row, s.col)));
    }

    // ---- 4) 本轮播完 → 下一轮 ----
    ++_stepIndex;
    runAction(Sequence::create(
        DelayTime::create(longest + kStepGapSec),
        CallFunc::create([this]() { playNextStep(); }),
        nullptr));
}

void BoardView::playClearStep(const m3::ClearStep& step, int roundIndex,
                              float& longestDuration) {
    playSfx(roundIndex == 0 ? "audio/clear.wav" : "audio/combo.wav");

    for (const m3::Coord& p : step.clearedCells) {
        // 闪白：淡出后还给对象池
        DrawNode* flash = acquireFlash(cellCenter(p.row, p.col));
        flash->runAction(Sequence::create(
            FadeOut::create(kFlashSec),
            CallFunc::create([this, flash]() { recycleFlash(flash); }),
            nullptr));

        // 被消掉的棋子节点立刻回收（闪白盖在上面，视觉上不突兀）
        Sprite* piece = pieceAt(p.row, p.col);
        if (piece) {
            recyclePiece(piece);
            _nodeAt[indexOf(p.row, p.col)] = nullptr;
        }
    }

    if (kFlashSec > longestDuration) {
        longestDuration = kFlashSec;
    }
    popupScore(step.gainedScore, roundIndex + 1);
}

void BoardView::finishSettlement() {
    // 兜底同步一次：把 View 映射对齐到 Core 的最终棋盘（走池，不新建节点）
    rebuildPiecesFromBoard();
    updateHud();

    if (_pending.reshuffled) {
        showHint("No moves left - board reshuffled", 1.2f);
    }
    if (_session->isWin()) {
        _gameOver = true;
        playSfx("audio/win.wav");
        showHint("LEVEL CLEAR! Tap to replay", 0.0f);
    } else if (_session->isOutOfMoves()) {
        _gameOver = true;
        showHint("Out of moves. Tap to replay", 0.0f);
    }

    _pending = m3::MoveReport{};
    _stepIndex = 0;
    _busy = false;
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
