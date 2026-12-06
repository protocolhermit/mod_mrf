#!/usr/bin/env python3
"""Subscribe to mrf::charging_event over ESL and append each event to a file as one JSON line."""
import json, socket, sys, urllib.parse
host, port, out = "127.0.0.1", int(sys.argv[1]), sys.argv[2]
s = socket.create_connection((host, port)); f = s.makefile("rwb", buffering=0)
def hdrs():
    h = {}
    while (l := f.readline().decode().rstrip("\n")):
        k, _, v = l.partition(": "); h[k] = v
    return h
hdrs(); f.write(b"auth ClueCon\n\n"); hdrs()
f.write(b"event plain CUSTOM mrf::charging_event\n\n"); hdrs()
open(out, "w").close()
while True:
    h = hdrs()
    if not h: break
    body = f.read(int(h["Content-Length"])).decode() if "Content-Length" in h else ""
    ev = {}
    for l in body.splitlines():
        k, _, v = l.partition(": "); ev.setdefault(k, []).append(urllib.parse.unquote(v))
    for k in [k for k in ev if k.startswith("FreeSWITCH-") or k == "Core-UUID"]:
        del ev[k]   # host-identifying headers FreeSWITCH adds to every event
    if ev.get("Event-Subclass"):
        with open(out, "a") as o: o.write(json.dumps(ev) + "\n")
