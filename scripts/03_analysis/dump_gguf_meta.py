# -*- coding: utf-8 -*-
"""
dump_gguf_meta.py —— 导出 GGUF 元数据与张量类型构成（不加载模型，几秒完成）
====================================================================
用于诊断：某个档位的 GGUF 文件是不是真的由该位宽构成，
以及元数据（模型名、架构、量化类型）是否异常。

用法：
  python dump_gguf_meta.py "C:\\Users\\cjy13\\quant_eval\\02_gguf\\quantized\\qwen2.5-3b-instruct-q2_k.gguf"

输出：
  1) 屏幕打印关键信息
  2) 同目录生成 <模型名>.meta.json，把这个 json 发回来即可
"""
import json
import os
import struct
import sys
from collections import Counter

# GGUF 值类型
VT = {0: "uint8", 1: "int8", 2: "uint16", 3: "int16", 4: "uint32", 5: "int32",
      6: "float32", 7: "bool", 8: "string", 9: "array", 10: "uint64", 11: "int64", 12: "float64"}

# GGML 张量类型（常见）
GGML_TYPE = {
    0: "F32", 1: "F16", 2: "Q4_0", 3: "Q4_1", 6: "Q5_0", 7: "Q5_1", 8: "Q8_0", 9: "Q8_1",
    10: "Q2_K", 11: "Q3_K", 12: "Q4_K", 13: "Q5_K", 14: "Q6_K", 15: "Q8_K",
    16: "IQ2_XXS", 17: "IQ2_XS", 18: "IQ3_XXS", 19: "IQ1_S", 20: "IQ4_NL", 21: "IQ3_S",
    22: "IQ2_S", 23: "IQ4_XS", 24: "I8", 25: "I16", 26: "I32", 27: "I64", 28: "F64",
    29: "IQ1_M", 30: "BF16",
}
# 每种类型的每元素比特数（近似，用于估算体积）
BITS = {"F32": 32, "F16": 16, "BF16": 16, "Q4_0": 4.5, "Q4_1": 5, "Q5_0": 5.5, "Q5_1": 6,
        "Q8_0": 8.5, "Q8_1": 9, "Q2_K": 2.625, "Q3_K": 3.4375, "Q4_K": 4.5, "Q5_K": 5.5,
        "Q6_K": 6.5625, "Q8_K": 8.5, "IQ4_NL": 4.5, "IQ4_XS": 4.25}


def read_str(f):
    n = struct.unpack("<Q", f.read(8))[0]
    return f.read(n).decode("utf-8", "replace")


def read_val(f, t):
    if t == 0:
        return struct.unpack("<B", f.read(1))[0]
    if t == 1:
        return struct.unpack("<b", f.read(1))[0]
    if t == 2:
        return struct.unpack("<H", f.read(2))[0]
    if t == 3:
        return struct.unpack("<h", f.read(2))[0]
    if t == 4:
        return struct.unpack("<I", f.read(4))[0]
    if t == 5:
        return struct.unpack("<i", f.read(4))[0]
    if t == 6:
        return struct.unpack("<f", f.read(4))[0]
    if t == 7:
        return f.read(1)[0] != 0
    if t == 8:
        return read_str(f)
    if t == 10:
        return struct.unpack("<Q", f.read(8))[0]
    if t == 11:
        return struct.unpack("<q", f.read(8))[0]
    if t == 12:
        return struct.unpack("<d", f.read(8))[0]
    if t == 9:
        at = struct.unpack("<I", f.read(4))[0]
        al = struct.unpack("<Q", f.read(8))[0]
        if at == 8:
            # 字符串数组：必须读完整个数组（消耗字节），只保留前 8 个
            vals = []
            for i in range(al):
                sv = read_str(f)
                if i < 8:
                    vals.append(sv)
            return vals
        # 其它标量类型数组：按长度正确跳过
        size = {0: 1, 1: 1, 2: 2, 3: 2, 4: 4, 5: 4, 6: 4, 7: 1, 10: 8, 11: 8, 12: 8}.get(at, 4)
        f.read(al * size)
        return f"<array type={VT.get(at)} len={al}>"
    raise ValueError(f"未知类型 {t}")


def main():
    if len(sys.argv) < 2:
        print("用法: python dump_gguf_meta.py <模型路径.gguf>")
        return
    path = sys.argv[1]
    if not os.path.exists(path):
        print(f"文件不存在: {path}")
        return

    info = {"file": os.path.basename(path), "size_mb": round(os.path.getsize(path) / 1024 / 1024, 1)}

    with open(path, "rb") as f:
        magic = f.read(4)
        if magic != b"GGUF":
            print("不是 GGUF 文件")
            return
        ver = struct.unpack("<I", f.read(4))[0]
        n_tensors = struct.unpack("<Q", f.read(8))[0]
        n_kv = struct.unpack("<Q", f.read(8))[0]
        info.update({"gguf_version": ver, "n_tensors": n_tensors, "n_kv": n_kv})

        meta = {}
        for _ in range(n_kv):
            key = read_str(f)
            t = struct.unpack("<I", f.read(4))[0]
            try:
                val = read_val(f, t)
            except Exception as e:
                print(f"[元数据] {key} 读取失败（{e}），停止解析")
                break
            meta[key] = val

        # 张量信息
        tt_counter = Counter()
        tt_bytes = Counter()
        tensors = []
        for _ in range(n_tensors):
            name = read_str(f)
            n_dim = struct.unpack("<I", f.read(4))[0]
            dims = [struct.unpack("<Q", f.read(8))[0] for _ in range(n_dim)]
            tt = struct.unpack("<I", f.read(4))[0]
            off = struct.unpack("<Q", f.read(8))[0]
            tname = GGML_TYPE.get(tt, f"type{tt}")
            n_elem = 1
            for d in dims:
                n_elem *= d
            est_bytes = int(n_elem * BITS.get(tname, 4) / 8)
            tt_counter[tname] += 1
            tt_bytes[tname] += est_bytes
            tensors.append({"name": name, "dims": dims, "type": tname, "est_mb": round(est_bytes / 1024 / 1024, 2)})

    total_bytes = sum(tt_bytes.values()) or 1
    print("=" * 66)
    print(f"文件: {info['file']}   大小: {info['size_mb']} MB")
    print(f"GGUF v{ver}   张量 {n_tensors} 个   元数据 {n_kv} 项")
    print("=" * 66)
    print("\n【关键元数据】")
    for k in ["general.architecture", "general.name", "general.basename",
              "general.quantization_version", "general.file_type",
              "tokenizer.ggml.model"]:
        if k in meta:
            print(f"  {k} = {meta[k]}")
    # 打印 file_type 的可读含义
    if "general.file_type" in meta:
        FT = {0: "ALL_F32", 1: "MOSTLY_F16", 2: "MOSTLY_Q4_0", 3: "MOSTLY_Q4_1",
              7: "MOSTLY_Q8_0", 8: "MOSTLY_Q5_0", 9: "MOSTLY_Q5_1",
              10: "MOSTLY_Q2_K", 11: "MOSTLY_Q3_K_S", 12: "MOSTLY_Q3_K_M", 13: "MOSTLY_Q3_K_L",
              14: "MOSTLY_Q4_K_S", 15: "MOSTLY_Q4_K_M", 16: "MOSTLY_Q5_K_S", 17: "MOSTLY_Q5_K_M",
              18: "MOSTLY_Q6_K"}
        print(f"  → file_type 含义: {FT.get(meta['general.file_type'], '未收录')}")

    print("\n【张量类型构成（按数量）】")
    for t, c in tt_counter.most_common():
        print(f"  {t:<10} {c:>4} 个   估算 {tt_bytes[t]/1024/1024:>8.1f} MB   {tt_bytes[t]/total_bytes*100:>5.1f}%")

    info["metadata"] = {k: str(v) for k, v in meta.items() if not isinstance(v, list)}
    info["tensor_type_count"] = dict(tt_counter)
    info["tensor_type_mb"] = {k: round(v / 1024 / 1024, 2) for k, v in tt_bytes.items()}
    info["tensor_type_pct"] = {k: round(v / total_bytes * 100, 1) for k, v in tt_bytes.items()}
    info["tensors_sample"] = tensors[:10]

    out = os.path.splitext(path)[0] + ".meta.json"
    with open(out, "w", encoding="utf-8") as f:
        json.dump(info, f, ensure_ascii=False, indent=2)
    print(f"\n已写出: {out}")
    print("把这个 json 发回来即可。")


if __name__ == "__main__":
    main()
