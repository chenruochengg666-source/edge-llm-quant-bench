# -*- coding: utf-8 -*-
"""
单题调试：打印脚本实际发出的 prompt 和模型返回
用来确认 few-shot 是否真的生效
"""
import json
import os
import sys

# 把 04_scripts 加进路径，导入你的英文版脚本
sys.path.insert(0, r"C:\Users\cjy13\quant_eval\04_scripts")

import importlib.util
spec = importlib.util.spec_from_file_location(
    "runner", r"C:\Users\cjy13\quant_eval\04_scripts\run_arc_easy_unified_English.py"
)
m = importlib.util.module_from_spec(spec)
spec.loader.exec_module(m)

print("=" * 60)
print("脚本信息")
print("=" * 60)
print("PROTOCOL     =", m.PROTOCOL)
print("有 FEWSHOT_EN =", hasattr(m, "FEWSHOT_EN"))
print("LANG         =", m.LANG)
print("TASKS[easy][out] =", m.TASKS["easy"]["out"])
print()

# 造一道题，打印 prompt
q = {
    "question": "What color is the sky?",
    "choices": {"text": ["Green", "Blue", "Red", "Yellow"]},
}
prompt, labels = m.build_prompt(q, "ll32-f16", constrained=True)
print("=" * 60)
print("约束作答的 prompt（完整）")
print("=" * 60)
print(prompt)
print("=" * 60)
print("长度:", len(prompt), "字符")
print("含 few-shot:", "What color is grass" in prompt)
print("含模板标记:", "<|begin_of_text|>" in prompt)
print()

# 真正调一次 server（前提：server 已启动在 8080）
import requests
proxies = {"http": None, "https": None}
try:
    r = requests.post(
        "http://127.0.0.1:8080/completion",
        json={
            "prompt": prompt,
            "n_predict": 20,
            "temperature": 0,
            "top_p": 1,
            "seed": 42,
            "stop": ["\n", "\n\n"],
        },
        timeout=120,
        proxies=proxies,
    )
    j = r.json()
    print("=" * 60)
    print("模型返回")
    print("=" * 60)
    print("content:", repr(j.get("content", "")))
    print("tokens_predicted:", j.get("tokens_predicted"))
    print("stop_type:", j.get("stop_type"))
except Exception as e:
    print("调用 server 失败:", type(e).__name__, e)
    print("请先启动：llama-server.exe -m <ll32-f16.gguf> -c 2048 -t 8 --port 8080")
