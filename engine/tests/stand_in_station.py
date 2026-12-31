#!/usr/bin/env python3
"""A stand-in station for the engine's tests: stand_in_station.py <port> | ... --port <port>.

It listens on the port, says to paperboatd that it runs, as a station does (with what its start told it in
PAPERBOAT_STATION_START), and takes every connection until it is ended. A folder with a file `says-nothing` gets a
station host built with an older Simplicial, which says nothing of itself.
"""
import json
import os
import socket
import sys
import time

args = sys.argv[1:]
port = int(args[args.index("--port") + 1] if "--port" in args else args[0])
listening = socket.create_server(("127.0.0.1", port))

entry = json.loads(os.environ.get("PAPERBOAT_STATION_START") or "{}")
if entry.get("port") != port:
    entry = {}
entry.update(port=port, state="running", engine="stand-in", dir=os.getcwd(), cwd=os.getcwd())
entry.setdefault("name", os.path.basename(os.getcwd()))
entry.setdefault("start_pid", os.getpid())

if not os.path.exists("says-nothing"):
    control = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    for _ in range(100):  # paperboatd is started by whoever started this
        try:
            control.connect(os.path.join(os.environ["PAPERBOAT_RUNTIME_DIR"], "control.sock"))
            break
        except OSError:
            time.sleep(0.1)
    else:
        sys.exit("stand_in_station: no paperboatd")
    control.sendall((json.dumps({"id": 1, "op": "station.hold", "args": entry}) + "\n").encode())
    control.recv(4096)  # listed from now on, for as long as `control` is open

held = []
while True:
    held.append(listening.accept()[0])
