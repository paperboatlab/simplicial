# Check a station

Use this before you pack or share a station.

1. Run `paperboat check demo`.
2. Read what failed.
3. Fix it and check again.

The check passes: the manifest and catalog load, the station answers, and a headless run of the starting flow matches `expected.json`.

## Variations

- `paperboat check demo --fast` checks the manifest and catalog only; it skips the smoke test and the golden run.
- `paperboat build demo --clean` builds a C++ station from nothing.
- `paperboat deps install demo` says which packages to add.

## If it doesn't work

- The golden run differs: your code's numbers changed. Update `expected.json` if that is meant.

## See also

- [[reference/commands]]
- [[guides/share/pack-a-station]]
