nohup simplicial run "$PBD/ex/08-air-hockey-tracker-cpp" --port 51308 >/tmp/sim-station-hockey.log 2>&1 &
for i in $(seq 1 200); do (exec 3<>/dev/tcp/127.0.0.1/51308) 2>/dev/null && break; sleep 1; done
sleep 6
