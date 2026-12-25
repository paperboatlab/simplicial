nohup simplicial run "$PBD/ex/09-modular-synth-cpp" --port 51309 >/tmp/sim-station-synth.log 2>&1 &
for i in $(seq 1 200); do (exec 3<>/dev/tcp/127.0.0.1/51309) 2>/dev/null && break; sleep 1; done
sleep 6
