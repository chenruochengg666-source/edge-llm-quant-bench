# 原始输出说明（results/raw/）

| 目录 | 内容 | 协议 / 状态 |
|---|---|---|
| `arc_unified_en/` | ★ v1.7.0 ARC-Easy **协议适配后**（裸提示 + 两条格式示例 + 匹配指令语言 + 仅输出字母）：20 个模型-档位组合各 2376 题 | **当前主结果（论文表2 的 ARC-Easy 列、表6 来源）** |
| `arc_challenge_unified_en/` | ★ v1.7.0 ARC-Challenge 协议适配后：同上 20 组合各 1172 题 | **当前主结果（论文表3 来源）** |
| `arc_freeform_en/` | ★ v1.7.0 协议适配后的自由作答对照（Qwen2.5-3B FP16，不加约束） | 当前，样本有限 |
| `protocol_decomp/` | ★ v1.7.0 三因子 2×2×2 独立开关分解：Llama-3.2-1B、Qwen2.5-0.5B（FP16）各 8 种协议组合 × 100 题 | **当前（论文3.6节、表S17 来源）** |
| `protocol_calibration/` | ★ v1.7.0 历史缺陷协议骨架复刻校准（验证受控分解与历史落差的等价性） | **当前（论文3.6节、表S17 来源）** |
| `arc_unified/` | ARC-Easy "统一协议"（已消除 FP16/量化档协议不一致，但仍用中文指令评测英文题库）：15 个量化档 + 5 个补齐的 FP16（各 2376 题），FP16 抽检 `*.audit.jsonl` | 早期阶段结果，已被 `arc_unified_en/` 取代为主结果；仍用于论文表S13"早期协议 vs 统一协议"逐档对照与历史骨架复刻校准的参照 |
| `arc_challenge_unified/` | ARC-Challenge 同上（中文指令） | 同上，已被 `arc_challenge_unified_en/` 取代为主结果 |
| `arc_freeform/` | Qwen2.5-0.5B FP16 / Q4_K_M 自由作答（不加约束，中文指令）× 2376 题；另含 1.5B/Llama 自由作答的失败补测（详见同目录 README） | 当前，用于选项塌缩2×2对照 |
| `arc_7b_subset_fill/` | ★ v1.6.0 Qwen2.5-7B Q4_K_M 子集补跑后的完整 500 题与 30 题抽检 | 当前（替代 `arc_7b_subset/` 中的 Q4_K_M） |
| `power_hwinfo/` | ★ v1.6.0 HWiNFO64 日志、阶段时间标记、分阶段 llama-bench 结果（2×2 电源模式） | 当前 |
| `rss_repack/` | ★ v1.6.0 `--no-repack` 复测：5 模型 × 默认/关闭重排 × 3 次峰值 RSS（ctx=4096）；1.5B Q4_K_M 速度：`speed_repack_interleaved.csv` 为交替 6 轮（ABBA，每轮预热后各 3 次，主结果）；`speed_repack.csv` 为首批顺序测量（仅供追溯） | 当前；默认设置下的 RSS 与 `rss/` 相差 ≤ 1.1 MiB |
| `reasoning/` | 多步推理 400 题逐题输出（v1.6.0 起为经 3 次重试的新版，与论文表 S1 一致） | 当前 |
| `arc_challenge/` | ARC-Challenge：Qwen2.5-1.5B、Llama-3.2-1B（原协议本已对所有档位统一） | 当前（分析时修正 22 道数字标签题） |
| `arc/` | 早期 ARC-Easy 主实验 | **早期协议**：仅 FP16 加约束、量化档 max_tokens=8、无预热；仅供追溯，FP16 有效输出已并入 `arc_unified/` |
| `noise_control/` | 早期温度扰动对照（FP16 带约束） | **早期协议**：所对照的“能力反升”已证实为协议差异，仅供追溯 |
| `arc_7b_subset/`、`arc_llama8b_subset/` | 7B/8B 的 500 题子集 | 原协议；分析时修正 22 道数字标签题 |
| `kld/`、`kld_logs/`、`perf/`、`rss/`、`ctx/`、`concurrency/`、`power_log/` | 保真度、性能、内存、上下文、并发、早期电源实验 | 未变 |

多步推理重试前的旧版输出见 `results/legacy/reasoning_pre_retry/`。
