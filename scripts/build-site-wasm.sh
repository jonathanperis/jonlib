#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT_DIR="${ROOT_DIR}/site/public/wasm"

mkdir -p "${OUT_DIR}"

export PATH="$HOME/.blood/bin:/opt/homebrew/opt/llvm/bin:/opt/homebrew/opt/lld/bin:/opt/homebrew/bin:$PATH"

cd "${ROOT_DIR}"

BLOOD_CC=clang BLOOD_WASM_LD=wasm-ld \
  blood build fletch_web.root \
    --target wasm32-unknown-unknown --emit cdylib --release --opt z \
    -o "${OUT_DIR}/fletch_web.wasm"

BLOOD_CC=clang BLOOD_WASM_LD=wasm-ld \
  blood build nebula_drift_web.root \
    --target wasm32-unknown-unknown --emit cdylib --release --opt z \
    -o "${OUT_DIR}/nebula_drift_web.wasm"

BLOOD_CC=clang BLOOD_WASM_LD=wasm-ld \
  blood build terra_bot_web.root \
    --target wasm32-unknown-unknown --emit cdylib --release --opt z \
    -o "${OUT_DIR}/terra_bot_web.wasm"

cp "${ROOT_DIR}/pkg/fletch_web/web/bridge.mjs" "${OUT_DIR}/bridge.mjs"
cp "${ROOT_DIR}/pkg/fletch_web/web/audio_worklet.js" "${OUT_DIR}/audio_worklet.js"

ls -lh "${OUT_DIR}/fletch_web.wasm" "${OUT_DIR}/nebula_drift_web.wasm" "${OUT_DIR}/terra_bot_web.wasm"
