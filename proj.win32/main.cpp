// Windows 入口：创建 Application 实例并进入引擎主循环。
// 与官方模板 (templates/cpp-template-default/proj.win32/main.cpp) 结构一致。

// WIN32_LEAN_AND_MEAN 必须在 windows.h 之前：
// 否则 windows.h 会拉进旧版 winsock.h，与引擎用到的 WinSock2.h 冲突（sockaddr 等类型重定义）。
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tchar.h>

#include "platform/CCStdC.h"
#include "cocos2d.h"
#include "App/AppDelegate.h"

int WINAPI _tWinMain(HINSTANCE /*hInstance*/,
                     HINSTANCE /*hPrevInstance*/,
                     LPTSTR /*lpCmdLine*/,
                     int /*nCmdShow*/)
{
    AppDelegate app;
    return cocos2d::Application::getInstance()->run();
}
