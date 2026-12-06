# -*- coding: utf-8 -*-
"""
run_protocol_decomposition.py —— 三层协议缺陷的独立贡献分解（2×2×2）
=====================================================================
目的
----
「三点七之三」把评测协议缺陷归纳为三层：
    ① 接口与模板不匹配（用 /v1/completions 却手工拼接 chat template 标记）
    ② 缺少格式示例（few-shot）
    ③ 指令语言与模型语言能力不适配
但当初是「三层一起修」一次性把 Llama-3.2-1B 从 39.39% 升到 69.53%，
并不知道每一层各自贡献多少 pp。本脚本做 2×2×2 独立开关，分解出各层贡献。

设计
----
三个二值因子（1 = 缺陷态，0 = 修复态）：
    T  模板标记   T=1 手工拼接 chat template 标记   T=0 裸提示
    F  格式示例   F=1 不加 few-shot                 F=0 加两条格式示例
    L  指令语言   L=1 中文指令                      L=0 英文指令

8 种组合全跑，两个已证实最敏感的模型：Llama-3.2-1B(FP16)、Qwen2.5-0.5B(FP16)。
FP16 是为了让「量化」不成为混淆变量——本实验只关心协议。

固定：max_tokens=64、temperature=0、top_p=1、seed=42、同一批题、同一提取规则。

产出
----
1) 每条原始记录：05_raw/protocol_decomp/<模型>/<组合键>.jsonl
2) 汇总表：      06_results/protocol_decomposition_summary.csv
3) 分析报告：    06_results/protocol_decomposition_report.md
4) 屏幕打印：8 格准确率 + 主效应 + Shapley 归因分解

用法（在 04_scripts 目录下）
----
    python -u run_protocol_decomposition.py                 # 全跑（2 模型 × 8 组合 × 50 题）
    python -u run_protocol_decomposition.py --n 40          # 每题量改 40
    python -u run_protocol_decomposition.py --models ll32-f16
    python -u run_protocol_decomposition.py --analyze-only  # 只重算分析，不跑模型
中断后重跑同一命令即可续跑（已完成的组合跳过）。
"""
import argparse
import csv
import json
import os
import random
import re
import math
import statistics
import subprocess
import sys
import time

import requests

# ================= 避免 Clash / 系统代理干扰 =================
for _k in ("HTTP_PROXY", "HTTPS_PROXY", "ALL_PROXY", "http_proxy", "https_proxy", "all_proxy"):
    os.environ.pop(_k, None)
os.environ["NO_PROXY"] = "127.0.0.1,localhost,0.0.0.0"
os.environ["no_proxy"] = "127.0.0.1,localhost,0.0.0.0"
NO_PROXY_ARG = {"http": None, "https": None}

# ================= 路径配置（相对仓库根目录；模型与 llama.cpp 位置用环境变量指定） =================
from pathlib import Path as _Path
REPO = _Path(__file__).resolve().parents[3]
DATA_DIR = os.environ.get("EDGE_LLM_DATA_DIR", str(REPO / "data"))   # 题库：data/arc/*.jsonl（仓库不含，见 data/README.md）
RAW_DIR = str(REPO / "results" / "raw")
SUMMARY_DIR = str(REPO / "results" / "summary")
LLAMA_BIN = os.environ.get("LLAMA_CPP_BIN", str(REPO.parent / "llama.cpp" / "build" / "bin" / "Release"))
MODEL_DIRS = [p for p in os.environ.get("EDGE_LLM_MODEL_DIR", str(REPO / "models")).split(os.pathsep) if p]
# 示例（PowerShell）：$env:LLAMA_CPP_BIN="D:\llama.cpp\build\bin\Release"; $env:EDGE_LLM_MODEL_DIR="D:\gguf"
# 注意：llama-bench 无法读取含中文字符的模型路径，模型目录请使用纯英文路径。
# -----------------------------------------------------------------------------------

LLAMA_SERVER = os.path.join(LLAMA_BIN, "llama-server.exe")
ARC_EASY = os.path.join(DATA_DIR, "arc", "ARC-Easy-test-full.jsonl")

OUT_RAW = os.path.join(RAW_DIR, "protocol_decomp")
OUT_RES = SUMMARY_DIR

THREADS = "8"
MAX_TOKENS = 64
RETRIES = 3
SAMPLE_SEED = 20261206      # 固定抽样种子，保证 8 个组合用同一批题
DEFAULT_N = 50              # 每题量

# 两组模型：已证实对协议最敏感
DEFAULT_MODELS = ["ll32-f16", "qwen0.5b-f16"]

# ---------- 提示词组件 ----------
FEWSHOT_EN = (
    "Q: What color is grass?\n"
    "A. Red\nB. Green\nC. Blue\nD. Yellow\n"
    "Answer: B\n\n"
    "Q: How many legs does a dog have?\n"
    "A. 2\nB. 3\nC. 4\nD. 5\n"
    "Answer: C\n\n"
)
FEWSHOT_ZH = (
    "问：草是什么颜色？\n"
    "A. 红色\nB. 绿色\nC. 蓝色\nD. 黄色\n"
    "答案：B\n\n"
    "问：狗有几条腿？\n"
    "A. 2\nB. 3\nC. 4\nD. 5\n"
    "答案：C\n\n"
)
TAIL_EN = "Answer:"                  # 英文：题干后接 Answer:
TAIL_ZH = "答案："                    # 中文：题干后接 答案：

# chat template 标记（T=1 时使用；对应模型族）
TPL = {
    "llama": "<|begin_of_text|><|start_header_id|>user<|end_header_id|>\n\n{body}<|eot_id|>"
             "<|start_header_id|>assistant<|end_header_id|>\n\n",
    "qwen":  "<|im_start|>user\n{body}<|im_end|>\n<|im_start|>assistant\n",
    "phi3":  "<|user|>\n{body}<|end|>\n<|assistant|>\n",
}


def model_family(name):
    n = name.lower()
    if n.startswith("ll32") or "llama" in n:
        return "llama"
    if n.startswith("qwen"):
        return "qwen"
    if n.startswith("phi3") or n.startswith("phi-3"):
        return "phi3"
    return "qwen"


# ================= 8 种组合 =================
def all_combos():
    """返回 [(T, F, L), ...]，T/F/L 1=缺陷态 0=修复态。"""
    out = []
    for T in (0, 1):
        for F in (0, 1):
            for L in (0, 1):
                out.append((T, F, L))
    return out


def combo_key(T, F, L):
    """可读的组合键，如 T1_F0_Lzh。"""
    return f"T{T}_F{F}_L{'zh' if L else 'en'}"


def combo_label(T, F, L):
    t = "模板标记" if T else "裸提示"
    f = "无示例" if F else "有示例"
    l = "中文指令" if L else "英文指令"
    return f"{t}+{f}+{l}"


# ================= 基础设施 =================
def find_model(name):
    for d in MODEL_DIRS:
        p = os.path.join(d, name + ".gguf")
        if os.path.exists(p):
            return p
    return None


def keep_awake(on):
    try:
        import ctypes
        ES_CONTINUOUS, ES_SYSTEM_REQUIRED = 0x80000000, 0x00000001
        ctypes.windll.kernel32.SetThreadExecutionState(
            ES_CONTINUOUS | (ES_SYSTEM_REQUIRED if on else 0))
    except Exception:
        pass


def kill_all_servers():
    os.system('taskkill /F /IM llama-server.exe > nul 2>&1')
    time.sleep(5)


def start_server(model_path):
    kill_all_servers()
    port = random.randint(8100, 9000)
    cmd = [LLAMA_SERVER, "-m", model_path, "-c", "2048", "-t", THREADS, "--port", str(port)]
    print(f"  [启动服务] {os.path.basename(model_path)}  端口 {port}")
    proc = subprocess.Popen(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                            creationflags=subprocess.CREATE_NO_WINDOW)
    for _ in range(90):
        try:
            requests.get(f"http://127.0.0.1:{port}/health", timeout=2, proxies=NO_PROXY_ARG)
            return proc, port
        except Exception:
            time.sleep(1)
    raise RuntimeError(f"服务启动超时: {model_path}")


def warmup(port, max_wait=300):
    t0 = time.time()
    while time.time() - t0 < max_wait:
        try:
            r = requests.post(f"http://127.0.0.1:{port}/v1/completions",
                              json={"prompt": "Hello", "max_tokens": 1, "temperature": 0},
                              timeout=30, proxies=NO_PROXY_ARG)
            if r.status_code == 200:
                print(f"  [预热] 就绪，耗时 {time.time() - t0:.1f} 秒")
                return True
        except Exception:
            pass
        time.sleep(5)
    return False


def extract_letter(ans):
    """与 run_arc_easy_unified_English.py 完全一致的答案提取规则。"""
    if not ans:
        return "?"
    a = ans.strip().upper()
    if a in ("A", "B", "C", "D", "E"):
        return a
    m = re.match(r"^[\s\.\:\,\u3001\uff0c\uff1a\-\*\uff08\(]*([A-E])(?![A-Z])", a)
    if m:
        return m.group(1)
    patterns = [
        r"(?:ANSWER\s*(?:IS|:))\s*\(?([A-E])\)?",
        r"(?:答案\s*(?:是|为)?\s*[：:])\s*\(?([A-E])\)?",
        r"(?:答案\s*(?:是|为)\s*)\(?([A-E])\)?(?![\u4e00-\u9fff])",
        r"^\(([A-E])\)",
        r"^([A-E])[\.\:、，,]",
        r"(?:选项|OPTION|CHOICE)\s*([A-E])\s*(?:正确|IS|CORRECT)",
    ]
    for pat in patterns:
        m = re.search(pat, a)
        if m:
            return m.group(1)
    if len(a) <= 3:
        m = re.search(r"\b([A-E])\b", a)
        if m:
            return m.group(1)
    return "?"


def build_body(q, lang):
    """题干 + 选项，按指令语言决定标签格式。"""
    labels = [chr(65 + i) for i in range(len(q["choices"]["text"]))]
    prefix = "Q: " if lang == 0 else "问："
    body = prefix + q["question"] + "\n"
    for j, opt in enumerate(q["choices"]["text"]):
        body += f"{labels[j]}. {opt}\n"
    return body, labels


def build_prompt(q, fam, T, F, L):
    """按 (T, F, L) 组装提示词。"""
    body, labels = build_body(q, L)
    tail = TAIL_ZH if L else TAIL_EN

    # few-shot：F=0 表示「有示例」（修复态），F=1 表示「无示例」（缺陷态）
    few = ""
    if F == 0:
        few = FEWSHOT_ZH if L else FEWSHOT_EN

    if T == 0:
        # 裸提示：示例 + 题干 + 引导尾
        prompt = few + body + tail
    else:
        # 手工拼接模板标记：把「示例+题干+引导尾」整体塞进 user 槽
        prompt = TPL.get(fam, TPL["qwen"]).format(body=few + body + tail)
    return prompt, labels


def norm_gold(q, labels):
    g = str(q["answerKey"]).strip().upper()
    if g.isdigit() and 0 < int(g) <= len(labels):
        g = labels[int(g) - 1]
    return g


def ask(port, prompt):
    for attempt in range(1, RETRIES + 1):
        try:
            r = requests.post(f"http://127.0.0.1:{port}/v1/completions",
                              json={"prompt": prompt, "max_tokens": MAX_TOKENS,
                                    "temperature": 0, "top_p": 1, "seed": 42},
                              timeout=120, proxies=NO_PROXY_ARG)
            j = r.json()
            if j.get("choices"):
                txt = j["choices"][0]["text"].strip()
                if txt:
                    return txt
        except Exception as e:
            print(f"      [重试 {attempt}/{RETRIES}] {e}")
        time.sleep(3)
    return ""


def load_sample(n):
    """固定种子随机抽 n 题，8 个组合共用同一批。"""
    with open(ARC_EASY, encoding="utf-8") as f:
        pool = [json.loads(line) for line in f if line.strip()]
    rnd = random.Random(SAMPLE_SEED)
    idx = sorted(rnd.sample(range(len(pool)), min(n, len(pool))))
    return [(i, pool[i]) for i in idx], len(pool)


def read_jsonl(path):
    out = []
    if os.path.exists(path):
        with open(path, encoding="utf-8") as f:
            for line in f:
                if line.strip():
                    try:
                        out.append(json.loads(line))
                    except Exception:
                        pass
    return out


# ================= 跑实验 =================
def run_model(model, sample, pool_n):
    mp = find_model(model)
    if not mp:
        print(f"❌ 找不到模型文件: {model}（已查 {MODEL_DIRS}）")
        return False
    fam = model_family(model)
    outdir = os.path.join(OUT_RAW, model)
    os.makedirs(outdir, exist_ok=True)

    keep_awake(True)
    t_all = time.time()
    try:
        proc, port = start_server(mp)
        if not warmup(port):
            print("⚠️ 预热超时，继续尝试（首题可能失败）")
        print(f"  模型族={fam}  样本={len(sample)} 题  题池={pool_n}\n")

        for (T, F, L) in all_combos():
            key = combo_key(T, F, L)
            path = os.path.join(outdir, key + ".jsonl")
            prev = read_jsonl(path)
            # 空输出的记录不算已完成（可能是临时失败），允许重跑覆盖
            done = {r["id"] for r in prev if (r.get("raw") or "").strip()}
            bad = {r["id"] for r in prev if not (r.get("raw") or "").strip()}
            if bad:
                kept = [r for r in prev if r["id"] not in bad]
                with open(path, "w", encoding="utf-8") as f:
                    for r in kept:
                        f.write(json.dumps(r, ensure_ascii=False) + "\n")
                print(f"    （清理 {len(bad)} 条空输出记录，将重跑）")
            todo = [(i, q) for (i, q) in sample if i not in done]
            if not todo:
                got = read_jsonl(path)
                acc = sum(1 for r in got if r["ok"]) / len(got) * 100 if got else 0
                print(f"  [{key}] {combo_label(T,F,L)}  已完成，跳过（{acc:.1f}%）")
                continue

            print(f"  [{key}] {combo_label(T,F,L)}  待跑 {len(todo)} 题 ...")
            t0 = time.time()
            n_ok = 0
            for k, (i, q) in enumerate(todo, 1):
                prompt, labels = build_prompt(q, fam, T, F, L)
                raw = ask(port, prompt)
                pred = extract_letter(raw)
                gold = norm_gold(q, labels)
                ok = (pred == gold)
                n_ok += ok
                with open(path, "a", encoding="utf-8") as f:
                    f.write(json.dumps({
                        "id": i, "T": T, "F": F, "L": L,
                        "pred": pred, "gold": gold, "ok": ok,
                        "raw": raw[:200],
                        "protocol": f"T{T}_F{F}_L{'zh' if L else 'en'}_max{MAX_TOKENS}_T0_s42",
                    }, ensure_ascii=False) + "\n")
                print(f"    {k}/{len(todo)}  acc={n_ok/k*100:5.1f}%", end="\r")
            got = read_jsonl(path)
            acc = sum(1 for r in got if r["ok"]) / len(got) * 100 if got else 0
            print(f"  [{key}] 完成  {acc:5.1f}%  （{len(got)} 题，{(time.time()-t0)/60:.1f} 分）")

        proc.terminate()
        kill_all_servers()
        print(f"\n✅ {model} 全部 8 组合完成，总耗时 {(time.time()-t_all)/60:.1f} 分\n")
        return True
    finally:
        kill_all_servers()
        keep_awake(False)


# ================= 分析 =================
def analyze(models, n, sample_ids=None):
    os.makedirs(OUT_RES, exist_ok=True)
    rows = []
    per_model = {}

    print("=" * 92)
    print("  三层协议缺陷独立贡献分解（2×2×2）")
    print("=" * 92)
    print("  因子：T=模板标记  F=无格式示例  L=中文指令   （1=缺陷态，0=修复态）\n")

    for model in models:
        d_ = os.path.join(OUT_RAW, model)
        cells = {}
        for (T, F, L) in all_combos():
            path = os.path.join(d_, combo_key(T, F, L) + ".jsonl")
            recs = read_jsonl(path)
            if sample_ids is not None:
                recs = [r for r in recs if r["id"] in sample_ids]
            if not recs:
                cells[(T, F, L)] = None
                continue
            acc = sum(1 for r in recs if r["ok"]) / len(recs) * 100
            cells[(T, F, L)] = acc
            rows.append({
                "model": model, "combo": combo_key(T, F, L),
                "T_template": T, "F_no_fewshot": F, "L_chinese": L,
                "label": combo_label(T, F, L),
                "n": len(recs), "acc_pct": round(acc, 2),
            })
        per_model[model] = cells

        if any(v is None for v in cells.values()):
            print(f"\n【{model}】数据不完整，跳过分析（缺组合："
                  f"{[combo_key(*k) for k,v in cells.items() if v is None]}）")
            continue

        # ---- 打印 8 格表 ----
        print(f"\n【{model}】8 种组合准确率（n={n}）")
        print(f"{'组合键':<12}{'说明':<34}{'准确率':>8}")
        print("-" * 60)
        order = [(0,0,0),(0,0,1),(0,1,0),(0,1,1),(1,0,0),(1,0,1),(1,1,0),(1,1,1)]
        for k in order:
            mark = "  ← 全修复" if k == (0,0,0) else ("  ← 全缺陷" if k == (1,1,1) else "")
            print(f"{combo_key(*k):<12}{combo_label(*k):<34}{cells[k]:>7.2f}%{mark}")

        # ---- 主效应（平均边际差） ----
        def mean_where(fixed):
            vals = [cells[k] for k in cells
                    if all(k[dim] == val for dim, val in fixed.items())]
            return statistics.mean(vals) if vals else float("nan")

        eff_T = mean_where({0: 1}) - mean_where({0: 0})
        eff_F = mean_where({1: 1}) - mean_where({1: 0})
        eff_L = mean_where({2: 1}) - mean_where({2: 0})

        print(f"\n  主效应（在其他两因子平均后，缺陷态减修复态，单位 pp）")
        print(f"    T 模板标记      {eff_T:+7.2f}")
        print(f"    F 缺格式示例    {eff_F:+7.2f}")
        print(f"    L 中文指令      {eff_L:+7.2f}")

        # ---- 全缺陷 vs 全修复 总落差 ----
        total = cells[(1,1,1)] - cells[(0,0,0)]
        print(f"\n  总落差（全缺陷 {cells[(1,1,1)]:.2f}% → 全修复 {cells[(0,0,0)]:.2f}%） = {total:+.2f} pp")

        # ---- Shapley 归因：三项之和应等于总落差 ----
        factors = [0, 1, 2]      # 0=T, 1=F, 2=L；值 1=缺陷
        import itertools

        def cell_val(state):
            return cells[(state[0], state[1], state[2])]

        shap = {0: 0.0, 1: 0.0, 2: 0.0}
        for f in factors:
            others = [x for x in factors if x != f]
            for r in range(len(others) + 1):
                for S in itertools.combinations(others, r):
                    # 标准 Shapley 权重：|S|! * (n-1-|S|)! / n!，n = 因子总数
                    n_f = len(factors)
                    w = (math.factorial(len(S)) * math.factorial(n_f - 1 - len(S))
                         / math.factorial(n_f))
                    s0 = [0, 0, 0]
                    s1 = [0, 0, 0]
                    for x in S:
                        s0[x] = 1
                        s1[x] = 1
                    s0[f] = 0
                    s1[f] = 1
                    shap[f] += w * (cell_val(s1) - cell_val(s0))

        print(f"\n  Shapley 归因分解（三者之和 = 总落差 {total:+.2f} pp）")
        names = {0: "T 模板标记", 1: "F 缺格式示例", 2: "L 中文指令"}
        for f in factors:
            pct = shap[f] / total * 100 if abs(total) > 1e-9 else float("nan")
            print(f"    {names[f]:<14}{shap[f]:>+8.2f} pp   {pct:>6.1f}%")
        print(f"    合计          {sum(shap.values()):>+8.2f} pp")

        # ---- 三种单点修复（一次只修一层） ----
        print(f"\n  单点修复效果（从全缺陷出发，只修一层，单位 pp）")
        base = cells[(1,1,1)]
        print(f"    只去模板标记 (0,1,1)  {cells[(0,1,1)] - base:>+8.2f}  → {cells[(0,1,1)]:.2f}%")
        print(f"    只加格式示例 (1,0,1)  {cells[(1,0,1)] - base:>+8.2f}  → {cells[(1,0,1)]:.2f}%")
        print(f"    只换英文指令 (1,1,0)  {cells[(1,1,0)] - base:>+8.2f}  → {cells[(1,1,0)]:.2f}%")

        per_model[model] = dict(cells=cells, shap=shap, total=total,
                                eff={"T": eff_T, "F": eff_F, "L": eff_L})

    # ---- 写 CSV ----
    csv_path = os.path.join(OUT_RES, "protocol_decomposition_summary.csv")
    with open(csv_path, "w", newline="", encoding="utf-8-sig") as f:
        w = csv.DictWriter(f, fieldnames=["model", "combo", "T_template", "F_no_fewshot",
                                          "L_chinese", "label", "n", "acc_pct"])
        w.writeheader()
        w.writerows(rows)
    print(f"\n汇总已写出: {csv_path}")

    # ---- 写 Markdown 报告 ----
    md = ["# 三层协议缺陷独立贡献分解（2×2×2）", "",
          f"> 生成时间：{time.strftime('%Y-%m-%d %H:%M')}　样本：ARC-Easy 固定种子抽 {n} 题",
          "> 因子：T=模板标记、F=缺格式示例、L=中文指令（1=缺陷态，0=修复态）", ""]
    for model, res in per_model.items():
        if not isinstance(res, dict) or "cells" not in res:
            continue
        cells = res["cells"]
        md += [f"## {model}", "", "| 组合 | 说明 | 准确率 |", "|---|---|---|"]
        for k in [(0,0,0),(0,0,1),(0,1,0),(0,1,1),(1,0,0),(1,0,1),(1,1,0),(1,1,1)]:
            md.append(f"| `{combo_key(*k)}` | {combo_label(*k)} | {cells[k]:.2f}% |")
        md += ["", f"**总落差**：{cells[(1,1,1)]:.2f}% → {cells[(0,0,0)]:.2f}% "
                   f"= {res['total']:+.2f} pp", "",
               "| 因子 | 主效应 | Shapley 贡献 | 占比 |", "|---|---|---|---|"]
        names = {0: "T 模板标记", 1: "F 缺格式示例", 2: "L 中文指令"}
        keys = {0: "T", 1: "F", 2: "L"}
        for fi in (0, 1, 2):
            pct = res["shap"][fi] / res["total"] * 100 if abs(res["total"]) > 1e-9 else float("nan")
            md.append(f"| {names[fi]} | {res['eff'][keys[fi]]:+.2f} pp | "
                      f"{res['shap'][fi]:+.2f} pp | {pct:.1f}% |")
        md.append("")
    md += ["---", "",
           "> 说明：主效应为「在其他两因子平均后，缺陷态减修复态」的平均边际差；",
           "> Shapley 贡献为按全部 6 种修复顺序平均后的边际贡献，三者之和等于总落差，",
           "> 可避免「修复顺序不同、归因不同」的歧义。", ""]
    md_path = os.path.join(OUT_RES, "protocol_decomposition_report.md")
    with open(md_path, "w", encoding="utf-8") as f:
        f.write("\n".join(md))
    print(f"报告已写出: {md_path}\n")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--models", nargs="*", default=DEFAULT_MODELS)
    ap.add_argument("--n", type=int, default=DEFAULT_N, help="每题量（默认 50）")
    ap.add_argument("--analyze-only", action="store_true", help="只重算分析，不跑模型")
    args = ap.parse_args()

    if not os.path.exists(ARC_EASY):
        print(f"❌ 题库不存在: {ARC_EASY}")
        sys.exit(1)

    sample, pool_n = load_sample(args.n)
    sids = {i for (i, q) in sample}
    print(f"题库 {ARC_EASY}（共 {pool_n} 题），固定种子 {SAMPLE_SEED} 抽取 {len(sample)} 题")
    print(f"模型: {args.models}")

    if args.analyze_only:
        analyze(args.models, len(sample), sids)
        return

    print(f"组合数: 8 × 模型数 {len(args.models)} = {8 * len(args.models)} 个组合，"
          f"共 {8 * len(args.models) * len(sample)} 次请求（已完成的会跳过）\n")

    ok_models = []
    for m in args.models:
        if run_model(m, sample, pool_n):
            ok_models.append(m)

    if ok_models:
        analyze(ok_models, len(sample), sids)
    else:
        print("❌ 没有模型跑成功")


if __name__ == "__main__":
    main()
