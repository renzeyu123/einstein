#pragma once
// 图形界面入口：main.cpp 调用 runApp()。
// 依赖：core / ai / game 三层；不反向依赖 proto（Botzone 版不链接 UI）。

namespace einstein {

// 启动图形界面主循环；窗口关闭或选择"退出程序"后返回 0。
int runApp();

}
