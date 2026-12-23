// 客户端内部共享头（v9.0.4 M4）：多编译单元之间共享的版本宏、缩放工具与入口原型。
#ifndef LC_CLIENT_INTERNAL_H
#define LC_CLIENT_INTERNAL_H

#include <windows.h>
#include <string>

using namespace std;

// 版本号（主 TU 与各拆分 TU 共用）
#define MY_VERSION "9.0.4"

// DPI 缩放系数（定义在 client.cpp），SC 为按系数取整的内联换算
extern int g_scale100;
inline int SC(int v) { int r = v * g_scale100 / 100; return r < 1 ? 1 : r; }

// 启动闪屏（定义在 client_splash.cpp）
void ShowStartupSplash(HINSTANCE hi);
// 启动后把主窗拉到前台（定义在 client_splash.cpp）
void force_main_foreground(HWND h);

#endif
