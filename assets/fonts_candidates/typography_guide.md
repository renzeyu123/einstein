# Typography Guide — Persona 5 Royal 风格的漫画拼贴

## 1. 字体分类

### 中文

| 角色 | 候选 | 说明 |
|---|---|---|
| 主标题 | ZCOOL QingKe HuangYou（庆科黄油体） | 极粗、方正、有冲击力，适合「爱因斯坦棋」 |
| 主菜单按钮 | ZCOOL KuaiLe（站酷快乐体） | 圆润、友好，比黄油体更轻松 |
| 子菜单标题 | ZCOOL QingKe HuangYou | 与主标题一致 |
| 正文说明 | LXGW Marker Gothic（霞鹜漫黑） | 手写马克笔感，仍可读 |
| 胜负结算大字 | Ma Shan Zheng / ZCOOL QingKe HuangYou | 毛笔 vs 粗黑，二选一 |
| 漫画拟声词 | Ma Shan Zheng、Long Cang | 手写毛笔，倾斜使用 |
| 手写装饰 | Long Cang | |

### 英文 / 数字

| 角色 | 候选 |
|---|---|
| Display 标题 | Anton, Archivo Black |
| Condensed 标题 | Bebas Neue |
| 漫画/手写 | Bangers, Permanent Marker |
| 数字 | Barlow Condensed Bold / Black，Bebas Neue |

## 2. 三套推荐搭配

### 方案 A「红黑漫画」— 最接近 P5R
- 中文标题：ZCOOL QingKe HuangYou
- 菜单按钮：ZCOOL KuaiLe
- 英文标题：Anton
- 数字：Barlow Condensed Bold
- 拟声词：Ma Shan Zheng

### 方案 B「马克笔手绘」
- 中文标题：ZCOOL KuaiLe
- 正文：LXGW Marker Gothic
- 英文：Bangers
- 数字：Bebas Neue
- 装饰：Long Cang

### 方案 C「粗黑海报」
- 中文标题：ZCOOL QingKe HuangYou
- 英文标题：Archivo Black
- 数字：Barlow Condensed Black
- 手写点缀：Permanent Marker

## 3. 效果做法（Raylib 可实现）

- 倾斜 5°：`DrawTextPro` 换 rotation 参数，或用 `rlPushMatrix` + `rlRotatef`
- 黑色描边：同一文本以 `DrawTextEx` 在 8 个方向偏移 2px 画黑，再画填充
- 红色错位阴影：先在 (x+4,y+4) 画红色，再在 (x,y) 画黑色正文
- 黑白反色：文字用白，背景块用黑；或整块反色
- 不规则拼贴：每个字符单独 `DrawTextEx`，各自随机偏移 ±3px、旋转 ±6°、字号 ±8%

## 4. 使用注意

- Raylib 的 `LoadFontEx` 需要显式传码点表才能显示中文（只传字体文件不够）。
- 变量字体（如 Oswald[wght].ttf）在 Raylib 中不一定能取到正确字重，本目录未收录。
- 预览图见 `previews/`。
