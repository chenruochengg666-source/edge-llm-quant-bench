#!/usr/bin/env python3
# debug_arc.py —— 定位 raw 为空的原因
#
# 用法：python3 scripts/debug_arc.py
# 它会：启动 llama-server → 依次试 /health、/v1/completions、/completion → 打印状态码与响应体
import json, os, random, subprocess, time, sys, signal

try:
    import requests
except ImportError:
    sys.exit("缺 requests：pip3 install requests")

SERVER = os.path.expanduser("~/llama.cpp/build/bin/llama-server")
MODEL  = os.path.expanduser("~/models/qwen1.5b-Q4_K_M.gguf")

subprocess.run(["pkill", "-f", "llama-server"], check=False)
time.sleep(2)

port = 8188
cmd = [SERVER, "-m", MODEL, "-c", "4096", "-t", "8", "--port", str(port), "--host", "127.0.0.1"]
print("启动:", " ".join(cmd))
proc = subprocess.Popen(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

ok = False
for i in range(120):
    try:
        r = requests.get(f"http://127.0.0.1:{port}/health", timeout=2)
        if r.status_code == 200:
            print(f"[health] {r.status_code} {r.text.strip()}（等待 {i} 秒）")
            ok = True
            break
        if i % 10 == 0:
            print(f"[health] {r.status_code} 仍在加载…（{i} 秒）", flush=True)
    except Exception:
        time.sleep(1)

if not ok:
    print("服务没起来")
    proc.terminate()
    sys.exit(1)

prompt = "<|im_start|>user\n1+1 等于几？\n答案：<|im_end|>\n<|im_start|>assistant\n"

def try_endpoint(path, payload, label):
    print(f"\n=== {label}  {path} ===")
    try:
        r = requests.post(f"http://127.0.0.1:{port}{path}", json=payload, timeout=60)
        print("状态码:", r.status_code)
        body = r.text
        print("响应前 400 字:", body[:400].replace("\n", "\\n"))
    except Exception as e:
        print("请求异常:", repr(e))

try_endpoint("/v1/completions",
             {"prompt": prompt, "max_tokens": 16, "temperature": 0, "top_p": 1, "seed": 42},
             "OpenAI 风格 completions")

try_endpoint("/completion",
             {"prompt": prompt, "n_predict": 16, "temperature": 0, "top_p": 1, "seed": 42},
             "llama.cpp 原生 completion")

subprocess.run(["pkill", "-f", "llama-server"], check=False)
print("\n结束")
