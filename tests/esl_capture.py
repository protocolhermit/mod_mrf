#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
#
# mod_mrf - IMS Media Resource Function (MRFC/MRFP) module for FreeSWITCH
# Copyright (C) 2026 Protocol Hermit <protocolhermit@gmail.com>
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <https://www.gnu.org/licenses/>.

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
