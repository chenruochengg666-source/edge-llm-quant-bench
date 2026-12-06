# -*- coding: utf-8 -*-
"""
batch_gguf_meta.py —— 批量导出目录下所有 GGUF 的元数据与张量构成
==============================================================
用途：一次性核查所有模型档位的"量化命名是否名副其实"。

用法：
  python batch_gguf_meta.py "C:\\Users\\cjy13\\quant_eval\\02_gguf"
  python batch_gguf_meta.py "C:\\Users\\cjy13\\quant_eval\\02_gguf" --out "D:\\meta_out"

输出：
  1) 每个 gguf 生成一个 <名字>.meta.json（默认写在源目录旁的 gguf_meta/ 下）
  2) 一份 summary.csv，一行一个模型，列出主要张量类型占比
  3) 屏幕表格，直接看哪个"名不副实"
"""
import argparse
import csv
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dump_gguf_meta import (  # noqa: E402
    read_str, read_val, GGML_TYPE, BITS, VT,
)
import struct


def parse_one(path):
    with open(path, "rb") as f:
        magic = f.read(4)
        if magic != b"GGUF":
            return None
        ver = struct.unpack("<I", f.read(4))[0]
        n_tensors = struct.unpack("<Q", f.read(8))[0]
        n_kv = struct.unpack("<Q", f.read(8))[0]
        meta = {}
        for _ in range(n_kv):
            key = read_str(f)
            t = struct.unpack("<I", f.read(4))[0]
            try:
                meta[key] = read_val(f, t)
            except Exception:
                break
        tc, tm = {}, {}
        for _ in range(n_tensors):
            read_str(f)
            nd = struct.unpack("<I", f.read(4))[0]
            dims = [struct.unpack("<Q", f.read(8))[0] for _ in range(nd)]
            tt = struct.unpack("<I", f.read(4))[0]
            struct.unpack("<Q", f.read(8))[0]
            tname = GGML_TYPE.get(tt, "type%d" % tt)
            n_elem = 1
            for d in dims:
                n_elem *= d
            tc[tname] = tc.get(tname, 0) + 1
            tm[tname] = tm.get(tname, 0) + int(n_elem * BITS.get(tname, 4) / 8)
        return {"ver": ver, "n_tensors": n_tensors, "meta": meta,
                "tc": tc, "tm": tm,
                "size_mb": round(os.path.getsize(path) / 1024 / 1024, 1)}


def judge(fname, r):
    """判断该档位的命名是否与张量构成相符"""
    fn = fname.lower()
    tc = r["tc"]
    names = list(tc.keys())
    # 从文件名提取宣称的档位
    claim = None
    for tag in ["q8_0", "q6_k", "q5_k_m", "q4_k_m", "q3_k_m", "q3_k", "q2_k", "q4_0", "q5_0", "f16", "fp16"]:
        if tag in fn:
            claim = tag.upper().replace("FP16", "F16")
            break
    if not claim:
        return "—"
    if claim == "F16":
        return "OK" if "F16" in names else "命名不符"
    # K-quant 检查：宣称 Q4_K_M，则应有 Q4_K 类张量
    base = claim.split("_")[0] + "_K" if "_K" in claim else claim
    if claim.startswith("Q") and "_K" in claim:
        key = claim.split("_")[0] + "_K"   # 如 Q4_K
        has = any(n.startswith(key) for n in names)
        if not has:
            return "命名不符（无 %s 张量）" % key
        # 占比是否过半
        tot = sum(r["tm"].values()) or 1
        pct = sum(v for k, v in r["tm"].items() if k.startswith(key)) / tot
        if pct < 0.3:
            return "命名勉强（%s 仅 %.0f%%）" % (key, pct * 100)
        return "OK（%s %.0f%%）" % (key, pct * 100)
    # Q4_0/Q5_0/Q8_0 等
    if claim in names:
        tot = sum(r["tm"].values()) or 1
        pct = r["tm"][claim] / tot
        return "OK（%.0f%%）" % (pct * 100)
    return "命名不符（无 %s 张量）" % claim


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("root", help="GGUF 所在根目录（会递归扫描）")
    ap.add_argument("--out", default="", help="输出目录，默认 <root>/../gguf_meta")
    args = ap.parse_args()

    root = args.root
    if not os.path.isdir(root):
        print("目录不存在:", root)
        return
    out = args.out or os.path.join(os.path.dirname(root.rstrip("\\/")), "gguf_meta")
    if not os.path.exists(out):
        os.makedirs(out)

    files = []
    for r, d, fs in os.walk(root):
        for f in fs:
            if f.lower().endswith(".gguf"):
                files.append(os.path.join(r, f))
    files.sort()
    print(f"找到 {len(files)} 个 gguf，输出到 {out}\n")

    rows = []
    for i, p in enumerate(files, 1):
        fname = os.path.basename(p)
        print(f"[{i}/{len(files)}] {fname} ...", end=" ")
        try:
            r = parse_one(p)
        except Exception as e:
            print("解析失败:", e)
            continue
        if r is None:
            print("不是 GGUF")
            continue
        verdict = judge(fname, r)
        tot = sum(r["tm"].values()) or 1
        main_types = sorted(r["tm"].items(), key=lambda x: -x[1])[:3]
        main_str = "; ".join(f"{k} {v/tot*100:.0f}%" for k, v in main_types)
        print(f"{r['size_mb']}MB | {verdict}")
        rows.append({
            "file": fname, "size_mb": r["size_mb"], "tensors": r["n_tensors"],
            "name": r["meta"].get("general.name", ""),
            "arch": r["meta"].get("general.architecture", ""),
            "file_type": r["meta"].get("general.file_type", ""),
            "main_types": main_str, "verdict": verdict,
        })
        import json
        with open(os.path.join(out, fname + ".meta.json"), "w", encoding="utf-8") as fh:
            json.dump({"file": fname, "size_mb": r["size_mb"], "n_tensors": r["n_tensors"],
                       "metadata": {k: str(v) for k, v in r["meta"].items() if not isinstance(v, list)},
                       "tensor_type_count": r["tc"],
                       "tensor_type_mb": {k: round(v/1024/1024, 2) for k, v in r["tm"].items()},
                       "verdict": verdict}, fh, ensure_ascii=False, indent=2)

    csv_path = os.path.join(out, "summary.csv")
    with open(csv_path, "w", newline="", encoding="utf-8-sig") as f:
        w = csv.DictWriter(f, fieldnames=["file", "size_mb", "tensors", "name", "arch",
                                          "file_type", "main_types", "verdict"])
        w.writeheader()
        w.writerows(rows)
    print(f"\n汇总写入: {csv_path}")

    # 屏幕汇总
    print("\n" + "=" * 110)
    print(f"{'文件':<42}{'大小':>9}{'主要张量构成':>32}{'判定':>26}")
    print("-" * 110)
    for row in rows:
        print(f"{row['file'][:40]:<42}{row['size_mb']:>8.0f}M{row['main_types'][:30]:>32}{row['verdict']:>26}")
    print("=" * 110)


if __name__ == "__main__":
    main()
