#!/usr/bin/env bash
set -euo pipefail

export COPYFILE_DISABLE=1
export PATH="/opt/homebrew/bin:/usr/local/bin:/opt/devkitpro/tools/bin:/opt/devkitpro/devkitA64/bin:$PATH"
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
cd "$SCRIPT_DIR"

echo "================================================================"
echo "  《极品飞车 4：孤注一掷》Switch 一体式 NSP 一键构建 (macOS)"
echo "================================================================"
echo "请确认已将以下两个文件放入 input/ 目录："
echo "  1) input/nfs4.iso   (1999 原版 PC 光盘镜像)"
echo "  2) input/prod.keys  (您自有 Switch 导出的密钥文件)"
echo ""

set +e
bash "$SCRIPT_DIR/build_nsp_macos.sh" "$@"
RC=$?
set -e

echo ""
if [ $RC -eq 0 ]; then
    echo ">>> 构建成功！成品位于 output/OpenNFS-HighStakes-Switch-v1.0.0-AllInOne.nsp"
else
    echo ">>> 构建失败（退出码：$RC），请根据上方提示检查 input/ 文件后重试。"
fi
read -r -p "按回车键关闭窗口..." _ || true
exit $RC
