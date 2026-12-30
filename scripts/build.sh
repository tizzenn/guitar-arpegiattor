#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "\${BASH_SOURCE[0]}")/.." && pwd)"
SDK_DIR="\${ROOT}/.sdk/mpc-plugin-builder-sdk"
SDK_PROJECT="\${SDK_DIR}/plugins/Guitar Arpeggiator"

if ! command -v git >/dev/null 2>&1; then
  echo "ERROR: git is required." >&2
  exit 1
fi
if ! command -v python3 >/dev/null 2>&1; then
  echo "ERROR: Python 3 is required." >&2
  exit 1
fi

mkdir -p "\${ROOT}/.sdk"
if [[ ! -d "\${SDK_DIR}/.git" ]]; then
  git clone --depth 1 https://github.com/inmusic-software/mpc-plugin-builder-sdk.git "\${SDK_DIR}"
else
  git -C "\${SDK_DIR}" pull --ff-only
fi

SDK_VERSION="$(tr -d '[:space:]' < "\${SDK_DIR}/VERSION")"
echo "Using MPC Plugin Builder SDK \${SDK_VERSION}"

mkdir -p "\${SDK_DIR}/plugins"
if [[ -e "\${SDK_PROJECT}" && ! -L "\${SDK_PROJECT}" ]]; then
  echo "ERROR: \${SDK_PROJECT} exists and is not a symlink; refusing to overwrite it." >&2
  exit 1
fi
ln -sfn "\${ROOT}" "\${SDK_PROJECT}"

BUILD_ARGS=()
if [[ "\${BUILD_DESKTOP:-0}" == "1" ]]; then
  BUILD_ARGS+=(--desktop)
fi

python3 "\${SDK_DIR}/tools/build.py" "\${SDK_PROJECT}" "\${BUILD_ARGS[@]}"

NATIVE_PLUGIN="\${ROOT}/build/native/guitar-arpeggiator.so"
HOST_SIM="\${SDK_DIR}/.sdk-tools/host_sim"
if [[ -x "\${HOST_SIM}" && -f "\${NATIVE_PLUGIN}" ]]; then
  "\${HOST_SIM}" "\${NATIVE_PLUGIN}" test --seconds 5 --wav "\${ROOT}/build/host-test.wav"
else
  echo "Build completed; host simulator or native library not found at expected path."
  echo "Inspect \${ROOT}/build/native and the SDK build output."
fi
