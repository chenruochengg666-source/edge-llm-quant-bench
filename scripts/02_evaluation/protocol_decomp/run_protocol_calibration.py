# -*- coding: utf-8 -*-
"""
run_protocol_calibration.py —— 历史缺陷协议校准 + 骨架/语言 2×2 拆解
=====================================================================
问题
----
run_protocol_decomposition.py 的 2×2×2 是在「当前提示骨架」上做的受控因子实验。
它把 T=1（手拼模板标记）格的提示词写成：
    <|begin_of_text|>...\n\n Q: 题干 / A. ... / Answer:
而历史上的原始缺陷协议（2026-12-01 之前）实际是：
    <|begin_of_text|>...\n\n 题干（无 "Q: "）/ A. ... / 约束句 / Answer: （带空格）

两者有三处差异（题干前缀、约束句、引导尾空格），所以
「本次 T=1 格的落差」不等于「历史上 39.39%→69.53% 的落差」。
本脚本正是用来量化这一差异：把历史骨架原样复刻跑一遍，看能否对上。

做法
----
在「历史骨架」下跑两个语言版本（各 n 题，默认与分解实验同一批 40 题）：

    HIST_zh   历史骨架 + 中文约束句 + 答案：（应复现 arc_unified 的中文结果）
    HIST_en   历史骨架 + 英文约束句 + Answer: （隔离语言因素）

与已有的两格对照，构成「骨架 × 语言」2×2：

    ┌──────────┬────────────┬────────────┐
    │          │ 中文       │ 英文       │
    ├──────────┼────────────┼────────────┤
    │ 历史骨架 │ HIST_zh    │ HIST_en    │
    │ 本次骨架 │ T1_F1_Lzh  │ T1_F1_Len  │
    └──────────┴────────────┴────────────┘

判定
----
若 HIST_zh 的结果与 05_raw/arc_unified/<模型> 在同一批题上的正确数**完全相等**，
说明历史骨架复刻成功（提示词逐字节等价），本次分解的"缺陷态"与历史同源；
否则说明历史那 30pp 落差里还含骨架差异，需在论文里说明。

用法（在 04_scripts 目录下，需与本分解脚本同目录）
----
    python -u run_protocol_calibration.py            # 跑 HIST_zh + HIST_en（2 模型 × 2 格 × 40 题）
    python -u run_protocol_calibration.py --n 40
    python -u run_protocol_calibration.py --models ll32-f16
    python -u run_protocol_calibration.py --analyze-only
"""
import argparse
import csv
import json
import math
import os
import random
import sys
import time

# ---- 复用分解脚本的基础设施（同目录） ----
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
try:
    from run_protocol_decomposition import (
        RAW_DIR, ARC_EASY, OUT_RES, THREADS,
        find_model, keep_awake, kill_all_servers, start_server, warmup,
        extract_letter, norm_gold, ask, read_jsonl, load_sample,
        SAMPLE_SEED, DEFAULT_MODELS,
    )
except Exception as e:
    print(f"❌ 无法导入 run_protocol_decomposition.py（需与它在同一目录）：{e}")
    sys.exit(1)

OUT_RAW = os.path.join(RAW_DIR, "protocol_calibration")
HIST_DIR = os.path.join(RAW_DIR, "arc_unified")        # 历史中文协议的全量结果
EN_DIR   = os.path.join(RAW_DIR, "arc_unified_en")     # 修复后英文协议的全量结果
DECOMP_DIR = os.path.join(RAW_DIR, "protocol_decomp")  # 分解实验的结果

MAX_TOKENS = 64

# ---- 历史骨架的提示词组件（照抄 run_arc_easy_unified.py.bak_template_20261201） ----
CONSTRAINT_ZH = "只输出一个大写字母 (A/B/C/D)，不要解释，不要输出任何其他内容：\n"
CONSTRAINT_EN = ("Answer with a single capital letter (A/B/C/D) only, "
                 "no explanation and no other content:\n")
ANS_ZH = "答案: "        # llama/phi 用半角冒号+空格
ANS_ZH_FULL = "答案："    # qwen 用全角冒号
ANS_EN = "Answer: "

HIST_TPL = {
    "llama": ("<|begin_of_text|><|start_header_id|>user<|end_header_id|>\n\n"
              "{q_text}<|eot_id|><|start_header_id|>assistant<|end_header_id|>\n\n"),
    "qwen":  "<|im_start|>user\n{q_text}<|im_end|>\n<|im_start|>assistant\n",
    "phi3":  "<|user|>\n{q_text}<|end|>\n<|assistant|>\n",
}


def model_family(name):
    n = name.lower()
    if n.startswith("ll32") or "llama" in n:
        return "llama"
    if n.startswith("phi3") or n.startswith("phi-3"):
        return "phi3"
    return "qwen"


def build_historic_prompt(q, fam, lang):
    """历史骨架：无 "Q: " 前缀、带约束句、引导尾带空格、无 few-shot。

    lang: "zh" 或 "en"
    """
    zh = (lang == "zh")
    q_text = q["question"] + "\n"
    labels = [chr(65 + i) for i in range(len(q["choices"]["text"]))]
    for j, opt in enumerate(q["choices"]["text"]):
        q_text += f"{labels[j]}. {opt}\n"
    q_text += (CONSTRAINT_ZH if zh else CONSTRAINT_EN)
    if fam == "qwen":
        tail = ANS_ZH_FULL if zh else ANS_EN
    else:
        tail = ANS_ZH if zh else ANS_EN
    return HIST_TPL.get(fam, HIST_TPL["qwen"]).format(q_text=q_text + tail), labels


def run_cell(model, sample, fam, lang):
    key = f"HIST_{lang}"
    outdir = os.path.join(OUT_RAW, model)
    os.makedirs(outdir, exist_ok=True)
    path = os.path.join(outdir, key + ".jsonl")

    proc, port = start_server(find_model(model))
    if not warmup(port):
        print("⚠️ 预热超时")
    done = {r["id"] for r in read_jsonl(path)}
    todo = [(i, q) for (i, q) in sample if q["id"] not in done]
    n_ok = 0
    for k, (i, q) in enumerate(todo, 1):
        prompt, labels = build_historic_prompt(q, fam, lang)
        raw = ask(port, prompt)
        pred = extract_letter(raw)
        gold = norm_gold(q, labels)
        ok = (pred == gold)
        n_ok += ok
        with open(path, "a", encoding="utf-8") as f:
            f.write(json.dumps({"id": q["id"], "pool_idx": i, "cell": key, "lang": lang,
                                "pred": pred, "gold": gold, "ok": ok, "raw": raw[:200],
                                "protocol": f"historic_skeleton_{lang}_max{MAX_TOKENS}_T0_s42"},
                               ensure_ascii=False) + "\n")
        print(f"    {k}/{len(todo)}  acc={n_ok / max(k, 1) * 100:5.1f}%", end="\r")
    recs = read_jsonl(path)
    acc = sum(1 for r in recs if r["ok"]) / len(recs) * 100 if recs else 0
    print(f"  [{model}/{key}] {acc:5.1f}%  （{len(recs)} 题）")
    proc.terminate()
    kill_all_servers()
    return acc, len(recs)


def official_on_sample(subdir, model, ids):
    """读官方全量结果，算它在同一批题上的正确数与总数。"""
    p = os.path.join(subdir, model + ".gguf.jsonl")
    if not os.path.exists(p):
        return None
    d = {}
    with open(p, encoding="utf-8") as f:
        for line in f:
            if line.strip():
                try:
                    r = json.loads(line)
                except Exception:
                    continue
                d[r["id"]] = r.get("ok", r.get("pred") == r.get("gold"))
    ok = sum(1 for i in ids if d.get(i))
    tot = sum(1 for i in ids if i in d)
    return ok, tot


def decomp_cell(model, key):
    p = os.path.join(DECOMP_DIR, model, key + ".jsonl")
    recs = read_jsonl(p)
    if not recs:
        return None
    return sum(1 for r in recs if r["ok"]) / len(recs) * 100, len(recs)


def analyze(models, n, ids):
    os.makedirs(OUT_RES, exist_ok=True)
    rows = []
    print("\n" + "=" * 96)
    print("  历史协议校准：骨架 × 语言 2×2（与分解实验对照）")
    print("=" * 96)

    for model in models:
        print(f"\n【{model}】")
        cells = {}
        for lang in ("zh", "en"):
            p = os.path.join(OUT_RAW, model, f"HIST_{lang}.jsonl")
            recs = read_jsonl(p)
            if recs:
                cells[f"HIST_{lang}"] = sum(1 for r in recs if r["ok"]) / len(recs) * 100
            else:
                cells[f"HIST_{lang}"] = None
        cells["T1_F1_Lzh"] = (decomp_cell(model, "T1_F1_Lzh") or (None,))[0]
        cells["T1_F1_Len"] = (decomp_cell(model, "T1_F1_Len") or (None,))[0]
        cells["T0_F0_Len"] = (decomp_cell(model, "T0_F0_Len") or (None,))[0]

        def fmt(v):
            return f"{v:6.2f}%" if v is not None else "   —  "

        print(f"\n  {'骨架':<14}{'中文':>10}{'英文':>10}")
        print("  " + "-" * 34)
        print(f"  {'历史骨架':<14}{fmt(cells['HIST_zh']):>10}{fmt(cells['HIST_en']):>10}")
        print(f"  {'本次骨架':<14}{fmt(cells['T1_F1_Lzh']):>10}{fmt(cells['T1_F1_Len']):>10}")
        print(f"  {'（修复态）':<14}{'—':>10}{fmt(cells['T0_F0_Len']):>10}")

        # 与官方全量对照
        h = official_on_sample(HIST_DIR, model, ids)
        e = official_on_sample(EN_DIR, model, ids)
        print(f"\n  官方全量在同一批题上的正确数")
        print(f"    历史中文协议（arc_unified）   {h[0]}/{h[1]} = {h[0]/h[1]*100:.1f}%" if h else "    历史协议：缺数据")
        print(f"    修复后英文协议（arc_unified_en）{e[0]}/{e[1]} = {e[0]/e[1]*100:.1f}%" if e else "    修复协议：缺数据")

        # 判定：历史骨架是否复刻成功
        if cells["HIST_zh"] is not None and h:
            mine_ok = round(cells["HIST_zh"] / 100 * h[1])
            if mine_ok == h[0]:
                verdict = "✅ 完全一致——历史骨架复刻成功，提示词逐字节等价"
            else:
                verdict = (f"⚠️ 不一致：本次 {mine_ok}/{h[1]}，历史 {h[0]}/{h[1]}，"
                           f"差 {mine_ok - h[0]} 题")
            print(f"\n  校准判定：{verdict}")

        for k, v in cells.items():
            if v is not None:
                rows.append({"model": model, "cell": k, "acc_pct": round(v, 2)})

        # 骨架差异 / 语言差异
        if cells["HIST_zh"] is not None and cells["T1_F1_Lzh"] is not None:
            print(f"\n  骨架差异（同为中文）：本次骨架 {cells['T1_F1_Lzh']:.2f}% − "
                  f"历史骨架 {cells['HIST_zh']:.2f}% = {cells['T1_F1_Lzh'] - cells['HIST_zh']:+.2f} pp"
                  f"（负值表示本次骨架更严苛）")
        if cells["HIST_en"] is not None and cells["T1_F1_Len"] is not None:
            print(f"  骨架差异（同为英文）：本次骨架 {cells['T1_F1_Len']:.2f}% − "
                  f"历史骨架 {cells['HIST_en']:.2f}% = {cells['T1_F1_Len'] - cells['HIST_en']:+.2f} pp"
                  f"（负值表示本次骨架更严苛）")

    csv_path = os.path.join(OUT_RES, "protocol_calibration_summary.csv")
    with open(csv_path, "w", newline="", encoding="utf-8-sig") as f:
        w = csv.DictWriter(f, fieldnames=["model", "cell", "acc_pct"])
        w.writeheader()
        w.writerows(rows)
    print(f"\n汇总已写出: {csv_path}")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--models", nargs="*", default=DEFAULT_MODELS)
    ap.add_argument("--n", type=int, default=40)
    ap.add_argument("--analyze-only", action="store_true")
    args = ap.parse_args()

    sample, pool_n = load_sample(args.n)
    ids = [q["id"] for (i, q) in sample]   # ARC 真实 id，用于与官方全量结果逐题对照

    if not args.analyze_only:
        keep_awake(True)
        try:
            for m in args.models:
                if not find_model(m):
                    print(f"❌ 找不到模型: {m}")
                    continue
                fam = model_family(m)
                print(f"\n[{m}] 模型族={fam}  样本={len(sample)} 题")
                for lang in ("zh", "en"):
                    run_cell(m, sample, fam, lang)
        finally:
            kill_all_servers()
            keep_awake(False)

    analyze(args.models, args.n, ids)


if __name__ == "__main__":
    main()
