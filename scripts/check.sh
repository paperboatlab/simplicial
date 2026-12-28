#!/usr/bin/env bash
# What `npm run check` does besides Biome and tsc: no browser test presses "Control+" itself (a Mac's shortcuts are
# ⌘'s: shortcut() of web/e2e/shortcuts.ts), and the C++ formatter's check (clang_format.sh). Needs `npm ci` first.
set -euo pipefail
cd "$(dirname "$0")/.."
if grep -rnE "press\([\"'\`]Control\+" web/e2e; then
  echo "check: press shortcut() of web/e2e/shortcuts.ts, which is Command on a Mac" >&2
  exit 1
fi
exec scripts/clang_format.sh --check
