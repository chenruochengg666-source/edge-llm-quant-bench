#!/usr/bin/env bash
# setup_llama.sh —— 在 WSL(Ubuntu) 里准备 llama.cpp 编译环境
#
# 前提：Windows 桌面已有 llama.cpp-master 源码（可免网络下载）
# 用法：bash setup_llama.sh
set -u

echo "== 1/4 检查基础工具 =="
if ! command -v gcc >/dev/null 2>&1 || ! command -v cmake >/dev/null 2>&1; then
  echo "缺少 gcc/cmake，需要安装（要联网）："
  echo "  sudo apt update && sudo apt install -y build-essential cmake git"
  echo "如果 apt 很慢，可先换国内源，再跑上面这句。"
else
  echo "已具备：$(gcc --version | head -1)"
  echo "        $(cmake --version | head -1)"
fi

echo
echo "== 2/4 从 Windows 侧拷源码到 ~/llama.cpp（排除 build 产物）=="
SRC="/mnt/c/Users/cjy13/Desktop/llama.cpp-master/llama.cpp-master"
if [ -d "$SRC" ]; then
  mkdir -p ~/llama.cpp
  if command -v rsync >/dev/null 2>&1; then
    rsync -a --exclude build --exclude '.git' "$SRC"/ ~/llama.cpp/
  else
    cp -r "$SRC"/. ~/llama.cpp/
    rm -rf ~/llama.cpp/build
  fi
  echo "已拷贝到 ~/llama.cpp"
  ls ~/llama.cpp | head
else
  echo "未在 $SRC 找到源码。请手工确认路径，或用 git 克隆："
  echo "  cd ~ && git clone https://github.com/ggml-org/llama.cpp"
  exit 1
fi

echo
echo "== 3/4 配置并编译（-DGGML_NATIVE=ON，约 10~20 分钟）=="
cd ~/llama.cpp || exit 1
cmake -B build -DGGML_NATIVE=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"

echo
echo "== 4/4 验证 =="
ls -l build/bin/ | head -20
echo
echo "应有：llama-bench  llama-cli  llama-perplexity  llama-server"
echo "若缺某个，检查编译日志里的报错。"
