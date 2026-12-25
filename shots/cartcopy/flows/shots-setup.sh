nohup simplicial run "$PBD/ex/02-cart-pole-cpp" --port 51302 >/tmp/sim-station-cartcopy.log 2>&1 &
for i in $(seq 1 200); do (exec 3<>/dev/tcp/127.0.0.1/51302) 2>/dev/null && break; sleep 1; done
sleep 6
