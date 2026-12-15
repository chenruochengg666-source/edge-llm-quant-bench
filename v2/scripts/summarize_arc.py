#!/usr/bin/env python3
"""汇总 ARC 逐题结果为三态表。

旧记录（无 outcome 字段）自动按 pred/ok 推断，保证历史数据也能并入统计。

用法：
    python3 scripts/summarize_arc.py [结果目录] [--csv 输出路径]
默认结果目录：~/results/arc
"""
import argparse, csv, json, os, sys


def classify(r):
    """优先用记录里的 outcome；旧记录按 pred/ok 推断。"""
    o = r.get("outcome")
    if o in ("correct", "wrong", "undetermined"):
        return o
    pred = str(r.get("pred", "")).strip()
    if pred in ("", "?"):
        return "undetermined"
    return "correct" if r.get("ok") else "wrong"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("dir", nargs="?", default=os.path.expanduser("~/results/arc"))
    ap.add_argument("--csv", default="")
    args = ap.parse_args()

    if not os.path.isdir(args.dir):
        sys.exit(f"目录不存在：{args.dir}")

    rows = []
    for fn in sorted(os.listdir(args.dir)):
        if not fn.endswith(".jsonl") or ".mt" in fn:
            continue
        path = os.path.join(args.dir, fn)
        n = c = w = u = 0
        for line in open(path, encoding="utf-8"):
            line = line.strip()
            if not line:
                continue
            r = json.loads(line)
            n += 1
            k = classify(r)
            if k == "correct":
                c += 1
            elif k == "wrong":
                w += 1
            else:
                u += 1
        if n == 0:
            continue
        rows.append(dict(
            model_file=fn.replace(".gguf.jsonl", ""),
            total=n, correct=c, wrong=w, undetermined=u,
            acc=round(c / n, 4),
            acc_answered=round(c / (c + w), 4) if (c + w) else "",
            undetermined_rate=round(u / n, 4),
        ))

    hdr = [("模型档位", "model_file"), ("题数", "total"), ("答对", "correct"),
           ("答错", "wrong"), ("未判定", "undetermined"), ("准确率", "acc"),
           ("已作答准确率", "acc_answered"), ("未判定占比", "undetermined_rate")]
    print("".join(f"{h:<16}" for h, _ in hdr))
    for r in rows:
        print(f"{r['model_file']:<34}{r['total']:>6}{r['correct']:>8}{r['wrong']:>8}{r['undetermined']:>8}"
              f"{r['acc']*100:>9.2f}%{str(round(r['acc_answered']*100,2))+'%' if r['acc_answered']!='' else '   -':>13}"
              f"{r['undetermined_rate']*100:>9.1f}%")

    if args.csv:
        with open(args.csv, "w", newline="", encoding="utf-8-sig") as fp:
            wr = csv.DictWriter(fp, fieldnames=[k for _, k in hdr])
            wr.writeheader()
            wr.writerows(rows)
        print(f"\n已写出 CSV：{args.csv}")

    print(f"\n共 {len(rows)} 个档位。"
          f"总题数 {sum(r['total'] for r in rows)}，"
          f"未判定合计 {sum(r['undetermined'] for r in rows)}。")


if __name__ == "__main__":
    main()
