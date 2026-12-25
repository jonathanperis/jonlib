#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT_DIR="${ROOT_DIR}/site/public/wasm"
SIZES_JSON="${ROOT_DIR}/site/src/data/wasm-sizes.json"

mkdir -p "${OUT_DIR}" "$(dirname "${SIZES_JSON}")"

export PATH="$HOME/.blood/bin:/opt/homebrew/opt/llvm/bin:/opt/homebrew/opt/lld/bin:/usr/local/opt/llvm/bin:/usr/local/opt/lld/bin:/opt/homebrew/bin:$PATH"

CC_BIN="${BLOOD_CC:-clang}"
LD_BIN="${BLOOD_WASM_LD:-wasm-ld}"

CC_VER="$("${CC_BIN}" --version | head -n 1)"
LD_VER="$("${LD_BIN}" --version | head -n 1)"
CC_MAJOR="$(printf '%s\n' "${CC_VER}" | sed -nE 's/.*version ([0-9]+)\..*/\1/p' | head -n 1)"
LD_MAJOR="$(printf '%s\n' "${LD_VER}" | sed -nE 's/.*LLD ([0-9]+)\..*/\1/p' | head -n 1)"

if [ -n "${CC_MAJOR}" ] && [ -n "${LD_MAJOR}" ] && [ "${CC_MAJOR}" != "${LD_MAJOR}" ]; then
  echo "error: mismatched LLVM majors: ${CC_BIN} (${CC_MAJOR}) vs ${LD_BIN} (${LD_MAJOR})" >&2
  exit 1
fi

cd "${ROOT_DIR}"

BLOOD_CC="${CC_BIN}" BLOOD_WASM_LD="${LD_BIN}" \
  blood build fletch_web_demo.root \
    --target wasm32-unknown-unknown --emit cdylib --release --opt z \
    -o "${OUT_DIR}/fletch_web.wasm"

BLOOD_CC="${CC_BIN}" BLOOD_WASM_LD="${LD_BIN}" \
  blood build nebula_drift_web.root \
    --target wasm32-unknown-unknown --emit cdylib --release --opt z \
    -o "${OUT_DIR}/nebula_drift_web.wasm"

BLOOD_CC="${CC_BIN}" BLOOD_WASM_LD="${LD_BIN}" \
  blood build terra_bot_web.root \
    --target wasm32-unknown-unknown --emit cdylib --release --opt z \
    -o "${OUT_DIR}/terra_bot_web.wasm"

cp "${ROOT_DIR}/pkg/fletch_web/web/bridge.mjs" "${OUT_DIR}/bridge.mjs"
cp "${ROOT_DIR}/pkg/fletch_web/web/audio_worklet.js" "${OUT_DIR}/audio_worklet.js"

M15_BYTES="$(wc -c < "${OUT_DIR}/fletch_web.wasm" | tr -d ' ')"
NEBULA_BYTES="$(wc -c < "${OUT_DIR}/nebula_drift_web.wasm" | tr -d ' ')"
TERRA_BYTES="$(wc -c < "${OUT_DIR}/terra_bot_web.wasm" | tr -d ' ')"

cat > "${SIZES_JSON}" <<EOF
{
  "m15": ${M15_BYTES},
  "nebula": ${NEBULA_BYTES},
  "terra": ${TERRA_BYTES},
  "clangMajor": "${CC_MAJOR:-unknown}",
  "lldMajor": "${LD_MAJOR:-unknown}"
}
EOF

ls -lh "${OUT_DIR}/fletch_web.wasm" "${OUT_DIR}/nebula_drift_web.wasm" "${OUT_DIR}/terra_bot_web.wasm"
cat "${SIZES_JSON}"
