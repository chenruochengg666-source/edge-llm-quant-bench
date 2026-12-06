# 评测协议适配自检（2026-12-01）

> 本目录记录一次完整的"协议缺陷发现—定位—修正"排查过程。
> 结论：原评测协议存在系统性缺陷，导致 Llama-3.2-1B 的准确率被低估 33pp。

---

## 一、问题

| 项 | 数值 |
|---|---|
| **Llama-3.2-1B FP16 约束作答（原协议）** | **39.39%** |
| **LM-Eval Harness 0-shot 公开值** | **72.4%** |
| **差距** | **−32.98pp** |

**同期其他模型正常：**

| 模型 | 原协议 | 公开/合理区间 |
|---|---|---|
| Qwen2.5-1.5B | 90.28% | 合理 |
| Phi-3-mini | 96.13% | 偏高（公开 0-shot 85-88%） |

**Llama 低于公开基准 33pp，且 Phi-3 高于公开基准 8-11pp——两个方向都异常，说明协议本身有问题。**

---

## 二、排查过程（时间线）

### T+0：发现异常

Llama 39.39% vs 公开 72.4%，差 33pp。

### T+1：排除模型版本问题

读 GGUF metadata：

```
general.architecture = llama
general.name = Llama 3.2 1b Fp16
general.basename = Llama-3.2
tokenizer.chat_template = {{- bos_token }}
{%- if custom_tools is defined %}
  {%- set tools = custom_tools %}
{%- endif %}
```

**发现：chat_template 含 `custom_tools` 与 `tools_...` 分支。**

### T+2：发现 chat template 的干扰

用浏览器访问 `/v1/chat/completions` 测试：

```
Server Error: Stream resume produced no new bytes, giving up
```

服务端日志：

```
eval time = 5036.41 ms / 71 tokens
unparsed peg-native output: {"type": "function", "function": "get_datetime", "parameters": {...}}
```

**模型生成了 71 token，但内容是**函数调用 JSON**（`get_datetime`、`get_info` 是 chat template 里的示例工具名）。**

**结论：chat template 带工具示例，模型把"回答问题"误解为"调用工具"。**

### T+3：手工隔离变量

用 `/completion`（不套模板）跑三个测试：

| 测试 | prompt | 返回 | 判定 |
|---|---|---|---|
| ① 英文，无示例 | `What color is the sky?
A. Green
B. Blue
C. Red
D. Yellow
Answer:` | **`B. Blue`** | ✅ 答对 |
| ② 英文，带 few-shot | 两条例题 + 同题 | **` B`**（2 token） | ✅ 答对，最干净 |
| ③ 中文，无示例 | `天空是什么颜色？...答案:` | **` A`** | ❌ 答错 |

**三个关键结论：**

1. **模型本身完全正常**（裸 prompt 直接答对）
2. **英文 + few-shot 效果最好**（只输出单字母）
3. **中文指令下答错**（Llama-3.2-1B 中文能力不足）

### T+4：定位根因

原 `build_prompt()` 的问题：

```python
# 原代码（有缺陷）
if "ll32" in n or "llama" in n:
    return ("<|begin_of_text|><|start_header_id|>user<|end_header_id|>

"
            f"{q_text}答案: <|eot_id|><|start_header_id|>assistant<|end_header_id|>

"), labels
```

**两个缺陷叠加：**

| # | 缺陷 | 后果 |
|---|---|---|
| **①** | **用 `/v1/completions` 接口，却手工拼了 chat template 标记** | 接口不做模板处理，标记变成"无意义特殊 token"，干扰模型 |
| **②** | **无格式示例（few-shot）** | 模型不知道"要输出什么格式"，只能猜 |

### T+5：修正并验证

改为裸 prompt + few-shot：

```
Q: What color is grass?
A. Red
B. Green
C. Blue
D. Yellow
Answer: B

Q: How many legs does a dog have?
A. 2
B. 3
C. 4
D. 5
Answer: C

Q: What color is the sky?
A. Green
B. Blue
C. Red
D. Yellow
Answer:
```

**验证结果（各 30 题）：**

| 模型 | 原协议 | 修正后 | 变化 |
|---|---|---|---|
| **Llama-3.2-1B** | **16.67%*** | **76.67%** | **+60pp** |
| Qwen2.5-1.5B | 93.33%* | 90.00% | −3.3pp |
| Phi-3-mini | 100%* | 93.33% | −6.7pp |

\* 原协议 30 题结果（与全量 39.39% 同量级）

**Llama 修正后 76.67% 与公开基准 72.4% 基本一致（+4.27pp）。**

---

## 三、结论

### ① 模型无问题，协议有问题

**Llama-3.2-1B 在原协议下的 39.39% 源于评测通道缺陷，不是模型能力不足。**

### ② 协议缺陷的三个层次

| 层次 | 问题 | 修法 |
|---|---|---|
| **接口与模板不匹配** | `/v1/completions` + 手拼模板标记 | 要么用裸 prompt，要么改用 `/v1/chat/completions` |
| **缺少格式示例** | 模型不知输出格式 | 加 2 条 few-shot |
| **指令语言不适配** | 中文指令对 1B 模型过难 | 用英文（与 ARC-Easy 题库一致） |

### ③ 原论文中相关判定需撤回

| 原判定 | 应改为 |
|---|---|
| "Llama 的 FP16 基准存在 79% 单一选项偏好，判别力不足" | **"原协议未能使 Llama-3.2-1B 进入作答模式（输出复述选项字母，如 `A.`、`A/B/C/D`），修正协议后准确率升至 76.67%，与公开基准一致"** |
| "全部档位判定不适用" | **修正协议后重新判定** |

---

## 四、可复现步骤

### 1. 检查模型元数据

```bash
python ../../03_analysis/debug_prompt_llama.py
```

（需先启动 llama-server）

### 2. 手工验证裸 prompt + few-shot

```bash
python ../../03_analysis/test_llama_completion.py
```

（需先启动 llama-server，端口 8080）

**预期输出：**

```
[英文 无示例]  返回 content: ' B. Blue'
[英文 带示例]  返回 content: ' B'
[中文 无示例]  返回 content: ' A'
```

### 3. 跑修正后的评测

```bash
# 英文协议（推荐）
python run_arc_easy_unified_English.py --task easy --models ll32-f16 --limit 30

# 预期准确率 > 60%
```

---

## 五、对其它项目的借鉴

**这个排查流程可以推广到任何"结果与公开基准差距大"的情形：**

| 步骤 | 动作 |
|---|---|
| **1** | **拿公开基准值做 sanity check**（差 > 10pp 就要警觉） |
| **2** | **确认模型版本**（base / Instruct / 微调版） |
| **3** | **检查 chat template 是否含工具分支**（会干扰普通问答） |
| **4** | **确认接口与模板匹配**（`/completions` 用裸 prompt；`/chat/completions` 用模板） |
| **5** | **检查提示语言与模型语言能力匹配** |
| **6** | **加 few-shot 示例**（最有效的格式对齐手段） |
| **7** | **逐步隔离变量**（一次只改一处，看准确率变化） |

---

## 六、文件清单

| 文件 | 说明 |
|---|---|
| `run_arc_easy_unified_English.py` | 英文协议（裸 prompt + few-shot），输出到 `*_en` 目录 |
| `run_arc_easy_unified_Chinese.py` | 中文协议（旧版，保留作对照） |
| `../../03_analysis/analyze_freeform_2x2.py` | 2×2 分析，支持 `--lang zh/en` |
| `../../03_analysis/debug_prompt_llama.py` | 单题调试：打印实际 prompt + 模型返回 |
| `../../03_analysis/test_llama_completion.py` | 三组对照测试（英文无示例 / 英文带示例 / 中文） |

---

## 七、时间戳

- **发现异常**：2026-11-30
- **排查与修正**：2026-12-01（约 3 小时）
- **验证通过**：2026-12-01 14:55
