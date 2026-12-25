paperboat hub remove "Furuta Lab" --yes >/dev/null 2>&1 || true
paperboat hub new "Furuta Lab" --in "$PWD" >/dev/null
rm -rf "$PAPERBOAT_HOME/stations/cart-pole"
