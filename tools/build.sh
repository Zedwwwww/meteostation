#!/bin/sh
# Build an ESP8266_RTOS_SDK project with the D:\ESP8266 toolchain.
# Usage: build.sh <project_dir> [make target, default: all]
set -e
. /d/ESP8266/tools/env.sh
PROJECT_DIR="$1"
TARGET="${2:-all}"
if [ -z "$PROJECT_DIR" ]; then
  echo "Usage: build.sh <project_dir> [target]"
  exit 1
fi
cd "$PROJECT_DIR"
if [ ! -f sdkconfig ]; then
  echo "[build] sdkconfig missing -> running make defconfig"
  make defconfig
fi
echo "[build] project=$PROJECT_DIR target=$TARGET"
make -j4 "$TARGET"
