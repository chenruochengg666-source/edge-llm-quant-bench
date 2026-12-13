# 图表说明（figures/）

本目录的 **19 张 PNG 与论文图 1–19 严格一一对应**，均直接由论文内嵌图导出，分辨率与论文一致。

| 图号 | 文件 | 内容 |
|---|---|---|
| 图1 | `fig01.png` | pp512 / tg128 双轴对比 |
| 图2 | `fig02.png` | 体积–解码速度散点 |
| 图3 | `fig03.png` | 五模型峰值内存占用 |
| 图4 | `fig04.png` | PPL / KLD / Same top-p 三联（对数轴） |
| 图5 | `fig05.png` | Qwen1.5B 关键指标归一化热力图 |
| 图6 | `fig06.png` | KLD–ARC 双轴 |
| 图7 | `fig07.png` | 跨架构 ARC 柱状 |
| 图8 | `fig08.png` | Qwen1.5B 推理得分矩阵（统一 400 题） |
| 图9 | `fig09.png` | Qwen3B 推理得分矩阵 |
| 图10 | `fig10.png` | 各档位推理总准确率 |
| 图11 | `fig11.png` | 7B/8B 保真度–下游能力折线 |
| 图12 | `fig12.png` | 7B/8B 跨架构 ARC 柱状 |
| 图13 | `fig13.png` | Correctness Agreement 热力图 |
| 图14 | `fig14.png` | 长上下文峰值 RSS（512~256K）与预填充/生成速度（4K~128K） |
| 图15 | `fig15.png` | KV Cache 消融（f16 vs q8_0） |
| 图16 | `fig16.png` | 电源模式对照 |
| 图17 | `fig17.png` | 并发吞吐 |
| 图18 | `fig18.png` | 结构化生成能力：各模型档位内容正确率（斜纹柱=N/A，OOM 未测） |
| 图19 | `fig19.png` | 随机种子稳健性：6 档位 × 5 种子（42–46）的准确率与 SD |

## v1.6.0 新增图（`figures/v1.6.0/`，统一评测协议）

| 文件 | 内容 | 对应论文修订稿 |
|---|---|---|
| `fig_v16_01_framework_flow.png` | 带适用性自检的双轨判定框架流程图 | 新图 1 |
| `fig_v16_02_protocol_effect.png` | 早期协议与统一协议下 5 个模型的 ARC-Easy 准确率对照 | 3.3 节协议对照图 |
| `fig_v16_03_format_quant_2x2.png` | Qwen2.5-0.5B 答题格式 × 量化精度 2×2 对照与选项分布 | 3.3.2 节，替代早期温度扰动图 |
| `fig_v16_04_kld_vs_downstream.png` | Qwen2.5-1.5B 的 KLD 与 ARC-Easy、多步推理随档位变化 | 替代本目录 `fig06.png`（KLD–ARC 双轴） |
| `fig_v16_05_arc_cross_arch.png` | 统一协议下跨架构 ARC-Easy 准确率与区间归属 | 替代本目录 `fig07.png`（跨架构 ARC） |
| `fig_v16_06_option_collapse.png` | Qwen2.5-0.5B 预测选项分布（单独版） | 补充材料 |
| `fig_v16_07_efficiency_memory.png` | Qwen2.5-1.5B 推理速度（a）、峰值内存构成（b，含 CPU 重排副本标注）、保真度（c）三联图 | 投稿版图2，替代本目录 `fig01.png`+`fig03.png` |

> 注：本目录 `fig06.png`、`fig07.png` 与 `fig13_noise_control.png` 基于早期 ARC-Easy 协议（仅 FP16 加约束），v1.6.0 起仅供追溯；论文终稿图号以排版后的期刊版本为准。

## v1.7.0 新增图（`figures/v1.7.0/`，协议适配后 + 图表纠错）

针对《纯CPU边缘大模型量化评测中的评测协议缺陷及其对档位判定的影响》精简版（v7）中发现的三处图文不一致问题，重新生成/修补了对应图：

| 文件 | 内容 | 修正说明 |
|---|---|---|
| `fig_v17_01_framework_flow_fixed.png` | 带适用性自检的双轨判定框架流程图（投稿版图1） | 去除了"判定不适用"示例框中过时的"（如 Llama-3.2-1B）"标注——该模型经协议适配后已可正常判定，不再是"不适用"的例子 |
| `fig_v17_02_ppl_kld_topp_fixed.jpeg` | PPL / KLD / Same top-p 随量化档位变化（投稿版图3） | 原图对未测试 Q3_K_M 档位的模型（Llama-3.2-1B、Phi-3-mini）用插值连线连接 Q4_K_M 与 Q2_K 两点，容易误读为真实测量；改为在缺失档位处断开连线 |
| `fig_v17_03_cross_arch_7b8b_fixed.png` | 7B/8B 跨架构 ARC-Easy 准确率对比（投稿版图5） | 原图数字对应协议适配前的旧结果（Llama8B Q2_K 呈现约 22pp 的断崖式下跌），与协议适配后的表6真实数据（Qwen7B 95.00%/89.00%、Llama8B 91.80%/82.60%，温和下降）不一致；已按表6重绘 |

> 修正过程：用 `python-docx` 读取投稿稿内嵌图片的二进制数据，核对与对应数据表/原始结果是否一致；图1采用像素级补丁（在图片上用背景色覆盖过时文字），图3/图5用 matplotlib 按真实数据重新绘制。原始（未修正）版本仍保留在 `figures/v1.6.0/`、`figures/_legacy/` 等目录，供追溯问题。

## 其他目录

- `_legacy/`：历史绘图产物（含旧图号体系下的 `fig04_heatmap*`、`fig08_kv_cache`、`fig12_reason_matrix_*`、`fig14_kld_triple` 等），仅作追溯，**与论文图号不对应，勿直接引用**。
- `批量输出为图片/`：绘图脚本批量导出的原始结果。

## 重新生成

```bash
python scripts/04_plotting/plot_all_final_v3.py
```

> 注：绘图脚本输出为旧图号命名，重新生成后需按上表手工对应到论文图号。
