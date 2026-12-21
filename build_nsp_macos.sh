#!/usr/bin/env bash
set -euo pipefail

export COPYFILE_DISABLE=1
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"

if ! command -v python3 >/dev/null 2>&1; then
    echo "[错误] 未找到 python3，请先安装 Xcode Command Line Tools 或 Python 3。"
    exit 1
fi

python3 "$SCRIPT_DIR/scripts/build_pipeline.py" "$@"
