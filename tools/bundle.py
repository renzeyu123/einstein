#!/usr/bin/env python3
"""把多文件项目合成单个 .cpp，供 Botzone 上传用。

做法：
  1. 按依赖顺序读取各源文件
  2. 去掉 #pragma once
  3. 去掉项目内的 #include "..."（因为内容已内联）
  4. 系统头文件去重后统一放最前
  5. 重命名各文件的 namespace 结尾多余的括号问题：
     直接把每个 .cpp 的内容展开即可，因为都已经在 namespace einstein 里
"""
import re
import os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, 'src')

# 依赖顺序：头文件 + 实现，按被依赖的先后
FILES = [
    'core/types.hpp',
    'core/board.hpp',   'core/board.cpp',
    'core/moves.hpp',   'core/moves.cpp',
    'core/rules.hpp',   'core/rules.cpp',
    'ai/position.hpp', 'ai/book.hpp', 'ai/policy.hpp', 'ai/policy_scores.hpp', 'ai/race.hpp',
    'ai/transposition.hpp', 'ai/transposition.cpp',
    'ai/endgame.hpp',   'ai/endgame.cpp',
    'ai/opening.hpp',
    'ai/search.hpp', 'ai/value.hpp', 'ai/weights.hpp', 'ai/evaluate.hpp', 'ai/search.cpp',
    'ai/ai.hpp',        'ai/ai.cpp',
    'proto/json.hpp',   'proto/json.cpp',
    'proto/bot_main.cpp',
]

RE_PRAGMA = re.compile(r'^\s*#pragma\s+once\s*$', re.M)
RE_LOCAL_INC = re.compile(r'^\s*#include\s+"[^"]+"\s*$', re.M)
RE_SYS_INC = re.compile(r'^\s*#include\s+<([^>]+)>\s*$', re.M)

sys_headers = []       # 保序去重
bodies = []

for rel in FILES:
    path = os.path.join(SRC, rel)
    if not os.path.exists(path):
        raise FileNotFoundError(path)
    text = open(path, encoding='utf-8').read()

    # 收集系统头文件
    for h in RE_SYS_INC.findall(text):
        if h not in sys_headers:
            sys_headers.append(h)

    # 去掉 pragma once 与项目内 include
    text = RE_PRAGMA.sub('', text)
    text = RE_LOCAL_INC.sub('', text)
    text = RE_SYS_INC.sub('', text)

    bodies.append((rel, text.rstrip()))

HEADER = '''// ============================================================
// EinStein Bot for Botzone —— 单文件合并版
//
// 由 tools/bundle.py 从以下源文件自动合成：
//   core/types.hpp, core/board.{hpp,cpp}, core/moves.{hpp,cpp},
//   core/rules.{hpp,cpp}, ai/transposition.{hpp,cpp},
//   ai/endgame.{hpp,cpp}, ai/opening.hpp, ai/position.hpp, ai/race.hpp,
//   ai/search.{hpp,cpp}, ai/ai.{hpp,cpp},
//   proto/json.{hpp,cpp}, proto/bot_main.cpp
//
// 协议要点：
//   stdin  读一行 JSON {"requests":[...],"responses":[...]}
//   stdout 写一行 JSON {"response":{...}}
//   当前该回答的是 requests[responses.size()]
//
// 坐标转置（最关键）：Botzone 的 x 是行、y 是列；
// 本项目内部 board[x][y] 的 x 是列、y 是行。
// ============================================================

'''

out = [HEADER]
out.append('// ---- 系统头文件 ----')
for h in sorted(sys_headers):
    out.append('#include <%s>' % h)
out.append('')

# namespace 处理：所有源文件都已经自带 `namespace einstein { ... }`
# 和 `namespace proto { ... }`，直接拼接即可。
for rel, body in bodies:
    out.append('// ============================================================')
    out.append('// 来自 %s' % rel)
    out.append('// ============================================================')
    out.append(body)
    out.append('')

result = '\n'.join(out)

dst = os.path.join(ROOT, 'build', 'bot_combined.cpp')
os.makedirs(os.path.dirname(dst), exist_ok=True)
open(dst, 'w', encoding='utf-8').write(result)

print("已生成:", dst)
print("行数: %d" % result.count('\n'))
print("字符数: %d" % len(result))
