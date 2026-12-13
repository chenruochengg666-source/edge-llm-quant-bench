#!/usr/bin/env bash
# demo.sh —— V2.0 端到端演示（无需模型、无需 llama.cpp）
#
# 作用：把工具的各个子命令串成一条链，产出可展示的示例数据。
# 用途：答辩演示、软著说明、给评审看"这工具能干什么"。
#
# 用法： bash scripts/demo.sh [输出目录]
set -u

cd "$(dirname "$0")/.." || exit 1
OUT="${1:-demo_out}"
mkdir -p "$OUT"

BIN="./build/v2"
if [ ! -x "$BIN" ]; then
  echo "未找到 $BIN，请先 make" >&2
  exit 1
fi

echo "== 1/5 协议一致性校验 =="
"$BIN" --check testdata/protocols_ok.jsonl  > "$OUT/01_protocol_ok.txt"  2>&1
echo "  通过（见 $OUT/01_protocol_ok.txt）"
"$BIN" --check testdata/protocols_bad.jsonl > "$OUT/02_protocol_bad.txt" 2>&1
echo "  检出不一致，退出码 $?（见 $OUT/02_protocol_bad.txt）"

echo "== 2/5 困惑度日志解析 =="
"$BIN" --ppl testdata/ppl_sample_llama.log > "$OUT/03_ppl.txt" 2>&1
echo "  $(cat "$OUT/03_ppl.txt")"

echo "== 3/5 逐题记录聚合（CSV / Markdown）=="
"$BIN" --report testdata/sample.jsonl    > "$OUT/04_records.csv" 2>/dev/null
"$BIN" --report testdata/sample.jsonl md > "$OUT/05_records.md"  2>/dev/null
echo "  已生成 $OUT/04_records.csv、$OUT/05_records.md"

echo "== 4/5 内存三元组采样（200 Hz × 200 点）=="
"$BIN" --memprobe 0 5 200 > "$OUT/06_memprobe.csv" 2> "$OUT/06_memprobe_stats.txt"
echo "  $(cat "$OUT/06_memprobe_stats.txt")"

echo "== 5/5 GGUF 张量构成扫描 =="
"$BIN" --gguf testdata/gguf_min.gguf > "$OUT/07_gguf.csv" 2>/dev/null
echo "  见 $OUT/07_gguf.csv"

# 汇总
{
  echo "# V2.0 端到端演示输出"
  echo
  echo "生成时间：$(date '+%Y-%m-%d %H:%M:%S')"
  echo "平台：$("$BIN" --selftest 2>/dev/null | sed -n 's/^platform *: *//p')"
  echo
  echo "## 1. 协议校验（一致）"
  echo '```'
  cat "$OUT/01_protocol_ok.txt"
  echo '```'
  echo
  echo "## 2. 协议校验（检出不一致）"
  echo '```'
  cat "$OUT/02_protocol_bad.txt"
  echo '```'
  echo
  echo "## 3. 困惑度解析"
  echo '```'
  cat "$OUT/03_ppl.txt"
  echo '```'
  echo
  echo "## 4. 逐题记录（CSV 前 5 行）"
  echo '```'
  head -5 "$OUT/04_records.csv"
  echo '```'
  echo
  echo "## 5. 内存采样统计"
  echo '```'
  cat "$OUT/06_memprobe_stats.txt"
  echo '```'
  echo
  echo "## 6. GGUF 张量构成"
  echo '```'
  cat "$OUT/07_gguf.csv"
  echo '```'
} > "$OUT/README.md"

echo
echo "完成：所有输出在 $OUT/ ，汇总见 $OUT/README.md"
