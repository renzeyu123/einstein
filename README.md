# EinStein Chess · 爱因斯坦棋

用 C++17 和 raylib 实现的桌面棋类游戏，包含标准 5×5 对局、Paradox 闯关模式和独立的 Botzone 引擎。

- **标准对局** 支持鼠标拖动三维棋子、旋转棋盘、保存与读取、复盘和双方胜率估计。
- **Paradox** 在有限步数内挑战目标分数，搭配定律卡、塔罗牌和特殊兵种，应对变化的棋盘与 Boss。
- **棋力引擎** 使用随机博弈搜索、置换表、神经网络估值和少子残局求解。权重已随源码提供，无需自行训练。

## AI 如何选棋

标准模式有三档难度。简单模式优先直接获胜，其余走法带随机性。普通模式比较走一步后的局面。困难模式和 Botzone 引擎使用 **Expectiminimax（期望极大极小搜索）**，同时考虑对手的最佳应对和未来掷骰的概率。

例如，场上只剩己方 2 号和 5 号时，掷出 3 或 4 都能任选其一。引擎把这两个点数合并计算一次，按 2/6 的概率计入总分。它会比较两枚棋子的最佳走法，因此有时会主动吃掉己子，让更接近终点的棋子获得更多行动机会。

[阅读 AI 算法详解](docs/ai.md) · [查看训练、对战与性能测试](tools/training.md)

## macOS 桌面版

需要 C++17 编译器、CMake 3.20 或更高版本，以及包含静态库的 raylib。使用 Homebrew 时可运行以下命令。

```sh
brew install cmake raylib
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j 4
./build/einstein
```

运行时请保留可执行文件旁的 `assets` 目录。桌面版测试需要图形环境。

## 无窗口构建与测试

```sh
cmake -S . -B build-core -DEINSTEIN_DESKTOP=OFF
cmake --build build-core -j 4
ctest --test-dir build-core --output-on-failure
```

运行 `python3 tools/bundle.py` 可生成 Botzone 单文件源码 `build/bot_combined.cpp`。

## 文档与素材

- [引擎训练与测试记录](tools/training.md)（历史实验使用的本机训练棋谱和旧版本快照未随仓库发布）
- [Paradox 平衡测试](docs/paradox/balance.md)
- [音乐与音效署名](assets/audio/LICENSES.md) · [字体说明](assets/fonts_candidates/LICENSES.md) · [排版素材说明](assets/art/typography/LICENSES.md)

仓库包含构建所需的运行资源。参考视频、第三方宣传图、本地存档和发行压缩包未纳入源码。
