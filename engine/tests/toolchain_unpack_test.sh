#!/usr/bin/env bash
# scripts/wasm_toolchain.sh and scripts/wasmtime.sh unpack again what an unpack that was cut off left half done: it was
# taken for a whole tree from then on. Stand-ins for curl, sha256sum and tar; nothing is downloaded.
set -euo pipefail
repo=$(cd "$(dirname "$0")/../.." && pwd)
work=$(mktemp -d "${TMPDIR:-/tmp}/pb-toolchain-unpack.XXXXXX")
trap 'rm -rf "$work"' EXIT
mkdir "$work/bin"
cat > "$work/bin/curl" <<'STUB'
#!/bin/sh
while [ $# -gt 1 ]; do [ "$1" = -o ] && echo archive > "$2"; shift; done
STUB
cat > "$work/bin/sha256sum" <<'STUB'
#!/bin/sh
echo "$PINNED_SHA  archive"
STUB
# the archive's tree, in two halves; after the first one the script that asked is killed, once
cat > "$work/bin/tar" <<'STUB'
#!/bin/sh
tree=$4/$(basename "$2" | sed 's/\.tar\..*//')
mkdir -p "$tree" && touch "$tree/first"
[ ! -e "$CUT_OFF" ] || { rm "$CUT_OFF"; kill -9 $PPID; exit 1; }
touch "$tree/last"
STUB
chmod +x "$work/bin/"*
export CUT_OFF=$work/cut-off PATH=$work/bin:$PATH
unset PAPERBOAT_DOWNLOADS WASM_TOOLS WITH_C_API
fail=0
check() {  # <script> <a name its tree starts with>
  touch "$CUT_OFF"
  ! (bash "$repo/scripts/$1" "$work/$1"; exit $?) > /dev/null 2>&1 || { echo "FAIL: $1 wasn't cut off"; fail=1; }
  bash "$repo/scripts/$1" "$work/$1" > /dev/null 2>&1 || { echo "FAIL: $1 fails after an unpack that was cut off"; fail=1; }
  ls "$work/$1/$2"*/last > /dev/null 2>&1 || { echo "FAIL: $1 took a half unpacked tree for a whole one"; fail=1; }
}
arch=$(uname -m | sed 's/amd64/x86_64/; s/arm64/aarch64/')
os=$(uname -s | sed 's/Linux/linux/; s/Darwin/macos/')
PINNED_SHA=$(sed -n "s/^ *$arch-$os) sha=\([0-9a-f]*\).*/\1/p" "$repo/scripts/wasmtime.sh")
export PINNED_SHA
check wasmtime.sh wasmtime-
[ "$os" != linux ] || check wasm_toolchain.sh wasi-sdk-
exit $fail
