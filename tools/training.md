# 爱因斯坦棋训练与复测

## 第三轮实测

默认启用骰组内部剪枝。找到一手候选后，将当前组按该候选得分、其他未搜索骰面按最低分计算下界。达到调用方的截断条件即可返回，无需算完本组。该下界不进入精确缓存。

使用第二轮四万局棋谱，按整局种子模 5 分组。只预测给定棋子的落点，排除只有一种走法及可直接获胜的样本。训练 505387 个样本，留出 126557 个。8 个二值输入经 8 个 ReLU 单元输出排序修正值，离线折叠为 256 项表。竞速分单独预测命中 92156 次，单用网络 82843 次，结合两者 95131 次。命中表示与三层自博弈所选落点相同，不保证该手最优。

本机留出集 t3.games 前 300 个符合条件的中盘，基础深度 5，保留残局和战术延伸，依次单独运行。上一版 21397005 节点、2.528 秒，仅新剪枝 17939738 节点、2.224 秒，再加学习排序 17800027 节点、2.292 秒。三组所选走法及打印到 12 位有效数字的评分相同。学习排序收益不足以抵消计时开销，默认关闭。CMake 配置选项为 `-DEINSTEIN_POLICY_ORDER=ON`。

发布版对第二轮，每步 8 ms，种子 5800000 起共 600 对。相同开局和骰序交换先后手，双负、各胜一局、双胜分别为 15、572、13。合计 598/1200。对战与构建有重叠，不能推算长时限胜率。Botzone 单文件本机独立模拟布阵后的 12 次走棋为 758 至 767 ms，未实测线上服务器。

以下命令使用本机保留的第二轮棋谱。上一版引擎快照位于 build/r3/ai 和 build/r3/core。

```sh
c++ -std=c++17 -O3 -Isrc tools/train_policy.cpp src/core/*.cpp -o build/train_policy
cat build/r2/t*.games | build/train_policy > build/policy_scores.hpp
for opt in "" "-DEINSTEIN_POLICY_ORDER"; do
  c++ -std=c++17 -O3 $opt -Isrc tools/search_bench.cpp src/ai/*.cpp src/core/*.cpp -o build/search_bench
  build/search_bench 300 5 < build/r2/t3.games > "build/positions$opt.txt"
done
cmp build/positions.txt build/positions-DEINSTEIN_POLICY_ORDER.txt
```

## 第二轮实测

比较基线为上一轮发布版，保存在本机 build/r2/ai 和 build/r2/core。标准模式的五子限时搜索从第六轮开始尝试精确求解。已完成的期望、剪枝下界和是否使用过静态估值分别记录。未完成的迭代不覆盖已有走法。

- 每步 100 ms，在固定三红两蓝位置上变换蓝方编号和红方骰点，48 次查询连续运行，允许复用缓存。较空闲时上一版用时 4803 ms，新版 209 ms，走法及打印到小数点后十二位的分数均相同。上一版没有标记为已解的查询，新版标记 48 次。并行编译时新版完成 45 次。这里不能把未标记已解理解成旧版走错，也不能推断全部残局的提速。独立六骰穷举另验证了一例三对二。
- 最终版每步 8 ms，种子 4500000 起共 800 对，双负、各胜一局、双胜分别为 28、748、24。新版 796/1600，49.75%。测试与构建有重叠，未证实整体增强。桌面 850 ms 和比赛版 750 ms 均未测出正式胜率。
- 本机单文件版独立运行 12 次走棋耗时 758 至 780 ms。另一次与回归测试并行时出现 1182 ms，进程启动和系统调度仍有超时风险。
- 微调实验使用种子 4100000 起的四万局，基础三层，保留战术延伸，关闭额外的根节点残局加深。543345 个训练局面，136087 个留出局面。训练参数为 `train_value 1 4 --fine-tune`。按每四步抽样的 34032 个留出局面上，混合估值 Brier 从 0.216158 升至 0.216685。基础三层配对比赛 5022/10000，未采用该模型。发布权重仍是第一轮的百万局模型。

## 第一轮实测

标准 5×5 模式。旧版源代码保存在本机 `build/power/base`，清理 build 会移除对照版本、训练数据和日志。发布程序已内置权重和开局库。

- 旧版神经评估器自博弈 100 万局，种子 1000000 至 1999999。教师固定两层，保留单子对单子精确求解，关闭其他残局加深与战术延伸。按种子模 4 的位置开始，每四步取一个局面，训练 6 轮。训练 3,382,304 个局面，按整局隔离的验证集有 845,159 个局面。
- 同一验证集上，含竞速混合的叶节点评估 Brier 分数由 0.219631 降到 0.217307，越低越好。标签来自浅层自博弈，不能说明对人胜率。
- 旧版对照由 tools/reference_engine.cpp 隔离，tools/compare_engine.cpp 用相同布阵和骰序交换先后手。比较的是加入新网络、搜索优化及残局缓存的版本，测试时尚未接入开局库。
- 每步双方各 6 ms，种子 3100000 起共 1000 对，双负、各胜一局、双胜分别为 87、803、110。新版 1023/2000，51.15%。按每对的得分比例估计，近似 95% 区间 49.78% 至 52.52%。
- 基础深度 3，允许残局与战术延伸，种子 3200000 起共 4000 对，分别为 359、3262、379。新版 4020/8000，50.25%。两组数据都不足以确认显著提升。
- tools/build_book.cpp 离线搜索七层。红方 643 对蓝方 0、83、643、719 的六种首骰，以及双方 643 时上述红方首着之后的六种蓝方应手，共 60 条。只在短时神经评估搜索使用，未命中正常搜索。四子以内尝试精确求解，超时时保留上一完整层。

在项目根目录复测，以下命令使用本机保留的基线和棋谱。

```sh
bash build/power/build.sh tools/train_value.cpp retrain
cat build/power/train*.games | build/power/retrain 4 6 > build/power/candidate.hpp
for version in build/power/base src; do
  c++ -O3 -std=c++17 -I"$version" tools/eval_validation.cpp "$version"/core/*.cpp -o build/power/val
  cat build/power/train*.games | build/power/val
done
bash build/power/compare.sh retest
bash build/power/run.sh retest 3100000 250 96 6
bash build/power/run.sh retest 3200000 1000 3 0
```

## 小规模训练示例

在项目根目录运行。所有工具使用 C++17，Bot 的权重编译在程序内。下列命令可运行小规模示例，随机数分布和浮点舍入可能随 C++ 标准库和编译器变化。

```sh
mkdir -p build
for tool in selfplay train_value arena openings; do
  clang++ -O3 -std=c++17 -Isrc tools/"$tool".cpp src/ai/*.cpp src/core/*.cpp -o build/"$tool"
done
build/selfplay 13000 16000 3 > build/selfplay.games
build/train_value < build/selfplay.games > build/candidate.hpp
```

每行棋谱包含种子、红方布阵编码、蓝方布阵编码和每一步的五位数字（骰点、起点列、起点行、终点列、终点行）。坐标从 0 开始。训练前用公开规则逐步重放并检查终局。按整局种子分组，种子能被 5 整除的对局仅用于验证。自博弈显式指定 Race，基础深度为 3，沿用残局加深和战术延伸。训练目标是当前行棋方最终胜负。

权重文件先生成到 build，核验后再替换 src/ai/weights.hpp 并重编译。网络输入为竞速评分及其三次方、双方预期到达步数、存活子数和双方各三个接触特征。接触特征包括可吃子骰面占比、吃子使对方变慢的收益与使对方加速的风险。新版另含双方一手获胜骰面占比、吃己子后竞速收益以及第二、第三手到达概率。20 维输入经 16 个 ReLU 单元和一个 tanh 输出得到有界估值。搜索叶节点使用 65% 网络和 35% 竞速估值，走法排序仍用竞速表。精确求解直接使用终局结果。

## 对照实验

```sh
for mode in contact neural; do
  for seed in 51000 52000; do build/arena "$mode" "$seed" 500 3 0; done
done
for seed in 64000 65000 66000 67000; do build/arena neural "$seed" 75 24 25; done
for side in 0 1; do
  build/openings "$side"
  build/openings "$side" shortlist
  build/openings "$side" matchups
done
build/openings 0 83 neural
build/openings 1 612 neural
```

arena 的参数依次为待测评估、起始种子、配对数、深度、单步毫秒数。基线为 Race，每对沿用相同布阵与骰子序列，交换双方。输出末尾三个数分别为待测程序赢 0、1、2 局的配对数。计时结果受机器负载影响。

openings 将红蓝分开。第一轮覆盖全部 720 个布局，逐轮保留 72、12、3、1 个。shortlist 用神经网络重新比较候选。最终独立验证让候选和 643 在同一颜色、同一对手布阵及相同骰子序列下分别比赛。gained 和 lost 统计胜负发生变化的配对数。
