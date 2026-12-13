#!/usr/bin/env bash
# run_arc_qwen15b.sh —— qwen1.5b 全阶梯 ARC-Easy 评测（7 档，按体积从小到大）
#
# 用法：bash scripts/run_arc_qwen15b.sh [--limit N]
set -u
cd "$(dirname "$0")/.." || exit 1

# 按体积从小到大，保证即使没跑完也已拿到多数档位的数据
MODELS="qwen1.5b-Q2_K.gguf,qwen1.5b-Q3_K_M.gguf,qwen1.5b-Q4_K_M.gguf,qwen1.5b-Q5_K_M.gguf,qwen1.5b-Q6_K.gguf,qwen1.5b-Q8_0.gguf,qwen1.5b-base.gguf"

echo "== 环境记录 =="
{
  echo "时间：$(date '+%F %T')"
  echo "协议：threads=8, max_tokens=8, temperature=0, seed=42, 统一输出约束指令"
  echo "gcc：$(gcc --version | head -1)"
  free -h
} | tee ~/results/arc_env_$(date +%Y%m%d_%H%M%S).txt

echo "== 开始评测 =="
python3 scripts/eval_arc_wsl.py --models "$MODELS" "$@"
