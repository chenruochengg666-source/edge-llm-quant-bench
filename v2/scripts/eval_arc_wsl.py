#!/usr/bin/env python3
# eval_arc_wsl.py —— ARC-Easy 全量评测（WSL/Linux 版）
#
# 由 run_arc_full.py（Windows 版）移植，改动仅三处：
#   ① 路径改为 WSL 目录；② taskkill → pkill；③ 去掉 Windows 专用 creationflags
#
# 用法：
#   python3 eval_arc_wsl.py --limit 20        # 先跑 20 题验证流程
#   python3 eval_arc_wsl.py                   # 全量（2376 题）
#
# 输出：~/results/arc/<模型文件>.jsonl（逐题，支持断点续跑）
import argparse, json, os, re, subprocess, sys, time, random

# ================= 配置区（WSL）=================
LLAMA_SERVER = os.path.expanduser("~/llama.cpp/build/bin/llama-server")
MODEL_DIR    = os.path.expanduser("~/models")
DATA_FILE    = os.path.expanduser("~/data/arc/ARC-Easy-test-full.jsonl")
OUT_DIR      = os.path.expanduser("~/results/arc")
THREADS      = 8          # 实测：14 线程 tg 仅 0.56 t/s，8 线程 ~37 t/s
MAX_TOKENS   = 8          # 所有档位统一；配合“只输出一个字母”指令，8 token 足够，且比 64 快得多
TEMPERATURE  = 0
SEED         = 42
# ==============================================

try:
    import requests
except ImportError:
    sys.exit("缺少 requests：pip3 install requests  （或用 python3 -m pip install requests）")


def kill_all_servers():
    subprocess.run(["pkill", "-f", "llama-server"], check=False)
    time.sleep(3)


def start_server(model_path, ctx_size):
    kill_all_servers()
    port = random.randint(8100, 9000)
    cmd = [LLAMA_SERVER, "-m", model_path, "-c", str(ctx_size), "-t", str(THREADS),
           "--port", str(port), "--host", "127.0.0.1"]
    print(f"  [启动服务] 端口 {port}，ctx={ctx_size}，threads={THREADS}")
    proc = subprocess.Popen(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    # 关键：llama-server 在加载模型期间会返回 503（Loading model）。
    # 只判断“请求没抛异常”是错的——必须等 status_code == 200 才算就绪。
    for i in range(300):
        try:
            r = requests.get(f"http://127.0.0.1:{port}/health", timeout=2)
            if r.status_code == 200:
                print(f"  [服务就绪] 等待 {i} 秒")
                return proc, port
        except Exception:
            pass
        if i % 20 == 0 and i > 0:
            print(f"    仍在加载模型…（{i} 秒）", flush=True)
        time.sleep(1)
    raise RuntimeError(f"服务启动超时：{model_path}")


def build_prompt(model_file, q):
    """与 v1.7.0 保持一致：手工拼接各模型家族的对话模板，走 /v1/completions。"""
    q_text = q["question"] + "\n"
    labels = [chr(65 + i) for i in range(len(q["choices"]["text"]))]
    for j, opt in enumerate(q["choices"]["text"]):
        q_text += f"{labels[j]}. {opt}\n"

    # 统一追加输出约束（三档一致）。原 v1.7.0 仅对 f16 追加，属协议不一致，故此处统一。
    q_text += "只输出一个大写字母 (A/B/C/D)，不要解释，不要输出任何其他内容：\n"

    name = model_file.lower()
    if "phi3" in name:
        return f"<|user|>\n{q_text}答案: <|end|>\n<|assistant|>\n", labels
    if "ll32" in name or "llama" in name:
        return (f"<|begin_of_text|><|start_header_id|>user<|end_header_id|>\n\n"
                f"{q_text}答案: <|eot_id|><|start_header_id|>assistant<|end_header_id|>\n\n"), labels
    if "qwen" in name:
        return f"<|im_start|>user\n{q_text}答案：<|im_end|>\n<|im_start|>assistant\n", labels
    return q_text + "答案：", labels


def extract_pred(ans):
    """提取单个答案字母。

    注意：不能用 \b[A-E]\b —— 中文被 Python 视为“单词字符”，
    “答案是D。”里 D 前面有 \b 边界吗？答案是**没有**，会漏提。
    因此改用“前后都不是拉丁字母”的判据，兼容中文邻接与外文单词。
    """
    raw = (ans or "").strip()
    # ① 整体就是一个字母（大小写都接受）
    if raw.upper() in list("ABCDE") and len(raw) == 1:
        return raw.upper()
    # ② 在**原始大小写**里找孤立的字母 A-E。
    #    注意不能先 upper()：英文句中的冠词 "a" 会变成 "A"，被误判为选项 A。
    m = re.search(r"(?<![A-Za-z])([A-E])(?![A-Za-z])", raw)
    if m:
        return m.group(1)
    return "?"


def run_one_model(model_file, questions, limit, tag=""):
    model_path = os.path.join(MODEL_DIR, model_file)
    suffix = f".{tag}" if tag else ""
    out_file = os.path.join(OUT_DIR, f"{model_file}{suffix}.jsonl")

    done, results = set(), []
    if os.path.exists(out_file):
        with open(out_file, encoding="utf-8") as f:
            for line in f:
                it = json.loads(line)
                results.append(it)
                if str(it.get("pred", "")).strip():
                    done.add(it["id"])
        print(f"  [续跑] {model_file} 已完成 {len(done)} 题")

    todo = [q for q in questions if q["id"] not in done]
    if limit:
        todo = todo[:limit]
    if not todo:
        print(f"✅ {model_file} 已全部完成，跳过")
        return

    ctx_size = 2048 if "f16" in model_file else 4096
    proc, port = start_server(model_path, ctx_size)
    ok_cnt = sum(1 for r in results if r.get("ok"))
    trk = {"correct": 0, "wrong": 0, "undetermined": 0}

    try:
        for idx, q in enumerate(todo, 1):
            prompt, labels = build_prompt(model_file, q)
            ans = ""
            err = ""
            try:
                r = requests.post(
                    f"http://127.0.0.1:{port}/v1/completions",
                    json={"prompt": prompt, "max_tokens": MAX_TOKENS,
                          "temperature": TEMPERATURE, "top_p": 1, "seed": SEED},
                    timeout=120)
                j = r.json()
                if j.get("choices"):
                    ans = j["choices"][0].get("text", "").strip()
            except Exception as e:
                ans = ""
                err = repr(e)

            pred = extract_pred(ans)
            # 三态分离：correct（答对）/ wrong（答错）/ undetermined（提不出答案）
            # 理由：把"模型能力不足"与"工具提取失败"分开，否则低分档位的归因会被混在一起。
            gold = q["answerKey"]
            if isinstance(gold, int):
                gold = labels[gold]
            gold = str(gold).strip().upper()
            ok = (pred == gold)
            outcome = "undetermined" if pred == "?" else ("correct" if ok else "wrong")
            if ok:
                ok_cnt += 1

            rec = {"id": q["id"], "pred": pred, "gold": gold, "ok": ok,
                   "outcome": outcome, "raw": ans}
            if err:
                rec["err"] = err   # 出错必须留痕，否则“跑一夜 0 分”无从回溯
            with open(out_file, "a", encoding="utf-8") as f:
                f.write(json.dumps(rec, ensure_ascii=False) + "\n")

            trk[outcome] += 1
            if idx % 50 == 0:
                print(f"    进度 {idx}/{len(todo)} | 准确率 {ok_cnt/max(1,len(done)+idx):.4f}"
                      f" | 对{trk['correct']}/错{trk['wrong']}/未判定{trk['undetermined']}", flush=True)
    finally:
        proc.terminate()
        kill_all_servers()
        time.sleep(2)

    total = len(done) + len(todo)
    print(f"✅ {model_file} 本轮完成 {len(todo)} 题，累计 {ok_cnt}/{total} = {ok_cnt/max(1,total):.4f}")
    print(f"   三态：答对 {trk['correct']} / 答错 {trk['wrong']} / 未判定 {trk['undetermined']}"
          f"（未判定占本题 {trk['undetermined']/max(1,len(todo)):.1%}）")


def main():
    global MAX_TOKENS
    ap = argparse.ArgumentParser()
    ap.add_argument("--limit", type=int, default=0, help="每模型最多跑多少题（0=全量）")
    ap.add_argument("--models", default="", help="逗号分隔的模型文件名；留空=MODEL_DIR 下全部 .gguf")
    ap.add_argument("--max-tokens", type=int, default=MAX_TOKENS, dest="max_tokens",
                    help=f"每请求最大输出 token（默认 {MAX_TOKENS}）")
    ap.add_argument("--tag", default="", help="结果文件后缀，如 mt64 → <model>.mt64.jsonl（避免覆盖已有结果）")
    args = ap.parse_args()

    for p in (LLAMA_SERVER, DATA_FILE):
        if not os.path.exists(p):
            sys.exit(f"缺少必需文件：{p}")
    os.makedirs(OUT_DIR, exist_ok=True)

    with open(DATA_FILE, encoding="utf-8") as f:
        questions = [json.loads(l) for l in f if l.strip()]
    print(f"题库：{len(questions)} 题")

    if args.models:
        models = [m.strip() for m in args.models.split(",") if m.strip()]
    else:
        models = sorted(f for f in os.listdir(MODEL_DIR) if f.endswith(".gguf"))
    print(f"待测评模型：{len(models)} 个")

    MAX_TOKENS = args.max_tokens
    print(f"max_tokens = {MAX_TOKENS}" + (f"，tag = {args.tag}" if args.tag else ""))

    for m in models:
        print(f"\n=== {m} ===")
        try:
            run_one_model(m, questions, args.limit, args.tag)
        except Exception as e:
            print(f"❌ {m} 失败：{e}", flush=True)
            kill_all_servers()

    print("\n全部完成。结果目录：", OUT_DIR)


if __name__ == "__main__":
    main()
