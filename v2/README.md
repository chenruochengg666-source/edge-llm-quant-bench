# V2.0 —— C 原生测量引擎（源码与首批实测数据）

本目录为 V2.0 的源码与实验结果。**V2.0 = M0~M6 全部完成，158 项单元测试全绿，零警告。**

实测数据对应提交<"2f73a334311e9c46428756f6690bd51426cdf040">

## 这是什么

V2.0 是对 V1.7.0（Python）的完全重写：单二进制、零第三方依赖、C11 + Makefile。
它不是"再跑一遍评测"，而是**把"评测协议不可信"这件事变成可被程序检查的对象**——协议校验、内存探针、直方图、断点续跑都在引擎内部。

## 首批实测数据（可直接逐题核对）

`results/arc/` 为 `qwen1.5b` **七档**在 ARC-Easy 上的逐题预测，**每档 2376 题**：

| 档位 | 准确率 |
|---|---|
| Q8_0 | 86.45% |
| base（f16） | 86.36% |
| Q6_K | 86.07% |
| Q5_K_M | 85.77% |
| Q4_K_M | 85.10% |
| Q3_K_M | 82.24% |
| Q2_K | 31.02%（受协议影响，见下） |

**评测协议（全部显式声明）**：`threads=8`、`max_tokens=8`、`temperature=0`、`seed=42`；
协议配置文件：`testdata/protocols_qwen15b.jsonl`。

## 协议敏感性（本目录的另一个用途）

`results/arc/` 中另存有两份 Q2_K 的对照数据：

| 文件 | 变化 | 结果 |
|---|---|---|
| `qwen1.5b-Q2_K.gguf.jsonl` | 原始提取规则，8 token | 31.02%（811 题无法提取字母） |
| `qwen1.5b-Q2_K.gguf.mt8.jsonl` | 修复提取规则，8 token | 34.22% |
| `qwen1.5b-Q2_K.gguf.mt64.jsonl` | 修复提取规则，64 token | 41.67% |

**同一模型、同一题库、同一温度与种子，仅改"输出上限"与"答案提取规则"，准确率相差 10.65 pp。**
汇总见 `results/arc/Q2K_protocol_sensitivity.csv`。

## 构建与使用

```bash
make            # 编译（零警告）
make test       # 158 项单元测试
make size       # 产物大小

./build/v2 --selftest          # 平台自检
./build/v2 --check  <protocol>  # 协议一致性校验
./build/v2 --memprobe <pid> 100 20   # 内存三元组探针
./build/v2 --report <jsonl>     # 生成 Markdown/CSV 报告
./build/v2 --gguf <model.gguf>  # GGUF 头部扫描
```

评测脚本：`scripts/eval_arc_wsl.py`（ARC 逐题评测，支持断点续跑）、`scripts/run_arc_qwen15b.sh`（七档批跑）。

## 环境

WSL2 / Ubuntu / gcc 15.2.0 / cmake 4.2.3，纯 CPU（Ultra 5 225H），可用内存 10 GiB，swap 未使用。
`llama.cpp` 以 `-DGGML_NATIVE=ON` 编译；`threads=8` 为实测折中最优（14 线程时生成速度崩塌至 0.56 t/s）。
