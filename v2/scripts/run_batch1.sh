#!/usr/bin/env bash
# run_batch1.sh —— 第一批：qwen1.5b 三档的 llama-bench 基准（安全、短时、可通宵挂着）
#
# 用法：bash scripts/run_batch1.sh
# 输出：~/results/batch1_<时间戳>/
set -u

BENCH="$HOME/llama.cpp/build/bin/llama-bench"
MODELS="$HOME/models"
V2="./build/v2"
TS=$(date +%Y%m%d_%H%M%S)
OUT="$HOME/results/batch1_$TS"

die() { echo "[中止] $*" >&2; exit 1; }

[ -x "$BENCH" ] || die "找不到 llama-bench：$BENCH"
[ -x "$V2" ]    || die "找不到 build/v2，请先 make"
mkdir -p "$OUT"

echo "== 0/4 环境记录 =="
{
  echo "时间：$(date '+%F %T')"
  echo "平台：$($V2 --selftest 2>/dev/null | sed -n 's/^platform *: *//p')"
  echo "gcc：$(gcc --version | head -1)"
  echo "源码目录：$HOME/llama.cpp（由 Windows 侧拷入，无 git 信息）"
  echo "线程数：8（实测：14 线程 tg 仅 0.56 t/s，6~10 线程 36~40 t/s）"
  free -h
} > "$OUT/env.txt"

echo "== 1/4 协议校验 =="
"$V2" --check testdata/protocols_qwen15b.jsonl > "$OUT/check.txt" 2>&1
RC=$?
cat "$OUT/check.txt"
[ "$RC" -eq 0 ] || die "协议校验未通过（rc=$RC），拒绝开跑"

echo "== 2/4 内存健康检查（swap 必须为无）=="
"$V2" --memprobe 0 100 5 > "$OUT/memprobe.csv" 2> "$OUT/memprobe_stats.txt"
cat "$OUT/memprobe_stats.txt"
grep -q "swap=无" "$OUT/memprobe_stats.txt" || echo "[警告] 采样期间出现换出，内存类结论不可用"

echo "== 3/4 llama-bench 三档 × 5 重复（CSV）=="
for q in base Q4_K_M Q2_K; do
  M="$MODELS/qwen1.5b-$q.gguf"
  [ -f "$M" ] || { echo "跳过（缺模型）：$M"; continue; }
  echo "-- $q"
  "$BENCH" -m "$M" -p 32 -n 8 -t 8 -r 5 -o csv 2>>"$OUT/bench.err" | tee -a "$OUT/bench.csv"
done

echo "== 4/4 完成 =="
ls -l "$OUT"
echo "结果目录：$OUT"
