#include "App/AppDelegate.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>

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

// 引擎级优化的可复现微基准：反复创建「同一文本」的系统字体 Label
// （走 GDI 栅格化 + 纹理上传，这是 3.17.2 系统字体 Label 每次重建文本路径的主要开销）。
// 用法：设环境变量 M3_BENCH=1 启动，结果写到 exe 同目录 bench_result.txt 后退出，不进游戏。
bool runBenchmarkIfRequested() {
    const char* flag = std::getenv("M3_BENCH");
    if (!flag || flag[0] == '\0' || flag[0] == '0') {
        return false;
    }

    using Clock = std::chrono::steady_clock;
    constexpr int kIterations = 300;
    const char* text = "+30  COMBO x2";

    // 预热一次：避免首次字体/纹理初始化干扰计时
    cocos2d::Label::createWithSystemFont(text, "Arial", 44);

    const Clock::time_point t0 = Clock::now();
    for (int i = 0; i < kIterations; ++i) {
        // auto-release 对象：基准模式直接退出，不保留引用
        cocos2d::Label::createWithSystemFont(text, "Arial", 44);
    }
    const Clock::time_point t1 = Clock::now();
    const double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();

    FILE* f = std::fopen("bench_result.txt", "a");
    if (f) {
        std::fprintf(f, "createWithSystemFont same-text x%d: total %.2f ms, %.3f ms/op\n",
                     kIterations, ms, ms / kIterations);
    }

    // 场景 B：每次不同文本（不命中缓存）——测缓存查找/插入是否引入回退
    const Clock::time_point t2 = Clock::now();
    for (int i = 0; i < kIterations; ++i) {
        std::string unique = "+30  COMBO x" + std::to_string(i);
        cocos2d::Label::createWithSystemFont(unique, "Arial", 44);
    }
    const Clock::time_point t3 = Clock::now();
    const double msUnique = std::chrono::duration<double, std::milli>(t3 - t2).count();
    if (f) {
        std::fprintf(f, "createWithSystemFont unique-text x%d: total %.2f ms, %.3f ms/op\n",
                     kIterations, msUnique, msUnique / kIterations);
        std::fclose(f);
    }
    return true;
}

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

    // 基准模式：写完结果直接退出
    if (runBenchmarkIfRequested()) {
        std::exit(0);
    }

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
