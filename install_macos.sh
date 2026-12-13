#!/bin/bash
set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
APP_SRC="$SCRIPT_DIR/HybridBopomofo.app"
DEST_DIR="$HOME/Library/Input Methods"
APP_DST="$DEST_DIR/HybridBopomofo.app"

if [ ! -d "$APP_SRC" ]; then
    echo "找不到 HybridBopomofo.app，請確認與 install_macos.sh 在同一層。"
    exit 1
fi

mkdir -p "$DEST_DIR"
rm -rf "$APP_DST"
cp -R "$APP_SRC" "$APP_DST"

xattr -cr "$APP_DST"
codesign --force --deep --sign - "$APP_DST"

killall -9 HybridBopomofo 2>/dev/null || true

echo "安裝完成！請前往「系統設定 → 鍵盤 → 文字輸入 → 輸入來源 → 編輯⋯」新增「混打注音」。"
echo "（若列表中尚未出現，請登出再登入 macOS 一次。）"
