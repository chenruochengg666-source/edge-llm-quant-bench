# 协议三因子分解实验（2×2×2）与历史骨架复刻校准

## 背景

统一协议重跑（`arc_unified/`）证实评测协议缺陷会显著改变档位判定（如 Llama-3.2-1B 基准由 39.39% 升至 69.53%），
但当时是把三项修正——①接口与模板不匹配、②缺少格式示例、③指令语言与模型语言能力不适配——一次性全改，
不知道每一层各自贡献多少。本实验做 2×2×2 独立开关分解，并额外验证受控骨架与历史缺陷协议的等价性。

## 脚本

- `run_protocol_decomposition.py`：三因子 2×2×2 全组合实验。固定两个已证实对协议最敏感的模型
  （Llama-3.2-1B、Qwen2.5-0.5B，均为 FP16），在 ARC-Easy 固定种子抽取的题目上跑 8 种协议组合，
  计算每个因子的主效应与 Shapley 贡献分解。
- `run_protocol_calibration.py`：复刻 2026-12-01 前的历史缺陷协议骨架（与本次受控实验的 T=1 格相比，
  题干前缀、约束句、引导尾空格三处写法不同），验证复刻版本与历史全量结果（`arc_unified/`）在同一批题上
  是否完全一致，从而确认"受控分解"与"历史落差"的可比性边界。依赖同目录下的 `run_protocol_decomposition.py`。

## 运行方式

```powershell
# 设置环境变量（按本机实际路径）
$env:LLAMA_CPP_BIN="D:\llama.cpp\build\bin\Release"
$env:EDGE_LLM_MODEL_DIR="D:\gguf"
$env:EDGE_LLM_DATA_DIR="D:\edge-llm-quant-bench\data"

# 三因子分解（2 模型 × 8 组合 × 100 题，默认 n=50，可用 --n 调整）
python -u scripts/02_evaluation/protocol_decomp/run_protocol_decomposition.py --n 100

# 历史骨架复刻校准（需先跑完上面的分解实验）
python -u scripts/02_evaluation/protocol_decomp/run_protocol_calibration.py --n 100
```

中断后重新执行同一命令即可续跑，已完成的组合会自动跳过。

## 输出

- 逐题原始记录：`results/raw/protocol_decomp/<模型>/<组合键>.jsonl`、`results/raw/protocol_calibration/<模型>/<组合键>.jsonl`
- 汇总表：`results/summary/protocol_decomposition_summary.csv`（8格准确率）、
  `results/summary/protocol_decomposition_report.md`（主效应+Shapley贡献分解报告）、
  `results/summary/protocol_calibration_summary.csv`（历史骨架复刻对照）

## 核心结果

模板标记是压倒性主因：单独修正这一项，Llama-3.2-1B 与 Qwen2.5-0.5B 的准确率各回升 37pp
（Llama-3.2-1B −36.25pp/z=−11.00；Qwen2.5-0.5B −24.50pp/z=−7.16）；缺格式示例的影响甚微；
指令语言的影响具模型依赖性（中文指令对 Llama-3.2-1B 是 +12.25pp 的增益，对 Qwen2.5-0.5B 则是 −7.00pp 的损失）。
历史骨架复刻校准表明，两模型在同一批题上的正确题数与历史协议完全一致（Llama-3.2-1B 41/100、
Qwen2.5-0.5B 53/100），确认受控分解骨架与历史缺陷协议虽有三处文字差异，但复刻准确。

详见论文《纯CPU边缘大模型量化评测中的评测协议缺陷及其对档位判定的影响》3.6节与补充材料表S17。
