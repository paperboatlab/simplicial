#!/usr/bin/env python3
"""usage: scripts/check_block_types.py <paperboat checkout> <index clone> : no built-in block type is one a toolkit of
the package index lists (ours would win, and a flow with the toolkit's block would get it). Paperboat's check reads both."""

import sys
from pathlib import Path

sys.path.insert(0, str(Path(sys.argv[1]) / "scripts"))
from check_toolkits import blocks, toolkits  # noqa: E402

builtin, listed = blocks(Path(__file__).resolve().parent.parent / "engine/toolkit/src"), toolkits(Path(sys.argv[2]))
assert builtin and listed, "no block found on one side"
if taken := [f"{t['name']}'s {b}" for t in listed for b in sorted(builtin & set(t["blocks"]))]:
    sys.exit(f"a built-in block has a type a toolkit of the package index has, so give ours another: {', '.join(taken)}")
