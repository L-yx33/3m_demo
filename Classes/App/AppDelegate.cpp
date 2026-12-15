#include "App/AppDelegate.h"

#include "SimpleAudioEngine.h"
#include "View/BoardView.h"

USING_NS_CC;

namespace {

// 竖屏 9:16。BoardView 里的棋盘布局（每格 80、棋盘 640x640、HUD 在顶部）
// 都是以 720x1280 设计分辨率为基准算的，改这里要同步改 BoardView.cpp 的常量。
constexpr float kDesignWidth = 720.0f;
constexpr float kDesignHeight = 1280.0f;

// Win32 窗口大小：设计分辨率的 0.625 倍，1080p 屏幕能完整放下
constexpr float kWindowWidth = 450.0f;
constexpr float kWindowHeight = 800.0f;

}  // namespace

AppDelegate::AppDelegate() = default;
AppDelegate::~AppDelegate() {
    // 退出时释放音频引擎（停止 BGM、释放已加载音效）
    CocosDenshion::SimpleAudioEngine::end();
}

void AppDelegate::initGLContextAttrs() {
    // R, G, B, A, depth, stencil, multisamples
    GLContextAttrs glContextAttrs = {8, 8, 8, 8, 24, 8, 0};
    GLView::setGLContextAttrs(glContextAttrs);
}

bool AppDelegate::applicationDidFinishLaunching() {
    Director* director = Director::getInstance();
    GLView* glview = director->getOpenGLView();

    if (!glview) {
        // 非移动端：建一个指定大小的窗口
        glview = GLViewImpl::createWithRect(
            "match3_demo", Rect(0, 0, kWindowWidth, kWindowHeight));
        director->setOpenGLView(glview);
    }

    // 左下角 Stats 面板（FPS / DrawCall / 顶点数）：开发期保留，
    // 性能优化报告里的数据就是从这里读的（见 docs/perf/optimization-report.md）
    director->setDisplayStats(true);
    director->setAnimationInterval(1.0f / 60.0f);

    // 设计分辨率 720x1280，SHOW_ALL 保证任何窗口比例下棋盘都不被裁掉
    glview->setDesignResolutionSize(kDesignWidth, kDesignHeight, ResolutionPolicy::SHOW_ALL);

    director->runWithScene(BoardView::createScene());
    return true;
}

void AppDelegate::applicationDidEnterBackground() {
    // 切到后台：暂停逻辑帧，避免回来时时间跳变导致动画瞬移
    Director::getInstance()->stopAnimation();
}

void AppDelegate::applicationWillEnterForeground() {
    Director::getInstance()->startAnimation();
}
