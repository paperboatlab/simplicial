nohup simplicial run "$PAPERBOAT_HOME/stations/cart-pole" --port 51302 >/tmp/sim-station.log 2>&1 &
for i in $(seq 1 90); do (exec 3<>/dev/tcp/127.0.0.1/51302) 2>/dev/null && break; sleep 1; done
