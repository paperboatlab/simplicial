# the refusal a flow opened by itself gets: a waiting record on the port, nothing runs (kept about a minute)
simplicial start "$PWD/tank" --port 51391 --by-itself >/dev/null 2>&1 || true
