nohup simplicial run "$PBD/ex/10-train-pantograph-cpp" --port 51310 >/tmp/sim-station-panto.log 2>&1 &
for i in $(seq 1 200); do (exec 3<>/dev/tcp/127.0.0.1/51310) 2>/dev/null && break; sleep 1; done
sleep 6
