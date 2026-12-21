#!/usr/bin/env python3
"""模拟 Botzone 进程模型对打两个 bot。

关键：Botzone 每回合都会【重启进程】，把 requests + responses 全部历史
作为一行 JSON 从 stdin 喂进去。所以这里每次都重新 subprocess.run。

用法：
  python3 tools/match.py --games 20
  python3 tools/match.py --red ./build/bot --blue ./build/other --games 50
"""
import argparse
import itertools
import json
import random
import subprocess
import sys

N = 5
RED, BLUE = 0, 1
REGION = {
    RED:  [[0, 0], [0, 1], [0, 2], [1, 0], [1, 1], [2, 0]],
    BLUE: [[4, 4], [4, 3], [4, 2], [3, 4], [3, 3], [2, 4]],
}
DIRS = {RED: [(0, 1), (1, 0), (1, 1)], BLUE: [(0, -1), (-1, 0), (-1, -1)]}
GOAL = {RED: (4, 4), BLUE: (0, 0)}
FACT = [120, 24, 6, 2, 1, 1]
ALLPERM = list(itertools.permutations([1, 2, 3, 4, 5, 6]))


def decode(code):
    pool = [1, 2, 3, 4, 5, 6]
    out = []
    for i in range(6):
        idx = code // FACT[i]
        code %= FACT[i]
        out.append(pool.pop(idx))
    return out


def board_from_codes(rc, bc):
    b = [[0] * N for _ in range(N)]
    rl, bl = decode(rc), decode(bc)
    for i, (x, y) in enumerate(REGION[RED]):
        b[x][y] = rl[i]
    for i, (x, y) in enumerate(REGION[BLUE]):
        b[x][y] = -bl[i]
    return b


def color_of(p):
    return RED if p > 0 else (BLUE if p < 0 else None)


def find_piece(b, c, n):
    for x in range(N):
        for y in range(N):
            p = b[x][y]
            if p != 0 and color_of(p) == c and abs(p) == n:
                return x, y
    return None


def count_pieces(b, c):
    return sum(1 for x in range(N) for y in range(N)
               if b[x][y] != 0 and color_of(b[x][y]) == c)


def allowed(b, c, d):
    if find_piece(b, c, d):
        return [d]
    res = []
    for n in range(d - 1, 0, -1):
        if find_piece(b, c, n):
            res.append(n)
            break
    for n in range(d + 1, 7):
        if find_piece(b, c, n):
            res.append(n)
            break
    return res


def legal_moves(b, c, d):
    out = []
    for n in allowed(b, c, d):
        pos = find_piece(b, c, n)
        if not pos:
            continue
        x, y = pos
        for dx, dy in DIRS[c]:
            nx, ny = x + dx, y + dy
            if 0 <= nx < N and 0 <= ny < N:
                out.append([x, y, nx, ny])
    return out


def apply_move(b, m):
    x0, y0, x1, y1 = m
    nb = [r[:] for r in b]
    nb[x1][y1] = nb[x0][y0]
    nb[x0][y0] = 0
    return nb


def win_after(b, mover):
    gx, gy = GOAL[mover]
    if b[gx][gy] != 0 and color_of(b[gx][gy]) == mover:
        return True
    return count_pieces(b, 1 - mover) == 0


def ask(exe, reqs, resps, timeout=10):
    payload = json.dumps({"requests": reqs, "responses": resps},
                         separators=(",", ":"))
    try:
        r = subprocess.run([exe], input=payload, capture_output=True,
                           text=True, timeout=timeout)
    except subprocess.TimeoutExpired:
        return None, "超时"
    except FileNotFoundError:
        return None, "找不到可执行文件 " + exe

    if r.returncode != 0:
        return None, "退出码%d stderr=%s" % (r.returncode, r.stderr.strip()[:150])

    out = r.stdout.strip()
    if not out:
        return None, "stdout为空 stderr=%s" % r.stderr.strip()[:150]

    lines = [l for l in out.splitlines() if l.strip()]
    if len(lines) != 1:
        return None, "stdout有%d行（只能1行）: %s" % (len(lines), out[:200])

    try:
        obj = json.loads(lines[0])
    except Exception as e:
        return None, "非法JSON: %s (%s)" % (lines[0][:150], e)

    if "response" not in obj:
        return None, "缺 response 字段: %s" % lines[0][:150]
    return obj["response"], None


def play(er, eb, seed, verbose=False, max_plies=200):
    rng = random.Random(seed)
    hist = {RED: {"req": [], "resp": []}, BLUE: {"req": [], "resp": []}}
    exe = {RED: er, BLUE: eb}
    layouts = {}

    # 布局阶段
    for c in (RED, BLUE):
        req = {"phase": "layout", "color": c, "region": REGION[c]}
        ans, err = ask(exe[c], [req], [])
        if err:
            return {"winner": 1 - c, "reason": "布局 " + err, "plies": 0}
        if "code" in ans and isinstance(ans["code"], int):
            code = ans["code"]
            if not 0 <= code <= 719:
                return {"winner": 1 - c, "reason": "code越界%d" % code, "plies": 0}
        elif "layout" in ans:
            lay = ans["layout"]
            if sorted(lay) != [1, 2, 3, 4, 5, 6]:
                return {"winner": 1 - c, "reason": "layout非法%s" % lay, "plies": 0}
            code = ALLPERM.index(tuple(lay))
        else:
            return {"winner": 1 - c, "reason": "布局响应缺字段%s" % ans, "plies": 0}
        layouts[c] = code
        hist[c]["req"].append(req)
        hist[c]["resp"].append({"code": code})

    b = board_from_codes(layouts[RED], layouts[BLUE])
    turn = RED
    plies = 0
    last = (-1, -1, -1, -1)

    while plies < max_plies:
        d = rng.randint(1, 6)
        req = {"phase": "move", "color": turn, "dice": d,
               "red_code": layouts[RED], "blue_code": layouts[BLUE],
               "opp_code": layouts[1 - turn],
               "lastx0": last[0], "lasty0": last[1],
               "lastx1": last[2], "lasty1": last[3],
               "board": b}
        ans, err = ask(exe[turn], hist[turn]["req"] + [req], hist[turn]["resp"])
        if err:
            return {"winner": 1 - turn, "reason": "走子(%d手) %s" % (plies, err), "plies": plies}

        try:
            mv = [int(ans["x0"]), int(ans["y0"]), int(ans["x1"]), int(ans["y1"])]
        except Exception:
            return {"winner": 1 - turn, "reason": "走子响应缺字段%s" % ans, "plies": plies}

        if mv not in legal_moves(b, turn, d):
            return {"winner": 1 - turn,
                    "reason": "非法走法%s color=%d dice=%d" % (mv, turn, d),
                    "plies": plies}

        if verbose:
            print("  %2d. %s 骰%d (%d,%d)->(%d,%d)" %
                  (plies + 1, "红" if turn == RED else "蓝", d, *mv))

        b = apply_move(b, mv)
        hist[turn]["req"].append(req)
        hist[turn]["resp"].append({"x0": mv[0], "y0": mv[1], "x1": mv[2], "y1": mv[3]})
        last = tuple(mv)
        plies += 1

        if win_after(b, turn):
            return {"winner": turn, "reason": "正常结束", "plies": plies}
        turn = 1 - turn

    return {"winner": None, "reason": "超过%d手" % max_plies, "plies": plies}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--red", default="./build/bot")
    ap.add_argument("--blue", default="./build/bot")
    ap.add_argument("--games", type=int, default=20)
    ap.add_argument("--verbose", action="store_true")
    ap.add_argument("--paired", action="store_true", help="每个种子交换先后手再下一局，games 为配对数")
    ap.add_argument("--seed", type=int, default=0)
    a = ap.parse_args()
    if a.games < 1:
        ap.error("--games 必须为正整数")

    wins = {RED: 0, BLUE: 0, None: 0}
    bad = 0
    print("红: %s" % a.red)
    print("蓝: %s" % a.blue)
    total = a.games * (2 if a.paired else 1)
    first_wins = 0
    print("对局数: %d\n" % total)

    for i in range(total):
        reverse = a.paired and i % 2 == 1
        red, blue = (a.blue, a.red) if reverse else (a.red, a.blue)
        seed = a.seed + (i // 2 if a.paired else i)
        r = play(red, blue, seed=seed, verbose=a.verbose)
        first_wins += r["winner"] == (BLUE if reverse else RED)
        wins[r["winner"]] += 1
        flag = ""
        if r["reason"] != "正常结束":
            flag = "  <<< " + r["reason"]
            bad += 1
        who = "红" if r["winner"] == RED else ("蓝" if r["winner"] == BLUE else "平")
        print("  %2d: %s胜 %3d手%s" % (i + 1, who, r["plies"], flag))

    print("\n红%d 蓝%d 平%d  异常%d" % (wins[RED], wins[BLUE], wins[None], bad))
    if a.paired and not bad:
        print("首个程序 %s 胜 %d/%d (%.2f%%)" %
              (a.red, first_wins, total, 100 * first_wins / total))
    return 0 if bad == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
