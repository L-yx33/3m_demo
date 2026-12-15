#pragma once

#include "cocos2d.h"

// 应用入口：创建 GL 视图、设置设计分辨率、启动第一个场景。
// 私有继承 Application，隐藏 apply/run 等只需要框架调用的接口（与官方模板一致）。
class AppDelegate : private cocos2d::Application {
public:
    AppDelegate();
    ~AppDelegate() override;

    void initGLContextAttrs() override;
    bool applicationDidFinishLaunching() override;
    void applicationDidEnterBackground() override;
    void applicationWillEnterForeground() override;
};
