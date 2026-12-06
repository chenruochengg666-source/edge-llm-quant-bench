# -*- coding: utf-8 -*-
"""
测试 llama-server 的 /completion 接口（绕过 chat template）
用法：
  1. 先启动 server（保持那个窗口开着）
  2. 再跑这个脚本
"""
import json
import requests

PORT = 8080
URL = "http://127.0.0.1:%d/completion" % PORT

proxies = {"http": None, "https": None}


def ask(prompt, n_predict=20, name=""):
    body = {
        "prompt": prompt,
        "n_predict": n_predict,
        "temperature": 0,
        "top_p": 1,
        "seed": 42,
        "stop": ["\n", "\n\n"],
    }
    print("=" * 60)
    print("[%s]" % name)
    print("prompt:", repr(prompt[:200]))
    try:
        r = requests.post(URL, json=body, timeout=120, proxies=proxies)
        j = r.json()
        content = j.get("content", "")
        print("返回 content:", repr(content))
        print("tokens predicted:", j.get("tokens_predicted"))
        print("stop_type:", j.get("stop_type"))
    except Exception as e:
        print("请求失败:", type(e).__name__, e)
    print()


# 测 1：纯英文，无示例
ask(
    "What color is the sky?\nA. Green\nB. Blue\nC. Red\nD. Yellow\nAnswer:",
    name="英文 无示例",
)

# 测 2：纯英文，加 few-shot 示例（告诉模型该怎么答）
ask(
    "Q: What color is grass?\nA. Red\nB. Green\nC. Blue\nD. Yellow\nAnswer: B\n\n"
    "Q: How many legs does a dog have?\nA. 2\nB. 3\nC. 4\nD. 5\nAnswer: C\n\n"
    "Q: What color is the sky?\nA. Green\nB. Blue\nC. Red\nD. Yellow\nAnswer:",
    name="英文 带示例",
)

# 测 3：中文指令
ask(
    "天空是什么颜色？\nA. 绿\nB. 蓝\nC. 红\nD. 黄\n只输出一个大写字母 (A/B/C/D)：\n答案:",
    name="中文 无示例",
)

print("=" * 60)
print("判断方法：")
print("  测1 返回 B 或 B. Blue  → 模型本身会答，问题在 harness")
print("  测2 返回 B            → few-shot 有效，可用此改法")
print("  测3 返回 B            → 中文指令也行")
print("  全部返回 A 或复述选项 → 模型确实不会答")
